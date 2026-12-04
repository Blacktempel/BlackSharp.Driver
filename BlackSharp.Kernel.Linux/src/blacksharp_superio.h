// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#ifndef BLACKSHARP_SUPERIO_H
#define BLACKSHARP_SUPERIO_H

#include <linux/types.h>

#include "blacksharp_hw_uapi.h"

struct file;

/** DetectSuperIo - Rebuilds the kernel's fixed-capacity array of supported Super I/O controllers. */
int DetectSuperIo(struct blacksharp_sio_detect* request);

/** GetSuperIoSnapshot - Copies the current detected-controller snapshot to the caller. */
int GetSuperIoSnapshot(struct blacksharp_sio_snapshot* snapshot);

/** AccessSuperIo - Executes one validated configuration or runtime register transaction. */
int AccessSuperIo(struct blacksharp_mainboard_register_access* packet);

/** ExecuteEmbeddedControllerCommand - Executes one validated command on a detected embedded controller. */
int ExecuteEmbeddedControllerCommand(struct blacksharp_ec_command* packet);

/** ReadEmbeddedControllerMmio - Reads a scalar at a validated offset in a kernel-resolved controller MMIO window. */
int ReadEmbeddedControllerMmio(struct blacksharp_ec_mmio_read* packet);

/** ControlGigabyteIte - Applies a fixed command to the GIGABYTE ITE session. */
int ControlGigabyteIte(struct file* file, struct blacksharp_gigabyte_ite_packet* packet);

/** ReleaseGigabyteIteFile - Restores the register of a closing owner. */
void ReleaseGigabyteIteFile(struct file* file);

/** ShutdownGigabyteIte - Attempts the final restoration of a retained snapshot. */
void ShutdownGigabyteIte(void);

/** ReadSuperIoConfiguration - Reads a byte and restores optional logical-device selection. */
int ReadSuperIoConfiguration(struct blacksharp_sio_configuration_read* packet);

/** ControlSuperIoConfiguration - Clears the Nuvoton runtime lock after exact live identification. */
int ControlSuperIoConfiguration(struct blacksharp_sio_configuration_control* packet);

/** RegisterSuperIoTransport - Verifies metadata against the live kernel-owned transport. */
int RegisterSuperIoTransport(struct blacksharp_sio_transport_registration* packet);

/**
 * AreHardwareWritesAllowed - Reads the module's write-permission setting.
 *
 * Return: Whether new hardware configuration writes are enabled.
 */
bool AreHardwareWritesAllowed(void);

#endif // BLACKSHARP_SUPERIO_H
