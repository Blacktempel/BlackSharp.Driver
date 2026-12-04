// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "blacksharp_hw_uapi.h"

/**
 * GetVendorName - Converts a kernel ABI vendor code into a diagnostic label.
 * @vendor: Vendor code returned in a controller snapshot.
 *
 * Return: A static printable vendor name.
 */
static const char* GetVendorName(uint16_t vendor)
{
    switch (vendor)
    {
        case BLACKSHARP_VENDOR_NATIONAL:
            return "National";
        case BLACKSHARP_VENDOR_SMSC:
            return "SMSC";
        case BLACKSHARP_VENDOR_NUVOTON_WINBOND:
            return "Nuvoton/Winbond";
        case BLACKSHARP_VENDOR_ITE:
            return "ITE";
        case BLACKSHARP_VENDOR_FINTEK:
            return "Fintek";
        case BLACKSHARP_VENDOR_VIA:
            return "VIA";
        case BLACKSHARP_VENDOR_ASUS_EC:
            return "ASUS EC";
        case BLACKSHARP_VENDOR_ASPEED:
            return "Aspeed";
        case BLACKSHARP_VENDOR_ACPI_EC:
            return "ACPI EC";
        default:
            return "Unknown";
    }
}

/**
 * main - Verifies the hardware-device ABI and prints the detected Super I/O snapshot.
 *
 * Return: Zero when detection and snapshot counts agree; otherwise a nonzero test status.
 */
int main(void)
{
    struct blacksharp_hw_abi_info abi =
    {
        0,
    };

    struct blacksharp_sio_detect detect =
    {
        .size = sizeof(detect),
        .version = BLACKSHARP_HW_ABI_VERSION,
    };

    struct blacksharp_sio_snapshot snapshot =
    {
        0,
    };

    int fd;
    uint32_t i;

    // Open the privileged misc device once so all IOCTLs observe the same module instance.
    fd = open("/dev/blacksharp-hw", O_RDWR | O_CLOEXEC);
    if (fd < 0)
    {
        fprintf(stderr, "open(/dev/blacksharp-hw): %s\n", strerror(errno));

        return 1;
    }

    // Negotiate the binary ABI before sending any packet whose layout depends on that version.
    if (ioctl(fd, BLACKSHARP_HW_IOC_GET_ABI, &abi))
    {
        fprintf(stderr, "GET_ABI: %s\n", strerror(errno));
        close(fd);

        return 1;
    }

    printf("ABI %u, module %u.%u.%u, features 0x%08x\n",
        abi.abi_version,
        abi.module_version_major,
        abi.module_version_minor,
        abi.module_version_patch,
        abi.features);

    if (abi.abi_version != BLACKSHARP_HW_ABI_VERSION)
    {
        fprintf(stderr, "Unsupported ABI version\n");
        close(fd);

        return 1;
    }

    // Detection rebuilds the kernel snapshot; the following snapshot call retrieves its controller descriptions.
    if (ioctl(fd, BLACKSHARP_HW_IOC_SIO_DETECT, &detect))
    {
        fprintf(stderr, "SIO_DETECT: %s\n", strerror(errno));
        close(fd);

        return 1;
    }

    if (ioctl(fd, BLACKSHARP_HW_IOC_SIO_SNAPSHOT, &snapshot))
    {
        fprintf(stderr, "SIO_SNAPSHOT: %s\n", strerror(errno));
        close(fd);

        return 1;
    }

    // Treat every length/count field as untrusted even though it originated in the kernel module under test.
    if (snapshot.size != sizeof(snapshot) || snapshot.version != BLACKSHARP_HW_ABI_VERSION
     || snapshot.chip_count > BLACKSHARP_HW_MAX_CHIPS)
    {
        fprintf(stderr,
            "Invalid snapshot header: size=%u version=%u count=%u\n",
            snapshot.size,
            snapshot.version,
            snapshot.chip_count);

        close(fd);

        return 1;
    }

    printf("Detected chips: %u (detect reported %u)\n", snapshot.chip_count, detect.chip_count);
    // Print controller descriptions up to both the reported count and the fixed ABI array capacity.
    for (i = 0; i < snapshot.chip_count && i < BLACKSHARP_HW_MAX_CHIPS; ++i)
    {
        const struct blacksharp_mainboard_chip_info* chip = &snapshot.chips[i];

        printf("[%u] %-16s id=%08x rev=%08x access=%u flags=%08x "
               "config=%04x base=%04x index=%04x data=%04x bank=%04x ldn=%02x\n",
            i,
            GetVendorName(chip->vendor),
            chip->raw_chip_id,
            chip->raw_revision,
            chip->access_kind,
            chip->flags,
            chip->config_index_port,
            chip->base_address,
            chip->runtime_index_port,
            chip->runtime_data_port,
            chip->runtime_bank_port,
            chip->logical_device_number);
    }

    close(fd);

    return snapshot.chip_count == detect.chip_count ? 0 : 1;
}
