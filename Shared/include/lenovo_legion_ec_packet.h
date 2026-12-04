// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

/**
 * Defines the version of the fixed-size Legion raw register contract.
 */
#define LEGION_EC_VERSION 1U

/**
 * enum legion_ec_operation - Selects a register query, target update, channel restore or session release.
 * @LEGION_EC_QUERY: Reads raw register bytes and the current session state.
 * @LEGION_EC_SET_TARGET: Changes one raw target table, retaining its final protective point.
 * @LEGION_EC_RESTORE: Restores one channel's captured target table.
 * @LEGION_EC_RELEASE: Restores both captured target tables and releases the snapshot.
 */
enum legion_ec_operation
{
    LEGION_EC_QUERY      = 0,
    LEGION_EC_SET_TARGET = 1,
    LEGION_EC_RESTORE    = 2,
    LEGION_EC_RELEASE    = 3
};

/**
 * struct legion_ec_packet - Carries one Legion operation and its raw controller-register results.
 * @Size: Complete packet length in bytes.
 * @Version: Packet ABI version.
 * @Operation: Requested legion_ec_operation value.
 * @FanIndex: Fan table zero or one for channel operations.
 * @TargetRaw: Raw target byte for a set operation; otherwise zero.
 * @ManualMask: Bit mask of target tables modified by the active native session.
 * @Fan1Raw: Unmodified little-endian word at registers C5E0/C5E1.
 * @Fan2Raw: Unmodified little-endian word at registers C5E2/C5E3.
 * @CpuTemperature: Unmodified register C5E6 byte.
 * @GpuTemperature: Unmodified register C5E7 byte.
 * @SensorTemperature: Unmodified register C5E8 byte.
 * @Fan1TargetRaw: Last supplied target byte for modified fan table zero.
 * @Fan2TargetRaw: Last supplied target byte for modified fan table one.
 * @Fan1MaximumRaw: Captured final point for table zero, or its current final point when inactive.
 * @Fan2MaximumRaw: Captured final point for table one, or its current final point when inactive.
 * @ExpectedMaximumRaw: Original final point used by the caller for SetTarget; zero for other operations.
 */
struct legion_ec_packet
{
    unsigned int  Size;
    unsigned int  Version;
    unsigned int  Operation;
    unsigned int  FanIndex;
    unsigned int  TargetRaw;
    unsigned int  ManualMask;
    unsigned int  Fan1Raw;
    unsigned int  Fan2Raw;
    unsigned char CpuTemperature;
    unsigned char GpuTemperature;
    unsigned char SensorTemperature;
    unsigned char Fan1TargetRaw;
    unsigned char Fan2TargetRaw;
    unsigned char Fan1MaximumRaw;
    unsigned char Fan2MaximumRaw;
    unsigned char ExpectedMaximumRaw;
};
