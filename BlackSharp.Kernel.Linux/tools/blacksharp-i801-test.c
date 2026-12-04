// SPDX-License-Identifier: MPL-2.0

#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/** ShowUsage - Prints the intentionally explicit opt-in syntax for the mutating SPD page test. */
static void ShowUsage(const char* program)
{
    fprintf(stderr,
        "Usage: %s --adapter N --address 0x50 --page N --execute\n"
        "This changes the selected DDR5 SPD page. Use only on the BlackSharp "
        "virtual I801 adapter.\n",
        program);
}

/**
 * TryParseNumber - Parses an entire integer argument and checks it against the supplied maximum.
 * @text: Command-line value in decimal or C-style hexadecimal notation.
 * @maximum: Inclusive policy limit for the option.
 * @value: Receives the parsed value on success.
 *
 * Return: true only when the entire string is valid and within range.
 */
static bool TryParseNumber(const char* text, unsigned long maximum, unsigned long* value)
{
    char* end;
    unsigned long parsed;

    errno = 0;
    parsed = strtoul(text, &end, 0);
    if (errno || !*text || *end || parsed > maximum)
    {
        return false;
    }

    *value = parsed;

    return true;
}

/**
 * main - Executes one allowlisted DDR5 SPD page process call against the wrapper adapter.
 *
 * Return: Zero on success, one for an I/O failure, or two for invalid/unsafe arguments.
 */
int main(int argc, char** argv)
{
    union i2c_smbus_data data =
    {
        0,
    };

    struct i2c_smbus_ioctl_data request =
    {
        .read_write = I2C_SMBUS_READ,
        .command = 0x0B,
        .size = I2C_SMBUS_PROC_CALL,
        .data = &data,
    };

    unsigned long adapter = 0;
    unsigned long address = 0;
    unsigned long page    = 0;

    bool hasAdapter = false;
    bool hasAddress = false;
    bool hasPage    = false;
    bool execute    = false;

    char path[64];
    char namePath[128];
    char name[128] =
    {
        0,
    };

    int nameFile;
    int fd;
    int i;

    // Parse without implicit defaults: every hardware coordinate and the --execute acknowledgement are mandatory.
    for (i = 1; i < argc; ++i)
    {
        if (!strcmp(argv[i], "--execute"))
        {
            execute = true;
        }
        else if (i + 1 < argc && !strcmp(argv[i], "--adapter"))
        {
            hasAdapter = TryParseNumber(argv[++i], 65535, &adapter);
        }
        else if (i + 1 < argc && !strcmp(argv[i], "--address"))
        {
            hasAddress = TryParseNumber(argv[++i], 0x7F, &address);
        }
        else if (i + 1 < argc && !strcmp(argv[i], "--page"))
        {
            hasPage = TryParseNumber(argv[++i], 0x07, &page);
        }
        else
        {
            ShowUsage(argv[0]);

            return 2;
        }
    }

    if (!hasAdapter || !hasAddress || !hasPage || !execute || address < 0x50 || address > 0x57)
    {
        ShowUsage(argv[0]);

        return 2;
    }

    // Verify the sysfs adapter name before I2C_SLAVE_FORCE can bypass normal kernel client ownership.
    snprintf(namePath, sizeof(namePath), "/sys/class/i2c-dev/i2c-%lu/name", adapter);
    nameFile = open(namePath, O_RDONLY | O_CLOEXEC);
    if (nameFile < 0 || read(nameFile, name, sizeof(name) - 1) <= 0)
    {
        fprintf(stderr, "Cannot read %s: %s\n", namePath, strerror(errno));
        if (nameFile >= 0)
        {
            close(nameFile);
        }

        return 1;
    }

    close(nameFile);
    if (strncmp(name, "BlackSharp I801 adapter", 23))
    {
        fprintf(stderr, "i2c-%lu is not a BlackSharp I801 adapter: %s", adapter, name);

        return 1;
    }

    snprintf(path, sizeof(path), "/dev/i2c-%lu", adapter);
    fd = open(path, O_RDWR | O_CLOEXEC);
    if (fd < 0)
    {
        fprintf(stderr, "open(%s): %s\n", path, strerror(errno));

        return 1;
    }

    if (ioctl(fd, I2C_SLAVE_FORCE, address))
    {
        fprintf(stderr, "I2C_SLAVE_FORCE: %s\n", strerror(errno));
        close(fd);

        return 1;
    }

    // PROC_CALL READ is the special transaction implemented by the BlackSharp forwarding adapter.
    data.word = (uint16_t)page;
    if (ioctl(fd, I2C_SMBUS, &request))
    {
        fprintf(stderr, "PROC_CALL READ: %s\n", strerror(errno));
        close(fd);

        return 1;
    }

    printf("PROC_CALL READ succeeded on i2c-%lu address 0x%02lx page %lu; "
           "response=0x%04x\n",
        adapter,
        address,
        page,
        data.word);

    if (page)
    {
        // Leave the SPD hub on page zero so later readers start from the JEDEC-defined default state.
        data.word = 0;

        if (ioctl(fd, I2C_SMBUS, &request))
        {
            fprintf(stderr, "Restoring SPD page zero failed: %s\n", strerror(errno));
            close(fd);

            return 1;
        }

        printf("Restored SPD page zero; response=0x%04x\n", data.word);
    }

    close(fd);

    return 0;
}
