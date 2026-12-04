// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#include <linux/delay.h>
#include <linux/bitops.h>
#include <linux/i2c.h>
#include <linux/io.h>
#include <linux/irqflags.h>
#include <linux/module.h>
#include <linux/pci.h>
#include <linux/pm_runtime.h>
#include <linux/slab.h>
#include <linux/string.h>

/** Maximum number of parent I801 buses wrapped by one module instance. */
#define BLACKSHARP_I801_MAX_ADAPTERS 8

/** Exclusive upper bound used while probing Linux I2C bus numbers. */
#define BLACKSHARP_I801_SCAN_LIMIT 256

// Intel I801 host-controller register offsets relative to PCI BAR 4.
#define SMBHSTSTS 0x00
#define SMBHSTCNT 0x02
#define SMBHSTCMD 0x03
#define SMBXMITADD 0x04
#define SMBHSTDAT0 0x05
#define SMBHSTDAT1 0x06
#define SMBAUXSTS 0x0C
#define SMBAUXCTL 0x0D

// Host-status bits and masks used to detect completion and clear latched state.
#define SMBHSTSTS_HOST_BUSY BIT(0)
#define SMBHSTSTS_INTR BIT(1)
#define SMBHSTSTS_DEV_ERR BIT(2)
#define SMBHSTSTS_BUS_ERR BIT(3)
#define SMBHSTSTS_FAILED BIT(4)
#define SMBHSTSTS_INUSE BIT(6)
#define SMBHSTSTS_BYTE_DONE BIT(7)
#define SMBHSTSTS_ERROR_MASK (SMBHSTSTS_DEV_ERR | SMBHSTSTS_BUS_ERR | SMBHSTSTS_FAILED)
#define SMBHSTSTS_CLEAR_MASK (SMBHSTSTS_BYTE_DONE | SMBHSTSTS_INTR | SMBHSTSTS_ERROR_MASK)

// Host-control and auxiliary-control values used by the direct process call.
#define SMBHSTCNT_PROC_CALL 0x10
#define SMBHSTCNT_KILL BIT(1)
#define SMBHSTCNT_START BIT(6)
#define SMBAUXCTL_CRC BIT(0)
#define SMBAUXSTS_CRCE BIT(0)

// The only direct-controller transaction accepted by the wrapper.
#define DDR5_SPD_ADDRESS_MIN 0x50
#define DDR5_SPD_ADDRESS_MAX 0x57
#define DDR5_SPD_PAGE_COMMAND 0x0B
#define DDR5_SPD_PAGE_MAX 0x07 // MR11 bits 2:0 select one of eight pages; bit 3 changes the addressing mode.

/** Holds one forwarding adapter and the I801 resources owned by its parent. */
struct BlackSharpI801Adapter
{
    /** Public child adapter registered with the Linux I2C core. */
    struct i2c_adapter adapter;

    /** Referenced i2c-i801 adapter used for ordinary forwarded transactions. */
    struct i2c_adapter* parent;

    /** PCI function that owns the I801 host controller. */
    struct pci_dev* pciDevice;

    /** I/O-port base read from PCI BAR 4 for the allowlisted direct operation. */
    unsigned long smbusBaseAddress;
};

/** Registered wrapper adapters retained for deterministic module cleanup. */
static struct BlackSharpI801Adapter* s_adapters[BLACKSHARP_I801_MAX_ADAPTERS];

/** Number of valid entries currently stored in s_adapters. */
static unsigned int s_adapterCount;

/** Optional parent bus selected through the parent_bus module parameter. */
static int s_parentBus = -1;

module_param_named(parent_bus, s_parentBus, int, 0444);
MODULE_PARM_DESC(parent_bus, "Only wrap this i2c-i801 bus number; -1 scans all buses (default: -1)");

/**
 * IsI801Parent - Verifies that an adapter is backed by Intel's i2c-i801 PCI driver.
 * @adapter: Candidate Linux I2C adapter.
 * @pciDevice: Receives the owning PCI function when the candidate matches.
 *
 * Return: true for a supported parent adapter; otherwise false.
 */
static bool IsI801Parent(struct i2c_adapter* adapter, struct pci_dev** pciDevice)
{
    struct device* parent = adapter->dev.parent;
    const char* driverName;

    // Never wrap our own child adapter if bus numbers are reused during module activity.
    if (!strncmp(adapter->name, "BlackSharp I801 adapter", 23))
    {
        return false;
    }

    if (!parent || !dev_is_pci(parent))
    {
        return false;
    }

    // Device class alone is too broad; require the kernel driver whose register layout is used below.
    driverName = dev_driver_string(parent);
    if (!driverName || strcmp(driverName, "i801_smbus"))
    {
        return false;
    }

    *pciDevice = to_pci_dev(parent);

    return (*pciDevice)->vendor == PCI_VENDOR_ID_INTEL && ((*pciDevice)->class >> 8) == PCI_CLASS_SERIAL_SMBUS;
}

/**
 * IsProcessCallAllowed - Applies the narrow policy for direct I801 process calls.
 * @address: Seven-bit SMBus target address.
 * @flags: Linux I2C transaction flags.
 * @command: SMBus command byte.
 * @data: Process-call input/output word.
 *
 * Return: true only for a DDR5 SPD page-selection command with a valid page.
 */
static bool IsProcessCallAllowed(u16 address, unsigned short flags, u8 command, union i2c_smbus_data* data)
{
    // Direct register access exists solely because the parent driver does not expose PROC_CALL READ semantics.
    return !flags && data && address >= DDR5_SPD_ADDRESS_MIN && address <= DDR5_SPD_ADDRESS_MAX
        && command == DDR5_SPD_PAGE_COMMAND && (data->word & 0xFF00) == 0
        && (data->word & 0x00FF) <= DDR5_SPD_PAGE_MAX;
}

/**
 * WaitForCompletion - Polls the I801 busy bit for up to 800 attempts, sleeping 250 to 500 microseconds between reads.
 * @smbusBaseAddress: I/O-port base of the host controller.
 * @finalStatus: Receives the last host-status byte.
 *
 * Return: Zero when the controller becomes idle or -ETIMEDOUT when it remains busy.
 */
static int WaitForCompletion(unsigned long smbusBaseAddress, u8* finalStatus)
{
    int elapsed;
    u8 status;

    // Short sleeps avoid monopolizing a CPU while retaining adequate latency for SPD page selection.
    for (elapsed = 0; elapsed < 200000; elapsed += 250)
    {
        status = inb_p(smbusBaseAddress + SMBHSTSTS);
        if (!(status & SMBHSTSTS_HOST_BUSY))
        {
            *finalStatus = status;

            return 0;
        }

        usleep_range(250, 500);
    }

    *finalStatus = inb_p(smbusBaseAddress + SMBHSTSTS);

    return -ETIMEDOUT;
}

/**
 * ExecuteProcessCallRead - Performs the allowlisted process call directly on I801 registers.
 * @wrapper: Registered child adapter and its parent-controller resources.
 * @address: Seven-bit SPD target address.
 * @command: DDR5 page-selection command.
 * @data: Input argument and returned process-call word.
 *
 * Return: Zero on success or a negative errno describing controller failure.
 */
static int ExecuteProcessCallRead(
    struct BlackSharpI801Adapter* wrapper,
    u16 address,
    u8 command,
    union i2c_smbus_data* data)
{
    unsigned long smbusBaseAddress = wrapper->smbusBaseAddress;
    u8 originalAuxiliaryControl;
    u8 status;
    int result;

    // Serialize with the parent driver before touching the same controller registers behind its abstraction.
    i2c_lock_bus(wrapper->parent, I2C_LOCK_ROOT_ADAPTER);

    // The PCI function may be runtime-suspended even while the logical I2C adapter remains registered.
    result = pm_runtime_resume_and_get(&wrapper->pciDevice->dev);
    if (result < 0)
    {
        goto unlock;
    }

    // Refuse to disturb a transaction that was already in progress when the root-adapter lock was acquired.
    status = inb_p(smbusBaseAddress + SMBHSTSTS);
    if (status & SMBHSTSTS_HOST_BUSY)
    {
        result = -EBUSY;
        goto put_runtime;
    }

    // A clean status register is required because completion and error bits are write-one-to-clear latches.
    outb_p(status & SMBHSTSTS_CLEAR_MASK, smbusBaseAddress + SMBHSTSTS);
    status = inb_p(smbusBaseAddress + SMBHSTSTS);
    if (status & SMBHSTSTS_CLEAR_MASK)
    {
        result = -EBUSY;
        goto put_runtime;
    }

    // Preserve auxiliary policy owned by i2c-i801 and disable PEC only for this explicitly non-PEC command.
    originalAuxiliaryControl = inb_p(smbusBaseAddress + SMBAUXCTL);

    outb_p(originalAuxiliaryControl & ~SMBAUXCTL_CRC, smbusBaseAddress + SMBAUXCTL);
    outb_p(inb_p(smbusBaseAddress + SMBAUXSTS) & SMBAUXSTS_CRCE, smbusBaseAddress + SMBAUXSTS);
    outb_p((address << 1) | I2C_SMBUS_READ, smbusBaseAddress + SMBXMITADD);
    outb_p(command, smbusBaseAddress + SMBHSTCMD);
    outb_p(data->word & 0xFF, smbusBaseAddress + SMBHSTDAT0);
    outb_p(data->word >> 8, smbusBaseAddress + SMBHSTDAT1);
    outb_p(SMBHSTCNT_PROC_CALL | SMBHSTCNT_START, smbusBaseAddress + SMBHSTCNT);

    result = WaitForCompletion(smbusBaseAddress, &status);
    if (result == -ETIMEDOUT)
    {
        // Abort the wedged controller and leave it idle for the parent driver before releasing the bus lock.
        outb_p(SMBHSTCNT_KILL, smbusBaseAddress + SMBHSTCNT);
        usleep_range(1000, 2000);
        outb_p(0, smbusBaseAddress + SMBHSTCNT);
        status = inb_p(smbusBaseAddress + SMBHSTSTS);
    }

    // Translate controller status into the errno families expected by Linux I2C callers.
    if (!result && (status & SMBHSTSTS_ERROR_MASK))
    {
        if (status & SMBHSTSTS_DEV_ERR)
        {
            result = -ENXIO;
        }
        else if (status & SMBHSTSTS_BUS_ERR)
        {
            result = -EAGAIN;
        }
        else
        {
            result = -EIO;
        }
    }

    if (!result && !(status & SMBHSTSTS_INTR))
    {
        result = -EIO;
    }

    if (!result)
    {
        // Process-call responses return their low and high bytes through the two host-data registers.
        data->word = inb_p(smbusBaseAddress + SMBHSTDAT0) | ((u16)inb_p(smbusBaseAddress + SMBHSTDAT1) << 8);
    }

    // Restore every register modified outside the parent driver before runtime power may be dropped again.
    outb_p(SMBHSTSTS_INUSE | SMBHSTSTS_CLEAR_MASK, smbusBaseAddress + SMBHSTSTS);
    outb_p(inb_p(smbusBaseAddress + SMBAUXSTS) & SMBAUXSTS_CRCE, smbusBaseAddress + SMBAUXSTS);
    outb_p(originalAuxiliaryControl, smbusBaseAddress + SMBAUXCTL);

put_runtime:
    pm_runtime_mark_last_busy(&wrapper->pciDevice->dev);
    pm_runtime_put_autosuspend(&wrapper->pciDevice->dev);

unlock:
    i2c_unlock_bus(wrapper->parent, I2C_LOCK_ROOT_ADAPTER);

    return result;
}

/**
 * TransferSmbus - Handles SMBus transfers submitted to the wrapper adapter.
 * @adapter: BlackSharp forwarding adapter.
 * @address: Seven-bit SMBus target address.
 * @flags: Linux I2C transaction flags.
 * @readWrite: Requested transfer direction.
 * @command: SMBus command byte.
 * @size: Linux SMBus transaction type.
 * @data: Transaction payload.
 *
 * Return: Zero or a positive protocol result on success; otherwise a negative errno.
 */
static s32 TransferSmbus(
    struct i2c_adapter* adapter,
    u16 address,
    unsigned short flags,
    char readWrite,
    u8 command,
    int size,
    union i2c_smbus_data* data)
{
    struct BlackSharpI801Adapter* wrapper = i2c_get_adapdata(adapter);

    // Intercept only the unsupported read form; all ordinary traffic stays inside the maintained parent driver.
    if (size == I2C_SMBUS_PROC_CALL && readWrite == I2C_SMBUS_READ)
    {
        if (!IsProcessCallAllowed(address, flags, command, data))
        {
            return -EACCES;
        }

        return ExecuteProcessCallRead(wrapper, address, command, data);
    }

    return i2c_smbus_xfer(wrapper->parent, address, flags, readWrite, command, size, data);
}

/**
 * TransferI2C - Forwards raw I2C messages to the parent adapter unchanged.
 * @adapter: BlackSharp forwarding adapter.
 * @messages: Message array supplied by the I2C core.
 * @count: Number of messages in the array.
 *
 * Return: The transfer result returned by the parent adapter.
 */
static int TransferI2C(struct i2c_adapter* adapter, struct i2c_msg* messages, int count)
{
    struct BlackSharpI801Adapter* wrapper = i2c_get_adapdata(adapter);

    return i2c_transfer(wrapper->parent, messages, count);
}

/**
 * GetI801Functionality - Reports parent capabilities plus the allowlisted process call.
 * @adapter: BlackSharp forwarding adapter.
 *
 * Return: Linux I2C functionality bit mask exposed by the wrapper.
 */
static u32 GetI801Functionality(struct i2c_adapter* adapter)
{
    struct BlackSharpI801Adapter* wrapper = i2c_get_adapdata(adapter);
    u32 functionality = i2c_get_functionality(wrapper->parent);

    // Advertise only the one additional transaction that TransferSmbus implements directly.
    return functionality | I2C_FUNC_SMBUS_PROC_CALL;
}

/** I2C algorithm that forwards normal traffic and intercepts the DDR5 process call. */
static const struct i2c_algorithm s_i801Algorithm =
{
    .master_xfer = TransferI2C,
    .smbus_xfer = TransferSmbus,
    .functionality = GetI801Functionality,
};

/**
 * RegisterParent - Creates a BlackSharp wrapper for one Linux I2C bus number.
 * @busNumber: Candidate parent bus number.
 *
 * Return: Zero on success or a negative errno when the bus is absent, unsupported or cannot be registered.
 */
static int RegisterParent(int busNumber)
{
    struct BlackSharpI801Adapter* wrapper;
    struct i2c_adapter* parent;
    struct pci_dev* pciDevice;
    int result;

    if (s_adapterCount >= BLACKSHARP_I801_MAX_ADAPTERS)
    {
        return -ENOSPC;
    }

    parent = i2c_get_adapter(busNumber);
    if (!parent)
    {
        return -ENODEV;
    }

    if (!IsI801Parent(parent, &pciDevice))
    {
        i2c_put_adapter(parent);

        return -ENODEV;
    }

    // Direct I801 register access is valid only when BAR 4 describes a nonzero I/O-port resource.
    if (!(pci_resource_flags(pciDevice, 4) & IORESOURCE_IO) || !pci_resource_start(pciDevice, 4))
    {
        i2c_put_adapter(parent);

        return -EOPNOTSUPP;
    }

    wrapper = kzalloc(sizeof(*wrapper), GFP_KERNEL);
    if (!wrapper)
    {
        i2c_put_adapter(parent);

        return -ENOMEM;
    }

    wrapper->parent = parent;
    wrapper->pciDevice = pciDevice;
    wrapper->smbusBaseAddress = pci_resource_start(pciDevice, 4);
    wrapper->adapter.owner = THIS_MODULE;
    wrapper->adapter.algo = &s_i801Algorithm;
    wrapper->adapter.dev.parent = &pciDevice->dev;

    // Do not auto-probe a duplicate set of kernel I2C clients on the forwarding adapter.
    wrapper->adapter.class = 0;
    wrapper->adapter.timeout = parent->timeout;
    wrapper->adapter.retries = parent->retries;

    strscpy(wrapper->adapter.name, "BlackSharp I801 adapter", sizeof(wrapper->adapter.name));
    i2c_set_adapdata(&wrapper->adapter, wrapper);

    // Publish the fully initialized adapter only after all parent references and callbacks are in place.
    result = i2c_add_adapter(&wrapper->adapter);

    if (result)
    {
        kfree(wrapper);
        i2c_put_adapter(parent);

        return result;
    }

    s_adapters[s_adapterCount++] = wrapper;

    pr_info("blacksharp_i801: i2c-%d forwards to i2c-%d at %04lx\n",
        wrapper->adapter.nr,
        parent->nr,
        wrapper->smbusBaseAddress);

    return 0;
}

/** UnregisterAll - Removes every wrapper and releases its retained parent-adapter reference. */
static void UnregisterAll(void)
{
    // Reverse registration order and decrement the count first so partial initialization is also safe to unwind.
    while (s_adapterCount)
    {
        struct BlackSharpI801Adapter* wrapper = s_adapters[--s_adapterCount];

        i2c_del_adapter(&wrapper->adapter);
        i2c_put_adapter(wrapper->parent);

        kfree(wrapper);
    }
}

/**
 * InitializeI801Module - Registers wrappers for the requested or discovered I801 adapters.
 *
 * Return: Zero on success or a fatal allocation/registration error.
 */
static int __init InitializeI801Module(void)
{
    int bus;
    int result;

    if (s_parentBus >= 0)
    {
        // An explicitly selected but absent bus is not a module-load failure; it may appear after deferred probing.
        result = RegisterParent(s_parentBus);

        return result == -ENODEV ? 0 : result;
    }

    // Inspect adapter numbers zero through 255 because a missing bus does not imply that higher numbers are absent.
    for (bus = 0; bus < BLACKSHARP_I801_SCAN_LIMIT; ++bus)
    {
        result = RegisterParent(bus);
        if (result == -ENOMEM)
        {
            UnregisterAll();

            return result;
        }

        if (s_adapterCount >= BLACKSHARP_I801_MAX_ADAPTERS)
        {
            break;
        }
    }

    if (!s_adapterCount)
    {
        pr_info("blacksharp_i801: no i2c-i801 adapter found\n");
    }

    return 0;
}

/** ExitI801Module - Removes all registered forwarding adapters during module unload. */
static void __exit ExitI801Module(void)
{
    UnregisterAll();
}

module_init(InitializeI801Module);
module_exit(ExitI801Module);

MODULE_AUTHOR("BlackSharp");
MODULE_DESCRIPTION("Allowlisted I801 PROC_CALL READ forwarding adapter");
MODULE_LICENSE("Dual MPL/GPL");
MODULE_VERSION(BLACKSHARP_MODULE_VERSION);
MODULE_SOFTDEP("pre: i2c_i801 i2c_dev");
