// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#include <linux/build_bug.h>
#include <linux/bitops.h>
#include <linux/capability.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/stddef.h>
#include <linux/uaccess.h>

#include "blacksharp_hw_uapi.h"
#include "blacksharp_legion_control.h"
#include "blacksharp_superio.h"

/** Indicates that the module implements allowlisted Super I/O access. */
#define BLACKSHARP_FEATURE_SUPERIO BIT(0)

/** Indicates that the module can use the kernel ACPI EC API. */
#define BLACKSHARP_FEATURE_ACPI_EC BIT(1)

/** Indicates that the module implements embedded-controller MMIO reads at validated offsets. */
#define BLACKSHARP_FEATURE_EC_MMIO BIT(2)

#if IS_ENABLED(CONFIG_ACPI_EC)
    #define BLACKSHARP_ACPI_EC_FEATURE BLACKSHARP_FEATURE_ACPI_EC
#else
    #define BLACKSHARP_ACPI_EC_FEATURE 0U
#endif

/**
 * ValidateUapiLayout - Verifies the binary layout shared with user space.
 *
 * Return: Always zero. Layout differences fail the kernel build through BUILD_BUG_ON.
 */
static int ValidateUapiLayout(void)
{
    /*
     * Do not rely solely on sizeof: the managed interop layer also depends on the exact offsets of fields separated
     * by native alignment padding. These assertions turn an architecture or compiler layout change into a build
     * failure instead of silently corrupting hardware requests.
     */
    BUILD_BUG_ON(sizeof(struct blacksharp_mainboard_chip_info) != 44);
    BUILD_BUG_ON(offsetof(struct blacksharp_mainboard_chip_info, vendor) != 8);
    BUILD_BUG_ON(offsetof(struct blacksharp_mainboard_chip_info, runtime_index_port) != 28);

    BUILD_BUG_ON(sizeof(struct blacksharp_mainboard_register_access) != 24);
    BUILD_BUG_ON(offsetof(struct blacksharp_mainboard_register_access, operation) != 13);
    BUILD_BUG_ON(offsetof(struct blacksharp_mainboard_register_access, value) != 20);

    BUILD_BUG_ON(sizeof(struct blacksharp_ec_mmio_read) != 48);
    BUILD_BUG_ON(offsetof(struct blacksharp_ec_mmio_read, register_offset) != 20);
    BUILD_BUG_ON(offsetof(struct blacksharp_ec_mmio_read, value) != 24);

    BUILD_BUG_ON(sizeof(struct blacksharp_gigabyte_ite_packet) != 16);
    BUILD_BUG_ON(offsetof(struct blacksharp_gigabyte_ite_packet, operation) != 8);
    BUILD_BUG_ON(offsetof(struct blacksharp_gigabyte_ite_packet, reserved) != 12);

    BUILD_BUG_ON(sizeof(struct blacksharp_ec_command) != 20);
    BUILD_BUG_ON(offsetof(struct blacksharp_ec_command, operation) != 12);

    BUILD_BUG_ON(sizeof(struct legion_ec_packet) != 40);
    BUILD_BUG_ON(offsetof(struct legion_ec_packet, CpuTemperature) != 32);
    BUILD_BUG_ON(offsetof(struct legion_ec_packet, ExpectedMaximumRaw) != 39);

    BUILD_BUG_ON(sizeof(struct blacksharp_sio_configuration_read) != 20);
    BUILD_BUG_ON(offsetof(struct blacksharp_sio_configuration_read, value) != 16);
    BUILD_BUG_ON(sizeof(struct blacksharp_sio_configuration_control) != 20);
    BUILD_BUG_ON(sizeof(struct blacksharp_sio_transport_registration) != 60);
    BUILD_BUG_ON(offsetof(struct blacksharp_sio_transport_registration, chip) != 16);

    return 0;
}

/**
 * HandleHardwareIoControl - Dispatches one privileged request from user space.
 * @file: Open misc-device file associated with the request.
 * @command: Encoded BlackSharp IOCTL command.
 * @argument: User-space pointer to the command-specific packet.
 *
 * Return: Zero on success or a negative errno value on failure.
 */
static long HandleHardwareIoControl(struct file* file, unsigned int command, unsigned long argument)
{
    void __user* user = (void __user*)argument;

    // Device permissions restrict ordinary opens, but capability validation remains mandatory at the operation.
    if (!capable(CAP_SYS_RAWIO))
    {
        return -EPERM;
    }

    switch (command)
    {
        case BLACKSHARP_HW_IOC_GET_ABI:
        {
            // The ABI query is kernel-authored; no user-provided size or version is trusted for this command.
            struct blacksharp_hw_abi_info info =
            {
                .size = sizeof(info),
                .abi_version = BLACKSHARP_HW_ABI_VERSION,
                .module_version_major = BLACKSHARP_MODULE_VERSION_MAJOR,
                .module_version_minor = BLACKSHARP_MODULE_VERSION_MINOR,
                .module_version_patch = BLACKSHARP_MODULE_VERSION_PATCH,
                .features = BLACKSHARP_FEATURE_SUPERIO | BLACKSHARP_ACPI_EC_FEATURE | BLACKSHARP_FEATURE_EC_MMIO,
            };

            if (copy_to_user(user, &info, sizeof(info)))
            {
                return -EFAULT;
            }

            return 0;
        }
        case BLACKSHARP_HW_IOC_SIO_DETECT:
        {
            struct blacksharp_sio_detect request;
            int result;

            // Copy the complete fixed-size packet before validating it inside the controller implementation.
            if (copy_from_user(&request, user, sizeof(request)))
            {
                return -EFAULT;
            }

            // Detection updates the kernel-owned snapshot and returns its controller count in this packet.
            result = DetectSuperIo(&request);

            if (result)
            {
                return result;
            }

            if (copy_to_user(user, &request, sizeof(request)))
            {
                return -EFAULT;
            }

            return 0;
        }
        case BLACKSHARP_HW_IOC_SIO_SNAPSHOT:
        {
            struct blacksharp_sio_snapshot* snapshot;
            int result;

            // Keep the large fixed-capacity snapshot off the kernel stack.
            snapshot = kzalloc(sizeof(*snapshot), GFP_KERNEL);

            if (!snapshot)
            {
                return -ENOMEM;
            }

            // The snapshot helper copies under its mutex; copy_to_user runs only after the lock has been released.
            result = GetSuperIoSnapshot(snapshot);

            if (!result && copy_to_user(user, snapshot, sizeof(*snapshot)))
            {
                result = -EFAULT;
            }

            kfree(snapshot);

            return result;
        }
        case BLACKSHARP_HW_IOC_SIO_REGISTER:
        {
            struct blacksharp_mainboard_register_access packet;
            int result;

            if (copy_from_user(&packet, user, sizeof(packet)))
            {
                return -EFAULT;
            }

            // AccessSuperIo revalidates the snapshot index, transport and register flags before touching any port.
            result = AccessSuperIo(&packet);

            if (result)
            {
                return result;
            }

            if (copy_to_user(user, &packet, sizeof(packet)))
            {
                return -EFAULT;
            }

            return 0;
        }
        case BLACKSHARP_HW_IOC_EC_MMIO_READ:
        {
            struct blacksharp_ec_mmio_read packet;
            int result;

            if (copy_from_user(&packet, user, sizeof(packet)))
            {
                return -EFAULT;
            }

            // Resolution and range checks are performed in kernel space; user space never supplies a physical address.
            result = ReadEmbeddedControllerMmio(&packet);

            if (result)
            {
                return result;
            }

            if (copy_to_user(user, &packet, sizeof(packet)))
            {
                return -EFAULT;
            }

            return 0;
        }
        case BLACKSHARP_HW_IOC_LEGION_EC:
        {
            struct legion_ec_packet packet;
            int                     result;

            if (copy_from_user(&packet, user, sizeof(packet)))
            {
                return -EFAULT;
            }

            result = ControlLegionEc(file, &packet);

            if (result != 0)
            {
                return result;
            }

            return copy_to_user(user, &packet, sizeof(packet)) ? -EFAULT : 0;
        }
        case BLACKSHARP_HW_IOC_GIGABYTE_ITE:
        {
            struct blacksharp_gigabyte_ite_packet packet;
            int result;

            if (copy_from_user(&packet, user, sizeof(packet)))
            {
                return -EFAULT;
            }

            result = ControlGigabyteIte(file, &packet);

            if (result)
            {
                return result;
            }

            return copy_to_user(user, &packet, sizeof(packet)) ? -EFAULT : 0;
        }
        case BLACKSHARP_HW_IOC_EC_COMMAND:
        {
            struct blacksharp_ec_command packet;
            int result;

            if (copy_from_user(&packet, user, sizeof(packet)))
            {
                return -EFAULT;
            }

            // An OEM fan write requires a write-capable device handle.
            if (packet.operation == BLACKSHARP_REGISTER_WRITE && !(file->f_mode & FMODE_WRITE))
            {
                return -EACCES;
            }

            // Dispatch the EC register read or fan command request.
            result = ExecuteEmbeddedControllerCommand(&packet);

            if (result)
            {
                return result;
            }

            if (copy_to_user(user, &packet, sizeof(packet)))
            {
                return -EFAULT;
            }

            return 0;
        }
        case BLACKSHARP_HW_IOC_SIO_CONFIGURATION_READ:
        case BLACKSHARP_HW_IOC_SIO_CONFIGURATION_CONTROL:
        case BLACKSHARP_HW_IOC_SIO_TRANSPORT_REGISTER:
        {
            // The union stores the selected configuration or transport-registration packet for the shared copy/dispatch path.
            union
            {
                struct blacksharp_sio_configuration_read read;
                struct blacksharp_sio_configuration_control control;
                struct blacksharp_sio_transport_registration registration;
            } packet;

            size_t size = command == BLACKSHARP_HW_IOC_SIO_TRANSPORT_REGISTER
                ? sizeof(packet.registration) : sizeof(packet.read);

            int result;

            if (copy_from_user(&packet, user, size))
            {
                return -EFAULT;
            }
            if (command == BLACKSHARP_HW_IOC_SIO_CONFIGURATION_READ)
            {
                result = ReadSuperIoConfiguration(&packet.read);
            }
            else if (command == BLACKSHARP_HW_IOC_SIO_CONFIGURATION_CONTROL)
            {
                result = ControlSuperIoConfiguration(&packet.control);
            }
            else
            {
                result = RegisterSuperIoTransport(&packet.registration);
            }

            if (result)
            {
                return result;
            }

            return copy_to_user(user, &packet, size) ? -EFAULT : 0;
        }
        default:
            return -ENOTTY;
    }
}

/**
 * ReleaseHardwareFile - Restores embedded-controller snapshots owned by the closing file.
 * @inode: The device inode, unused by the cleanup.
 * @file: The device file being closed.
 *
 * Return: Always zero; restoration failures are recorded by the controller cleanup.
 */
static int ReleaseHardwareFile(struct inode* inode, struct file* file)
{
    (void)inode;

    ReleaseLegionEcFile(file);
    ReleaseGigabyteIteFile(file);

    return 0;
}

/** File operations exposed by the BlackSharp hardware misc device. */
static const struct file_operations s_fileOperations =
{
    .owner = THIS_MODULE,
    .unlocked_ioctl = HandleHardwareIoControl,
    .release = ReleaseHardwareFile,
#ifdef CONFIG_COMPAT
    .compat_ioctl = HandleHardwareIoControl,
#endif
};

/** Misc-device registration descriptor for /dev/blacksharp-hw. */
static struct miscdevice s_hardwareDevice =
{
    .minor = MISC_DYNAMIC_MINOR,
    .name = "blacksharp-hw",
    .fops = &s_fileOperations,
    .mode = 0600,
};

/**
 * InitializeHardwareModule - Registers the BlackSharp hardware misc device.
 *
 * Return: Zero on success or the negative errno returned by misc_register.
 */
static int __init InitializeHardwareModule(void)
{
    // Layout validation compiles away after enforcing the cross-language ABI assertions.
    ValidateUapiLayout();

    return misc_register(&s_hardwareDevice);
}

/** ExitHardwareModule - Removes the misc device during module unload. */
static void __exit ExitHardwareModule(void)
{
    misc_deregister(&s_hardwareDevice);
    ShutdownLegionEc();
    ShutdownGigabyteIte();
}

module_init(InitializeHardwareModule);
module_exit(ExitHardwareModule);

MODULE_AUTHOR("BlackSharp");
MODULE_DESCRIPTION("BlackSharp allowlisted Super I/O and embedded-controller access");
MODULE_LICENSE("Dual MPL/GPL");
MODULE_VERSION(BLACKSHARP_MODULE_VERSION);
