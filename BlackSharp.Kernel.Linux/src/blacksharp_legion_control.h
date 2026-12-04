// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#pragma once

#include <linux/fs.h>

#include "lenovo_legion_ec_packet.h"

/**
 * ControlLegionEc - Executes a validated query, target change, or original-table restoration.
 * @file: The kernel file that owns a write session.
 * @packet: The fixed request and response packet.
 *
 * Return: Zero on success or a negative errno on failure.
 */
int ControlLegionEc(struct file* file, struct legion_ec_packet* packet);

/**
 * ReleaseLegionEcFile - Attempts restoration of a closing file's tables and retains failed recovery.
 * @file: The kernel file whose session is being released.
 */
void ReleaseLegionEcFile(struct file* file);

/**
 * ShutdownLegionEc - Retries any pending table restoration during module teardown.
 */
void ShutdownLegionEc(void);
