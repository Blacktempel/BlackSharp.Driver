// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#include <linux/acpi.h>
#include <linux/delay.h>
#include <linux/dmi.h>
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/ioport.h>
#include <linux/irqflags.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pci.h>
#include <linux/string.h>

#include "blacksharp_superio.h"
#include "blacksharp_ec_command_policy.h"

/*
 * The implementation is split by responsibility but compiled as one translation unit. This lets the access and
 * embedded-controller paths share the private detection snapshot without exporting writable kernel state.
 */
#include "blacksharp_superio_definitions.inc"
#include "blacksharp_superio_detection.inc"
#include "blacksharp_superio_access.inc"
#include "blacksharp_superio_configuration.inc"
#include "blacksharp_embedded_controller.inc"
#include "blacksharp_gigabyte_ite.inc"

/**
 * AreHardwareWritesAllowed - Reads the module's write-permission setting.
 *
 * Return: Whether new hardware configuration writes are enabled.
 */
bool AreHardwareWritesAllowed(void)
{
    return READ_ONCE(s_allowWrites);
}
