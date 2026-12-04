// SPDX-License-Identifier: MPL-2.0

//Attention: this file is shared between both Windows and Linux native backends.

#pragma once

#include "lenovo_legion_ec_packet.h"
#include "lenovo_legion_ec_identity.h"

/**
 * Defines the ten-byte capacity of each captured fan target table.
 */
#define LEGION_EC_POINTS 10U

/**
 * Counts the controller's two fan tables.
 */
#define LEGION_EC_FANS 2U

/**
 * Defines the 80-byte snapshot of threshold and acceleration tables.
 */
#define LEGION_EC_LAYOUT_BYTES 80U

/**
 * Counts the running curve-state and update-counter bytes retained for restoration.
 */
#define LEGION_EC_CONTROL_BYTES 6U

/**
 * Selects the low update-counter byte in the running-state address array.
 */
#define LEGION_EC_UPDATE_COUNTER_LOW_INDEX 4U

/**
 * Selects the high update-counter byte in the running-state address array.
 */
#define LEGION_EC_UPDATE_COUNTER_HIGH_INDEX 5U

/**
 * Defines the reload byte written to the controller's table-update counter.
 */
#define LEGION_EC_UPDATE_COUNTER_RELOAD 100U

/**
 * Selects the ITE indexed-controller address port.
 */
#define LEGION_EC_INDEX_PORT 0x4EU

/**
 * Selects the ITE indexed-controller data port.
 */
#define LEGION_EC_DATA_PORT 0x4FU

/**
 * Selects the EC address-register selector.
 */
#define LEGION_EC_ADDRESS_SELECTOR 0x2EU

/**
 * Selects the EC register-value selector.
 */
#define LEGION_EC_VALUE_SELECTOR 0x2FU

/**
 * Selects the high byte of a sixteen-bit EC address.
 */
#define LEGION_EC_HIGH_ADDRESS_REGISTER 0x11U

/**
 * Selects the low byte of a sixteen-bit EC address.
 */
#define LEGION_EC_LOW_ADDRESS_REGISTER 0x10U

/**
 * Selects the addressed EC data byte.
 */
#define LEGION_EC_DATA_REGISTER 0x12U

/**
 * Locates the high byte of the EC chip identity.
 */
#define LEGION_EC_CHIP_ID_HIGH 0x2000U

/**
 * Locates the low byte of the EC chip identity.
 */
#define LEGION_EC_CHIP_ID_LOW 0x2001U

/**
 * Locates the number of active curve points.
 */
#define LEGION_EC_POINT_COUNT 0xC535U

/**
 * Locates the first fan's raw target table.
 */
#define LEGION_EC_TARGET_TABLE 0xC540U

/**
 * Gives the spacing between adjacent EC table blocks.
 */
#define LEGION_EC_TABLE_STRIDE 0x10U

/**
 * Locates the acceleration block followed by deceleration and temperature blocks.
 */
#define LEGION_EC_LAYOUT_START 0xC560U

/**
 * Locates the first of three EC temperature bytes.
 */
#define LEGION_EC_TEMPERATURE_START 0xC5E6U

/**
 * Locates the first of four raw fan-register bytes.
 */
#define LEGION_EC_TACH_START 0xC5E0U

/**
 * Lists running curve indices followed by the table-update counters.
 */
static const unsigned short LegionEcControlAddresses[] = { 0xC534, 0xC634, 0xC635, 0xC636, 0xC5FE, 0xC5FF };

/**
 * Lists firmware mode and controller-lock bytes that must remain unchanged during a session.
 */
static const unsigned short LegionEcModeAddresses[] = { 0xC420, 0xC4AB, 0xC5F4 };

/**
 * enum legion_ec_result - Reports a controller operation outcome.
 * @LEGION_EC_SUCCESS: The requested operation completed.
 * @LEGION_EC_UNSUPPORTED: The chip identity or firmware table is unsupported.
 * @LEGION_EC_INVALID: The request does not match the packet contract.
 * @LEGION_EC_IO_FAILURE: A register operation or write verification failed.
 * @LEGION_EC_STATE_CHANGED: Firmware changed a captured table or its layout.
 */
enum legion_ec_result
{
    LEGION_EC_SUCCESS       = 0,
    LEGION_EC_UNSUPPORTED   = 1,
    LEGION_EC_INVALID       = 2,
    LEGION_EC_IO_FAILURE    = 3,
    LEGION_EC_STATE_CHANGED = 4
};

/**
 * struct legion_ec_register_access - Supplies byte operations for the indexed ITE EC.
 * @Context: Platform-specific register transport context.
 * @Read: Reads one addressed byte and returns whether it succeeded.
 * @Write: Writes one addressed byte and returns whether it succeeded.
 */
struct legion_ec_register_access
{
    void* Context;
    bool (*Read)(void* context, unsigned short address, unsigned char* value);
    bool (*Write)(void* context, unsigned short address, unsigned char value);
};

/**
 * struct legion_ec_session - Preserves a controller snapshot and verified writes.
 * @Original: Raw target tables captured before the first modification.
 * @Expected: Target bytes last verified after our writes or rollback.
 * @Attempted: Intended target bytes retained after an incomplete rollback.
 * @Layout: Captured acceleration, deceleration and temperature threshold bytes.
 * @Mode: Captured firmware performance mode and controller-lock bytes.
 * @OriginalControl: Captured current-step, channel-level and update-counter bytes.
 * @PointCount: Captured number of temperature-controlled points.
 * @Active: Whether the snapshot belongs to the native owner.
 * @ModifiedMask: Channels whose captured tables have not been restored.
 * @RecoveryMask: Channels that may contain a mix of expected and attempted target bytes.
 * @TargetRaw: Requested raw target bytes for modified fan tables.
 */
struct legion_ec_session
{
    unsigned char Original[LEGION_EC_FANS][LEGION_EC_POINTS];
    unsigned char Expected[LEGION_EC_FANS][LEGION_EC_POINTS];
    unsigned char Attempted[LEGION_EC_FANS][LEGION_EC_POINTS];
    unsigned char Layout[LEGION_EC_LAYOUT_BYTES];
    unsigned char Mode[3];
    unsigned char OriginalControl[LEGION_EC_CONTROL_BYTES];
    unsigned char PointCount;
    bool          Active;
    unsigned char ModifiedMask;
    unsigned char RecoveryMask;
    unsigned char TargetRaw[LEGION_EC_FANS];
};

/**
 * LegionEcSelectAddress - Selects a sixteen-bit address through the fixed ITE ports.
 * @context: Platform-specific port transport context, forwarded to each write.
 * @writePort: Writes one port byte and returns whether it succeeded, or null.
 * @address: The EC RAM address to select.
 *
 * Return: Whether every selector write succeeded; callers serialize the complete transaction.
 */
static inline bool LegionEcSelectAddress(
    void* context,
    bool (*writePort)(void*, unsigned short, unsigned char),
    unsigned short address)
{
    if (writePort == 0)
    {
        return false;
    }

    // Select the high-address byte, low-address byte and data register through the indexed selector pair.
    return writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_ADDRESS_SELECTOR)
        && writePort(context, LEGION_EC_DATA_PORT, LEGION_EC_HIGH_ADDRESS_REGISTER)
        && writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_VALUE_SELECTOR)
        && writePort(context, LEGION_EC_DATA_PORT, (unsigned char)(address >> 8))
        && writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_ADDRESS_SELECTOR)
        && writePort(context, LEGION_EC_DATA_PORT, LEGION_EC_LOW_ADDRESS_REGISTER)
        && writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_VALUE_SELECTOR)
        && writePort(context, LEGION_EC_DATA_PORT, (unsigned char)address)
        && writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_ADDRESS_SELECTOR)
        && writePort(context, LEGION_EC_DATA_PORT, LEGION_EC_DATA_REGISTER)
        && writePort(context, LEGION_EC_INDEX_PORT, LEGION_EC_VALUE_SELECTOR);
}

/**
 * LegionEcValidatePacket - Checks request fields and reserved bytes.
 * @packet: Complete request packet.
 *
 * Return: Whether packet size, version, operation, fan index and target fields satisfy the request format.
 */
static inline bool LegionEcValidatePacket(const struct legion_ec_packet* packet)
{
    return packet != 0 && packet->Size == sizeof(*packet) && packet->Version == LEGION_EC_VERSION
        && packet->Operation <= LEGION_EC_RELEASE && packet->FanIndex < LEGION_EC_FANS
        && packet->TargetRaw <= 0xFFU
        && (packet->Operation == LEGION_EC_SET_TARGET
            ? packet->ExpectedMaximumRaw != 0
            : packet->TargetRaw == 0 && packet->ExpectedMaximumRaw == 0);
}

/**
 * LegionEcWriteVerified - Writes and reads back one EC byte.
 * @io: Indexed register transport.
 * @address: EC RAM address.
 * @value: Expected byte after the write.
 *
 * Return: Whether the write and its readback agree.
 */
static inline bool LegionEcWriteVerified(
    const struct legion_ec_register_access* io,
    unsigned short address,
    unsigned char value)
{
    unsigned char actual = 0;

    return io->Write(io->Context, address, value) && io->Read(io->Context, address, &actual) && actual == value;
}

/**
 * LegionEcReadTables - Checks the ITE identity and point count, then reads both raw fan target tables.
 * @io: Indexed register transport.
 * @count: Receives the firmware point count.
 * @tables: Receives unmodified target bytes for both fan tables.
 *
 * Return: A legion_ec_result value.
 */
static inline enum legion_ec_result LegionEcReadTables(
    const struct legion_ec_register_access* io,
    unsigned char* count,
    unsigned char tables[LEGION_EC_FANS][LEGION_EC_POINTS])
{
    unsigned char high = 0;
    unsigned char low  = 0;
    unsigned int  fan;
    unsigned int  point;

    if (!io->Read(io->Context, LEGION_EC_CHIP_ID_HIGH, &high)
     || !io->Read(io->Context, LEGION_EC_CHIP_ID_LOW, &low)
     || !io->Read(io->Context, LEGION_EC_POINT_COUNT, count))
    {
        return LEGION_EC_IO_FAILURE;
    }

    if (high != 0x82 || low != 0x27 || *count < 2 || *count > LEGION_EC_POINTS)
    {
        return LEGION_EC_UNSUPPORTED;
    }

    // Read both fan target tables using the validated firmware point count.
    for (fan = 0; fan < LEGION_EC_FANS; ++fan)
    {
        // Read each active point exactly as stored by the controller.
        for (point = 0; point < *count; ++point)
        {
            unsigned char value = 0;

            if (!io->Read(
                io->Context,
                (unsigned short)(LEGION_EC_TARGET_TABLE + fan * LEGION_EC_TABLE_STRIDE + point),
                &value))
            {
                return LEGION_EC_IO_FAILURE;
            }

            tables[fan][point] = value;
        }
    }

    return LEGION_EC_SUCCESS;
}

/**
 * LegionEcReadFingerprint - Reads the 80 threshold/acceleration bytes and three mode/lock bytes.
 * @io: Indexed register transport.
 * @layout: Receives all threshold and acceleration bytes.
 * @mode: Receives the performance-mode and lock bytes.
 *
 * Return: Success after all bytes were read, or an I/O failure.
 */
static inline enum legion_ec_result LegionEcReadFingerprint(
    const struct legion_ec_register_access* io,
    unsigned char* layout,
    unsigned char* mode)
{
    unsigned int index;

    // Read every preserved threshold and acceleration byte in address order.
    for (index = 0; index < LEGION_EC_LAYOUT_BYTES; ++index)
    {
        const unsigned short address = (unsigned short)(LEGION_EC_LAYOUT_START
            + (index / LEGION_EC_POINTS) * LEGION_EC_TABLE_STRIDE + index % LEGION_EC_POINTS);

        if (!io->Read(io->Context, address, &layout[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    // Read the firmware mode and lock bytes that identify the captured configuration.
    for (index = 0; index < sizeof(LegionEcModeAddresses) / sizeof(LegionEcModeAddresses[0]); ++index)
    {
        if (!io->Read(io->Context, LegionEcModeAddresses[index], &mode[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    return LEGION_EC_SUCCESS;
}

/**
 * LegionEcVerifyFingerprint - Compares current layout and mode bytes with the snapshot.
 * @io: Indexed register transport.
 * @session: Captured layout and mode to compare.
 *
 * Return: Success for matching bytes, StateChanged for a mismatch, or an I/O failure.
 */
static inline enum legion_ec_result LegionEcVerifyFingerprint(
    const struct legion_ec_register_access* io,
    const struct legion_ec_session* session)
{
    unsigned char layout[LEGION_EC_LAYOUT_BYTES] = { 0 };
    unsigned char mode[sizeof(LegionEcModeAddresses) / sizeof(LegionEcModeAddresses[0])] = { 0 };
    unsigned int index;

    const enum legion_ec_result result = LegionEcReadFingerprint(io, layout, mode);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    // Compare every threshold and acceleration byte with its captured value.
    for (index = 0; index < LEGION_EC_LAYOUT_BYTES; ++index)
    {
        if (layout[index] != session->Layout[index])
        {
            return LEGION_EC_STATE_CHANGED;
        }
    }

    // Compare all three firmware-mode and lock bytes with the captured configuration.
    for (index = 0; index < sizeof(LegionEcModeAddresses) / sizeof(LegionEcModeAddresses[0]); ++index)
    {
        if (mode[index] != session->Mode[index])
        {
            return LEGION_EC_STATE_CHANGED;
        }
    }

    return LEGION_EC_SUCCESS;
}

/**
 * LegionEcCapture - Captures and rechecks target, layout and update-state bytes.
 * @io: Indexed register transport.
 * @session: Receives the snapshot only after consecutive table and fingerprint reads agree.
 *
 * Return: A legion_ec_result value; changing firmware state is rejected before writes.
 */
static inline enum legion_ec_result LegionEcCapture(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session)
{
    struct legion_ec_session captured = { 0 };
    unsigned char confirmedCount = 0;
    unsigned int index;
    unsigned int fan;
    unsigned int point;

    enum legion_ec_result result = LegionEcReadTables(io, &captured.PointCount, captured.Original);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    result = LegionEcReadFingerprint(io, captured.Layout, captured.Mode);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    // Capture the mutable running state that a table update can touch.
    for (index = 0; index < sizeof(LegionEcControlAddresses) / sizeof(LegionEcControlAddresses[0]); ++index)
    {
        if (!io->Read(io->Context, LegionEcControlAddresses[index], &captured.OriginalControl[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    result = LegionEcReadTables(io, &confirmedCount, captured.Expected);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    if (confirmedCount != captured.PointCount)
    {
        return LEGION_EC_STATE_CHANGED;
    }

    // Validate both complete protection baselines against the second table read.
    for (fan = 0; fan < LEGION_EC_FANS; ++fan)
    {
        if (captured.Original[fan][captured.PointCount - 1] == 0)
        {
            return LEGION_EC_UNSUPPORTED;
        }

        // Reject changed target bytes and nonmonotonic original curves.
        for (point = 0; point < captured.PointCount; ++point)
        {
            if (captured.Original[fan][point] != captured.Expected[fan][point])
            {
                return LEGION_EC_STATE_CHANGED;
            }

            if (point > 0 && captured.Original[fan][point] < captured.Original[fan][point - 1])
            {
                return LEGION_EC_UNSUPPORTED;
            }
        }
    }

    result = LegionEcVerifyFingerprint(io, &captured);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    captured.Active = true;
    *session        = captured;

    return LEGION_EC_SUCCESS;
}

/**
 * LegionEcVerifySession - Checks captured layout and the last verified target bytes.
 * @io: Indexed register transport.
 * @session: Snapshot cleared when original tables returned and pending control recovery is complete or superseded by firmware.
 *
 * Firmware changes with remaining modified target bytes retain the snapshot and
 * reject restoration until a known table state and fingerprint match again.
 * Returning from different expected targets to original table bytes releases
 * normal ownership. Pending rollback remains until restored or superseded by a changed firmware fingerprint.
 *
 * Return: A legion_ec_result value; unexpected firmware changes cause no writes.
 */
static inline enum legion_ec_result LegionEcVerifySession(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session)
{
    unsigned char count = 0;
    unsigned char tables[LEGION_EC_FANS][LEGION_EC_POINTS] = { { 0 } };
    unsigned int fan;
    unsigned int point;
    bool original = true;
    bool expected = true;
    bool firmwareRestored;
    enum legion_ec_result result;

    if (!session->Active)
    {
        return LEGION_EC_SUCCESS;
    }

    result = LegionEcReadTables(io, &count, tables);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    if (count != session->PointCount)
    {
        return LEGION_EC_STATE_CHANGED;
    }

    // Compare both fan tables with the original and the last successful write.
    for (fan = 0; fan < LEGION_EC_FANS; ++fan)
    {
        // Include the final protective point in every table comparison.
        for (point = 0; point < count; ++point)
        {
            original = original && tables[fan][point] == session->Original[fan][point];
            expected = expected && (tables[fan][point] == session->Expected[fan][point]
                || ((session->RecoveryMask & (1U << fan)) != 0 && tables[fan][point] == session->Attempted[fan][point]));
        }
    }

    // Our own flat-table target can equal the original bytes while running control state is still modified.
    firmwareRestored = original && !expected && session->ModifiedMask != 0 && session->RecoveryMask == 0;

    if (!firmwareRestored)
    {
        result = LegionEcVerifyFingerprint(io, session);

        if (result == LEGION_EC_STATE_CHANGED && original && session->ModifiedMask != 0)
        {
            // A new firmware mode already owns both original tables; captured control bytes are stale.
            firmwareRestored = true;
        }
        else if (result != LEGION_EC_SUCCESS)
        {
            return result;
        }
    }

    if (firmwareRestored)
    {
        session->Active       = false;
        session->ModifiedMask = 0;
        session->RecoveryMask = 0;
        session->TargetRaw[0] = 0;
        session->TargetRaw[1] = 0;

        return LEGION_EC_SUCCESS;
    }

    return expected ? LEGION_EC_SUCCESS : LEGION_EC_STATE_CHANGED;
}

/**
 * LegionEcQuery - Reads raw fan and temperature registers and owned target bytes.
 * @io: Indexed register transport.
 * @session: Current session, or an empty session for passive discovery.
 * @packet: Receives unmodified register contents and table limits; request fields are retained.
 *
 * Return: A legion_ec_result value; incomplete writes cannot report confirmed target bytes.
 */
static inline enum legion_ec_result LegionEcQuery(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session,
    struct legion_ec_packet* packet)
{
    unsigned char count = 0;
    unsigned char tables[LEGION_EC_FANS][LEGION_EC_POINTS] = { { 0 } };
    unsigned char tach[4] = { 0 };
    unsigned char temperatures[3] = { 0 };
    unsigned int index;

    enum legion_ec_result result = LegionEcVerifySession(io, session);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    if (session->RecoveryMask != 0)
    {
        return LEGION_EC_IO_FAILURE;
    }

    result = LegionEcReadTables(io, &count, tables);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    // Read both pairs of fan-register bytes in their native little-endian order.
    for (index = 0; index < 4; ++index)
    {
        if (!io->Read(io->Context, (unsigned short)(LEGION_EC_TACH_START + index), &tach[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    // Copy the three temperature-register bytes without interpreting their contents.
    for (index = 0; index < 3; ++index)
    {
        if (!io->Read(io->Context, (unsigned short)(LEGION_EC_TEMPERATURE_START + index), &temperatures[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    packet->Fan1Raw           = (unsigned int)tach[0] | ((unsigned int)tach[1] << 8);
    packet->Fan2Raw           = (unsigned int)tach[2] | ((unsigned int)tach[3] << 8);
    packet->CpuTemperature    = temperatures[0];
    packet->GpuTemperature    = temperatures[1];
    packet->SensorTemperature = temperatures[2];
    packet->ManualMask        = session->ModifiedMask;
    packet->Fan1TargetRaw     = session->TargetRaw[0];
    packet->Fan2TargetRaw     = session->TargetRaw[1];
    packet->Fan1MaximumRaw    = session->Active ? session->Original[0][session->PointCount - 1] : tables[0][count - 1];
    packet->Fan2MaximumRaw    = session->Active ? session->Original[1][session->PointCount - 1] : tables[1][count - 1];

    return LEGION_EC_SUCCESS;
}

/**
 * LegionEcUpdateTable - Checks and writes one target table, retaining saved bytes for rollback on failure.
 * @io: Indexed register transport.
 * @session: Snapshot retained while any channel is modified.
 * @fan: Fan channel zero or one.
 * @values: New raw target table with the unchanged final protective point.
 * @restoring: Whether to restore captured running state when both fans become original.
 *
 * Firmware can change registers between host operations. The table and fingerprint checks
 * detect observed inconsistencies; they do not lock firmware execution.
 *
 * Return: Success after verified writes; changed firmware prevents rollback into a stale mode.
 */
static inline enum legion_ec_result LegionEcUpdateTable(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session,
    unsigned char fan,
    const unsigned char* values,
    bool restoring)
{
    unsigned char previousState[LEGION_EC_CONTROL_BYTES] = { 0 };
    unsigned char previousValues[LEGION_EC_POINTS] = { 0 };
    unsigned int point;
    unsigned int index;
    bool succeeded;
    bool rollback;

    const unsigned short table   = (unsigned short)(LEGION_EC_TARGET_TABLE + fan * LEGION_EC_TABLE_STRIDE);
    const unsigned char  oldMask = session->ModifiedMask;
    const unsigned char  bit     = (unsigned char)(1U << fan);

    enum legion_ec_result result;

    // Capture the mutable running state for rollback of this transaction.
    for (index = 0; index < sizeof(LegionEcControlAddresses) / sizeof(LegionEcControlAddresses[0]); ++index)
    {
        if (!io->Read(io->Context, LegionEcControlAddresses[index], &previousState[index]))
        {
            return LEGION_EC_IO_FAILURE;
        }
    }

    // Read every immediate target byte and reject values outside the owned write baseline.
    for (point = 0; point < session->PointCount; ++point)
    {
        if (!io->Read(io->Context, (unsigned short)(table + point), &previousValues[point]))
        {
            return LEGION_EC_IO_FAILURE;
        }

        if (previousValues[point] != session->Expected[fan][point]
         && ((session->RecoveryMask & bit) == 0 || previousValues[point] != session->Attempted[fan][point]))
        {
            return LEGION_EC_STATE_CHANGED;
        }
    }

    result = LegionEcVerifySession(io, session);

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    if (!session->Active)
    {
        return LEGION_EC_STATE_CHANGED;
    }

    session->ModifiedMask = (unsigned char)(oldMask | bit);

    // Firmware advances these counters independently, so only static target bytes require equal readback.
    succeeded = io->Write(io->Context, LegionEcControlAddresses[LEGION_EC_UPDATE_COUNTER_LOW_INDEX], 0)
        && io->Write(io->Context, LegionEcControlAddresses[LEGION_EC_UPDATE_COUNTER_HIGH_INDEX], 0);

    // Write the selected table's active target bytes, including its unchanged final OEM point.
    for (point = 0; succeeded && point < session->PointCount; ++point)
    {
        succeeded = LegionEcWriteVerified(io, (unsigned short)(table + point), values[point]);
    }

    // Reset running indices or restore the captured running state for the final restored fan.
    for (index = 0; succeeded && index < sizeof(LegionEcControlAddresses) / sizeof(LegionEcControlAddresses[0]); ++index)
    {
        const bool          lastRestore = restoring && (oldMask & (unsigned char)~bit) == 0;

        const unsigned char value       = lastRestore
            ? session->OriginalControl[index]
            : (index == LEGION_EC_UPDATE_COUNTER_LOW_INDEX ? LEGION_EC_UPDATE_COUNTER_RELOAD : 0);

        succeeded = io->Write(io->Context, LegionEcControlAddresses[index], value);
    }

    result = succeeded ? LegionEcVerifyFingerprint(io, session) : LEGION_EC_IO_FAILURE;

    // Confirm all final target bytes after the complete transaction and fingerprint read.
    for (point = 0; result == LEGION_EC_SUCCESS && point < session->PointCount; ++point)
    {
        unsigned char actual = 0;

        if (!io->Read(io->Context, (unsigned short)(table + point), &actual))
        {
            result = LEGION_EC_IO_FAILURE;
        }
        else if (actual != values[point])
        {
            result = LEGION_EC_STATE_CHANGED;
        }
    }

    if (result == LEGION_EC_SUCCESS)
    {
        // Publish only the complete table that passed both transaction checks.
        for (point = 0; point < session->PointCount; ++point)
        {
            session->Expected[fan][point] = values[point];
        }

        session->RecoveryMask = (unsigned char)(session->RecoveryMask & (unsigned char)~bit);

        return LEGION_EC_SUCCESS;
    }

    rollback = result != LEGION_EC_STATE_CHANGED;

    if (rollback)
    {
        const enum legion_ec_result fingerprint = LegionEcVerifyFingerprint(io, session);

        if (fingerprint != LEGION_EC_SUCCESS)
        {
            rollback = false;
            result   = fingerprint;
        }
    }

    if (rollback)
    {
        // Restore every saved target byte, continuing after individual rollback failures.
        for (point = 0; point < session->PointCount; ++point)
        {
            const bool written = LegionEcWriteVerified(io, (unsigned short)(table + point), previousValues[point]);

            rollback = written && rollback;
        }

        // Restore all six saved running-state bytes after attempting to restore the target table.
        for (index = 0; index < sizeof(LegionEcControlAddresses) / sizeof(LegionEcControlAddresses[0]); ++index)
        {
            const bool written = io->Write(io->Context, LegionEcControlAddresses[index], previousState[index]);

            rollback = written && rollback;
        }

        {
            const enum legion_ec_result fingerprint = LegionEcVerifyFingerprint(io, session);

            if (fingerprint != LEGION_EC_SUCCESS)
            {
                rollback = false;
                result   = fingerprint;
            }
        }
    }

    if (rollback)
    {
        session->ModifiedMask = oldMask;
    }
    else
    {
        session->RecoveryMask = (unsigned char)(session->RecoveryMask | bit);

        // Retain both owned values per byte so an unchanged firmware mode can retry restoration.
        for (point = 0; point < session->PointCount; ++point)
        {
            session->Expected[fan][point]  = previousValues[point];
            session->Attempted[fan][point] = values[point];
        }
    }

    return result == LEGION_EC_STATE_CHANGED ? LEGION_EC_STATE_CHANGED : LEGION_EC_IO_FAILURE;
}

/**
 * LegionEcSetTarget - Writes one raw target byte to the ordinary points of a fan table.
 * @io: Indexed register transport.
 * @session: Captures the original tables on the first write.
 * @fan: Fan table zero or one.
 * @targetRaw: Raw target byte, which must not exceed the table's captured final point.
 * @expectedMaximumRaw: Final point used by the caller to calculate the raw target.
 *
 * Return: A legion_ec_result value; the final OEM point is retained.
 */
static inline enum legion_ec_result LegionEcSetTarget(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session,
    unsigned char fan,
    unsigned char targetRaw,
    unsigned char expectedMaximumRaw)
{
    unsigned char values[LEGION_EC_POINTS] = { 0 };
    unsigned int point;
    bool captured;
    enum legion_ec_result result;

    if (fan >= LEGION_EC_FANS || expectedMaximumRaw == 0)
    {
        return LEGION_EC_INVALID;
    }

    result   = LegionEcVerifySession(io, session);
    captured = result == LEGION_EC_SUCCESS && !session->Active;

    if (captured)
    {
        result = LegionEcCapture(io, session);
    }

    if (result != LEGION_EC_SUCCESS)
    {
        return result;
    }

    if (expectedMaximumRaw != session->Original[fan][session->PointCount - 1])
    {
        if (captured)
        {
            session->Active = false;
        }

        return LEGION_EC_STATE_CHANGED;
    }

    if (targetRaw > session->Original[fan][session->PointCount - 1])
    {
        if (captured)
        {
            session->Active = false;
        }

        return LEGION_EC_INVALID;
    }

    // Copy the caller's target byte into each ordinary point, retaining the final OEM point.
    for (point = 0; point + 1 < session->PointCount; ++point)
    {
        values[point] = targetRaw;
    }

    values[session->PointCount - 1] = session->Original[fan][session->PointCount - 1];
    result                        = LegionEcUpdateTable(io, session, fan, values, false);

    if (result == LEGION_EC_SUCCESS)
    {
        session->TargetRaw[fan] = targetRaw;
    }
    else if (captured && session->ModifiedMask == 0 && session->RecoveryMask == 0)
    {
        session->Active = false;
    }

    return result;
}

/**
 * LegionEcRestore - Restores one fan table if firmware still matches the captured mode.
 * @io: Indexed register transport.
 * @session: Snapshot whose modified channel bit is cleared only after verified restoration.
 * @fan: Fan table zero or one.
 *
 * Return: A legion_ec_result value.
 */
static inline enum legion_ec_result LegionEcRestore(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session,
    unsigned char fan)
{
    enum legion_ec_result result;

    if (fan >= LEGION_EC_FANS)
    {
        return LEGION_EC_INVALID;
    }

    result = LegionEcVerifySession(io, session);

    if (result != LEGION_EC_SUCCESS || !session->Active || (session->ModifiedMask & (1U << fan)) == 0)
    {
        return result;
    }

    result = LegionEcUpdateTable(io, session, fan, session->Original[fan], true);

    if (result == LEGION_EC_SUCCESS)
    {
        session->ModifiedMask = (unsigned char)(session->ModifiedMask & ~(1U << fan));
        session->TargetRaw[fan] = 0;

        if (session->ModifiedMask == 0)
        {
            session->Active = false;
        }
    }

    return result;
}

/**
 * LegionEcRelease - Restores all modified fan tables from the owned snapshot.
 * @io: Indexed register transport.
 * @session: Snapshot retained if a restoration fails.
 *
 * Return: A legion_ec_result value.
 */
static inline enum legion_ec_result LegionEcRelease(
    const struct legion_ec_register_access* io,
    struct legion_ec_session* session)
{
    unsigned int fan;
    enum legion_ec_result result;

    // Restore each modified fan while retaining the snapshot if any operation fails.
    for (fan = 0; fan < LEGION_EC_FANS; ++fan)
    {
        result = LegionEcRestore(io, session, (unsigned char)fan);

        if (result != LEGION_EC_SUCCESS)
        {
            return result;
        }
    }

    session->Active = false;

    return LEGION_EC_SUCCESS;
}
