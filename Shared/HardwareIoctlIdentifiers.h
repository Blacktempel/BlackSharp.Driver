// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

/// <summary>
/// Identifies the HAWK device type used by both native control-code encoders.
/// </summary>
#define HAWK_DEVICE_TYPE 0x8000

/// <summary>
/// Reserves the core I/O control function range.
/// </summary>
#define HAWK_IOCTL_CORE_BASE 0x800

/// <summary>
/// Reserves the CPU I/O control function range.
/// </summary>
#define HAWK_IOCTL_CPU_BASE 0x840

/// <summary>
/// Reserves the embedded-controller I/O control function range.
/// </summary>
#define HAWK_IOCTL_EMBEDDED_CONTROLLER_BASE 0x860

/// <summary>
/// Reserves the mainboard I/O control function range.
/// </summary>
#define HAWK_IOCTL_MAINBOARD_CHIP_BASE 0x880

/// <summary>
/// Reserves the SMBus I/O control function range.
/// </summary>
#define HAWK_IOCTL_SMBUS_BASE 0x8A0

/// <summary>
/// Reserves the GPU I/O control function range.
/// </summary>
#define HAWK_IOCTL_GPU_BASE 0x8C0

/// <summary>
/// Reserves the ACPI thermal-zone I/O control function range.
/// </summary>
#define HAWK_IOCTL_ACPI_THERMAL_BASE 0x8E0

/// <summary>
/// Reserves the network thermal I/O control function range.
/// </summary>
#define HAWK_IOCTL_NETWORK_THERMAL_BASE 0x900

/// <summary>
/// Reserves the storage I/O control function range.
/// </summary>
#define HAWK_IOCTL_STORAGE_BASE 0x920
