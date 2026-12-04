// SPDX-License-Identifier: MPL-2.0

#include <cstdio>

#include "Shared/include/lenovo_legion_ec_impl.h"

namespace
{
    /// <summary>
    /// Emulates the byte-addressed Legion EC and selected failed transactions.
    /// </summary>
    struct LegionEcFixture
    {
        /// <summary>
        /// Stores the register bytes returned by the emulated EC.
        /// </summary>
        unsigned char  Registers[65536]      = {};

        /// <summary>
        /// Counts attempted register writes, including injected failures.
        /// </summary>
        unsigned int   WriteCount            = 0;

        /// <summary>
        /// Selects the first write attempt that returns a transport failure, or zero.
        /// </summary>
        unsigned int   FirstFailedWrite      = 0;

        /// <summary>
        /// Selects a second write attempt that returns a transport failure, or zero.
        /// </summary>
        unsigned int   SecondFailedWrite     = 0;

        /// <summary>
        /// Selects a register whose reads fail, or a value outside the address range.
        /// </summary>
        unsigned int   FailedReadAddress     = 65536;

        /// <summary>
        /// Emulates firmware advancing its mutable update counter after each write.
        /// </summary>
        bool           AdvanceUpdateCounter  = false;

        /// <summary>
        /// Selects a read address that triggers an emulated firmware-mode change.
        /// </summary>
        unsigned short ChangeReadAddress     = 0xFFFF;

        /// <summary>
        /// Selects the one-based read occurrence at the trigger address.
        /// </summary>
        unsigned int   ChangeReadMatch       = 1;

        /// <summary>
        /// Counts reads of the selected firmware-change trigger address.
        /// </summary>
        unsigned int   ReadMatches           = 0;

        /// <summary>
        /// Selects the write attempt that changes the emulated firmware mode, or zero.
        /// </summary>
        unsigned int   ChangeWriteNumber     = 0;

        /// <summary>
        /// Records whether the configured firmware change was already applied.
        /// </summary>
        bool           FirmwareChanged       = false;

        /// <summary>
        /// Stores the addressed ports of one indexed-address selector sequence.
        /// </summary>
        unsigned short WrittenPorts[11]      = {};

        /// <summary>
        /// Stores the byte sent to each port in the selector sequence.
        /// </summary>
        unsigned char  WrittenPortValues[11] = {};

        /// <summary>
        /// Counts attempted selector-port writes.
        /// </summary>
        unsigned int   PortWriteCount        = 0;

        /// <summary>
        /// Selects the port-write attempt that fails, or zero when all writes succeed.
        /// </summary>
        unsigned int   FailedPortWrite       = 0;

        /// <summary>
        /// Seeds the fan tables and sensor registers used by the Legion fixture.
        /// </summary>
        LegionEcFixture()
        {
            Registers[0x2000] = 0x82;
            Registers[0x2001] = 0x27;
            Registers[0xC535] = 3;
            Registers[0xC540] = 10;
            Registers[0xC541] = 20;
            Registers[0xC542] = 40;
            Registers[0xC550] = 12;
            Registers[0xC551] = 24;
            Registers[0xC552] = 48;
            Registers[0xC534] = 2;
            Registers[0xC634] = 1;
            Registers[0xC635] = 2;
            Registers[0xC636] = 1;
            Registers[0xC5FE] = 60;
            Registers[0xC5FF] = 2;
            Registers[0xC5E0] = 0xA0;
            Registers[0xC5E1] = 0x0F;
            Registers[0xC5E2] = 0xB8;
            Registers[0xC5E3] = 0x0B;
            Registers[0xC5E6] = 51;
            Registers[0xC5E7] = 52;
            Registers[0xC5E8] = 53;

            // Fill all eight preserved acceleration and thermal-threshold rows.
            for (unsigned int index = 0; index < LEGION_EC_LAYOUT_BYTES; ++index)
            {
                Registers[0xC560 + (index / 10) * 0x10 + index % 10] = static_cast<unsigned char>(index + 1);
            }
        }

        /// <summary>
        /// Changes the emulated performance mode and one thermal-threshold byte.
        /// </summary>
        void ChangeFirmwareMode()
        {
            ++Registers[0xC420];
            ++Registers[0xC580];

            FirmwareChanged = true;
        }

        /// <summary>
        /// Reads an emulated byte unless that address has an injected failure.
        /// </summary>
        /// <param name="context">The register fixture.</param>
        /// <param name="address">The EC RAM byte address.</param>
        /// <param name="value">Receives the register byte on success.</param>
        /// <returns>Whether the emulated register operation succeeded.</returns>
        static bool Read(void* context, unsigned short address, unsigned char* value)
        {
            auto& fixture = *static_cast<LegionEcFixture*>(context);

            if (address == fixture.FailedReadAddress)
            {
                return false;
            }

            if (address == fixture.ChangeReadAddress)
            {
                ++fixture.ReadMatches;

                if (!fixture.FirmwareChanged && fixture.ReadMatches == fixture.ChangeReadMatch)
                {
                    fixture.ChangeFirmwareMode();
                }
            }

            *value = fixture.Registers[address];
            return true;
        }

        /// <summary>
        /// Writes an emulated byte unless the attempt has an injected failure.
        /// </summary>
        /// <param name="context">The register fixture.</param>
        /// <param name="address">The EC RAM byte address.</param>
        /// <param name="value">The requested register byte.</param>
        /// <returns>Whether the emulated register operation succeeded.</returns>
        static bool Write(void* context, unsigned short address, unsigned char value)
        {
            auto& fixture = *static_cast<LegionEcFixture*>(context);

            ++fixture.WriteCount;

            if (fixture.WriteCount == fixture.FirstFailedWrite || fixture.WriteCount == fixture.SecondFailedWrite)
            {
                return false;
            }

            fixture.Registers[address] = value;

            if (fixture.AdvanceUpdateCounter && address == 0xC5FE)
            {
                ++fixture.Registers[address];
            }

            if (!fixture.FirmwareChanged && fixture.WriteCount == fixture.ChangeWriteNumber)
            {
                fixture.ChangeFirmwareMode();
            }

            return true;
        }

        /// <summary>
        /// Captures a selector-port write and applies the configured transport failure.
        /// </summary>
        /// <param name="context">The register fixture.</param>
        /// <param name="port">The addressed I/O port.</param>
        /// <param name="value">The selector byte.</param>
        /// <returns>Whether the port write was captured successfully.</returns>
        static bool WritePort(void* context, unsigned short port, unsigned char value)
        {
            auto& fixture = *static_cast<LegionEcFixture*>(context);

            if (fixture.PortWriteCount >= 11)
            {
                return false;
            }

            fixture.WrittenPorts[fixture.PortWriteCount]      = port;
            fixture.WrittenPortValues[fixture.PortWriteCount] = value;

            ++fixture.PortWriteCount;

            return fixture.PortWriteCount != fixture.FailedPortWrite;
        }

        /// <summary>
        /// Binds shared controller operations to this fixture.
        /// </summary>
        /// <returns>The emulated register transport.</returns>
        legion_ec_register_access CreateIo()
        {
            return { this, Read, Write };
        }
    };

    /// <summary>
    /// Reports a failed Legion assertion.
    /// </summary>
    /// <param name="condition">The assertion result.</param>
    /// <param name="message">The failed behavior.</param>
    /// <returns>The assertion result.</returns>
    bool CheckLegion(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "Legion EC: %s\n", message);
        }

        return condition;
    }

    /// <summary>
    /// Checks firmware identity matching and request argument boundaries.
    /// </summary>
    /// <returns>Whether every identity and packet assertion passed.</returns>
    bool TestLegionIdentityAndPackets()
    {
        // Arrange
        legion_ec_packet  packet   = {};

        packet.Size    = sizeof(packet);
        packet.Version = LEGION_EC_VERSION;

        // Act and assert: Lenovo machine-type products may carry the model in the version field.
        if (!CheckLegion(LEGION_EC_VERSION == 1U, "The packet version is not one.")
         || !CheckLegion(LegionEcIsSupported("LENOVO", "82JQ", "Legion 5 Pro 16ACH6H", "GKCN60WW"),
                         "A supported GKCN system version was rejected.")
         || !CheckLegion(LegionEcIsSupported("lenovo", "Lenovo Legion 5 15ACH6H", "", "GKCN59WW"),
                         "A supported product-name field was rejected.")
         || !CheckLegion(!LegionEcIsSupported("Other", "Legion 5 Pro 16ACH6H", "", "GKCN60WW"),
                         "Another vendor was accepted.")
         || !CheckLegion(!LegionEcIsSupported("LENOVO", "Legion 5 Pro 16ACH6H", "", "J2CN60WW"),
                         "An unsupported BIOS family was accepted.")
         || !CheckLegion(!LegionEcIsSupported("LENOVO", "Unknown", "", "GKCN60WW"),
                         "An unsupported model was accepted.")
         || !CheckLegion(!LegionEcIsSupported("LENOVO", "Legion 5 Pro 16ACH6H", "", "GKCN60WW-extra"),
                         "A partial BIOS match was accepted.")
         || !CheckLegion(LegionEcValidatePacket(&packet), "A valid query was rejected."))
        {
            return false;
        }

        // Act and assert: reject zero/unsupported packet versions.
        packet.Version = 0;

        if (!CheckLegion(!LegionEcValidatePacket(&packet), "A zero packet version was accepted."))
        {
            return false;
        }

        packet.Version = 2;

        if (!CheckLegion(!LegionEcValidatePacket(&packet), "An unsupported packet version was accepted."))
        {
            return false;
        }

        packet.Version = LEGION_EC_VERSION;

        // Act and assert: reject malformed packets plus out-of-range writes.
        packet.ExpectedMaximumRaw = 1;

        if (!CheckLegion(!LegionEcValidatePacket(&packet), "A query accepted an expected maximum reserved for target writes."))
        {
            return false;
        }

        packet.Operation          = LEGION_EC_SET_TARGET;
        packet.ExpectedMaximumRaw = 40;
        packet.TargetRaw          = 256;

        if (!CheckLegion(!LegionEcValidatePacket(&packet), "A target wider than one register byte was accepted."))
        {
            return false;
        }

        packet.TargetRaw = 255;
        packet.FanIndex  = 2;

        return CheckLegion(!LegionEcValidatePacket(&packet), "A third fan was accepted.");
    }

    /// <summary>
    /// Checks passive telemetry and reversible fan targets.
    /// </summary>
    /// <returns>Whether query, target and restoration assertions passed.</returns>
    bool TestLegionTargetsAndRestore()
    {
        // Arrange
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        // Act and assert: verify that querying raw telemetry leaves write ownership inactive.
        if (!CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "A valid query failed.")
         || !CheckLegion(packet.Fan1Raw == 4000 && packet.Fan2Raw == 3000, "Raw tachometer words were read incorrectly.")
         || !CheckLegion(packet.Fan1MaximumRaw == 40 && packet.Fan2MaximumRaw == 48,
                         "The original final table bytes were not returned.")
         || !CheckLegion(packet.CpuTemperature == 51 && packet.GpuTemperature == 52 && packet.SensorTemperature == 53,
                         "Temperature bytes were decoded incorrectly.")
         || !CheckLegion(!session.Active && fixture.WriteCount == 0, "Discovery modified the EC or acquired ownership."))
        {
            return false;
        }

        // Act: submit the exact register bytes for each fan's ordinary table points.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_SUCCESS,
                         "The CPU fan target failed.")
         || !CheckLegion(fixture.Registers[0xC540] == 20 && fixture.Registers[0xC541] == 20
                            && fixture.Registers[0xC542] == 40 && fixture.Registers[0xC550] == 12,
                         "The CPU target changed the GPU fan or the final protective point.")
         || !CheckLegion(LegionEcSetTarget(&io, &session, 1, 24, 48) == LEGION_EC_SUCCESS,
                         "The GPU fan target failed.")
         || !CheckLegion(fixture.Registers[0xC550] == 24 && fixture.Registers[0xC551] == 24
                            && fixture.Registers[0xC552] == 48 && session.ModifiedMask == 3,
                         "The GPU target or independent modification mask is incorrect."))
        {
            return false;
        }

        // Assert every untouched acceleration and thermal-threshold byte.
        for (unsigned int index = 0; index < LEGION_EC_LAYOUT_BYTES; ++index)
        {
            if (!CheckLegion(fixture.Registers[0xC560 + (index / 10) * 0x10 + index % 10] == index + 1,
                             "A target write changed thermal thresholds or acceleration."))
            {
                return false;
            }
        }

        // Act and assert: restoring one fan keeps the other fan's target active.
        if (!CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_SUCCESS,
                         "The CPU fan restoration failed.")
         || !CheckLegion(fixture.Registers[0xC540] == 10 && fixture.Registers[0xC541] == 20
                            && fixture.Registers[0xC550] == 24 && session.ModifiedMask == 2,
                         "Restoring CPU also reset GPU or failed to restore the original CPU table."))
        {
            return false;
        }

        // Act and assert: release restores the remaining table plus saved update counters.
        return CheckLegion(LegionEcRelease(&io, &session) == LEGION_EC_SUCCESS,
                           "Releasing the session failed.")
            && CheckLegion(fixture.Registers[0xC550] == 12 && fixture.Registers[0xC551] == 24
                            && fixture.Registers[0xC552] == 48 && !session.Active
                            && session.ModifiedMask == 0,
                           "Release did not restore both original fan tables.")
            && CheckLegion(fixture.Registers[0xC5FE] == 60 && fixture.Registers[0xC5FF] == 2,
                           "Release did not restore the saved update counters.");
    }

    /// <summary>
    /// Checks recovery from a failed fan write, including refusal to restore a stale curve.
    /// </summary>
    /// <returns>Whether all transaction failure and stale-state assertions passed.</returns>
    bool TestLegionFailuresAndFirmwareChanges()
    {
        // Arrange: fail the second target point and the first rollback point.
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        fixture.FirstFailedWrite  = 4;
        fixture.SecondFailedWrite = 5;

        // Act and assert: a failed rollback retains restoration state for a later retry.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_IO_FAILURE,
                         "A failed target transaction reported success.")
         || !CheckLegion(session.Active && session.ModifiedMask != 0, "A failed rollback discarded the original state.")
         || !CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_IO_FAILURE,
                         "An incomplete rollback reported a confirmed target state.")
         || !CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_SUCCESS,
                         "The retained snapshot could not restore a partially rolled-back table.")
         || !CheckLegion(fixture.Registers[0xC540] == 10 && fixture.Registers[0xC541] == 20,
                         "Retry did not restore the original RPM values."))
        {
            return false;
        }

        // Act: establish a new target, then emulate a firmware change to the thermal layout.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 10, 40) == LEGION_EC_SUCCESS,
                         "The target preceding a firmware change failed."))
        {
            return false;
        }

        ++fixture.Registers[0xC580];
        const auto writesBeforeRestore = fixture.WriteCount;

        // Assert stale snapshots never overwrite a changed firmware curve.
        return CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_STATE_CHANGED,
                           "A changed thermal layout was accepted for restoration.")
            && CheckLegion(fixture.WriteCount == writesBeforeRestore, "A stale restore wrote to the EC.");
    }

    /// <summary>
    /// Verifies that an unsupported chip, oversized table, or incomplete snapshot prevents a fan write.
    /// </summary>
    /// <returns>Whether every rejected operation left the EC unchanged.</returns>
    bool TestLegionRejectedSnapshots()
    {
        // Arrange
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};

        // Act and assert: unsupported EC identities cannot write.
        fixture.Registers[0x2001] = 0;

        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_UNSUPPORTED,
                         "An unsupported EC identity accepted a target.") || fixture.WriteCount != 0)
        {
            return false;
        }

        // Act and assert: firmware point counts above the ten-entry snapshot capacity are rejected.
        fixture.Registers[0x2001] = 0x27;
        fixture.Registers[0xC535] = 11;

        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_UNSUPPORTED,
                         "An oversized table accepted a target.") || fixture.WriteCount != 0)
        {
            return false;
        }

        // Act and assert: a missing threshold byte prevents the first mutation.
        fixture.Registers[0xC535] = 3;
        fixture.FailedReadAddress  = 0xC580;

        return CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_IO_FAILURE,
                           "An incomplete snapshot accepted a target.")
            && CheckLegion(!session.Active && fixture.WriteCount == 0, "Snapshot failure modified the EC.");
    }

    /// <summary>
    /// Checks volatile counters and rejection of a changed firmware mode.
    /// </summary>
    /// <returns>Whether firmware counter updates and mode-change protection passed.</returns>
    bool TestLegionMutableFirmwareState()
    {
        // Arrange: firmware can advance its update counter immediately after a write.
        LegionEcFixture   fixture;

        fixture.AdvanceUpdateCounter = true;

        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};

        // Act and assert: mutable counters do not require exact readback like static RPM points.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_SUCCESS,
                         "A firmware-updated counter incorrectly rejected a verified RPM table."))
        {
            return false;
        }

        ++fixture.Registers[0xC420];
        const auto writesBeforeRestore = fixture.WriteCount;

        // Assert: a changed performance mode prevents stale curve restoration.
        return CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_STATE_CHANGED,
                           "A changed firmware performance mode accepted a stale restore.")
            && CheckLegion(fixture.WriteCount == writesBeforeRestore, "Mode-change rejection wrote to the EC.");
    }

    /// <summary>
    /// Checks that an original table restored by firmware clears the owned target state.
    /// </summary>
    /// <returns>True if firmware restoration clears the snapshot and leaves the write count unchanged.</returns>
    bool TestLegionFirmwareRestoresOriginal()
    {
        // Arrange
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        // Act: replace a manual target with the exact original table through the emulated firmware.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_SUCCESS,
                         "The target preceding firmware restoration failed."))
        {
            return false;
        }

        fixture.Registers[0xC540] = 10;
        fixture.Registers[0xC541] = 20;

        ++fixture.Registers[0xC420];
        ++fixture.Registers[0xC580];

        const auto writesBeforeQuery = fixture.WriteCount;

        // Assert
        return CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                           "An exact firmware-side original restoration was rejected.")
            && CheckLegion(!session.Active && packet.ManualMask == 0 && packet.Fan1TargetRaw == 0,
                           "Firmware restoration left a stale manual target active.")
            && CheckLegion(fixture.WriteCount == writesBeforeQuery, "Passive recovery wrote to the EC.");
    }

    /// <summary>
    /// Verifies that Legion EC access preserves raw sensor values and enforces the saved maximum on target writes.
    /// </summary>
    /// <returns>Whether raw reads, literal target writes and the final-point maximum checks passed.</returns>
    bool TestLegionRawRegisterContract()
    {
        // Arrange: use register contents outside the sensor values accepted by the hardware assembly.
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        fixture.Registers[0xC5E0] = 0xFE;
        fixture.Registers[0xC5E1] = 0xFF;
        fixture.Registers[0xC5E6] = 254;

        // Act and assert: return raw register words/bytes unchanged.
        if (!CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "Raw register contents were rejected as interpreted sensor values.")
         || !CheckLegion(packet.Fan1Raw == 0xFFFE && packet.CpuTemperature == 254,
                         "The driver transformed raw sensor registers.")
         || !CheckLegion(LegionEcSetTarget(&io, &session, 0, 41, 40) == LEGION_EC_INVALID,
                         "A target above the saved final point was accepted.")
         || !CheckLegion(fixture.WriteCount == 0, "An out-of-bounds target wrote to the EC."))
        {
            return false;
        }

        // Act: submit an exact table byte and query the original maximum retained by the session.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 17, 40) == LEGION_EC_SUCCESS,
                         "A bounded raw target byte was rejected.")
         || !CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "The raw target state could not be queried."))
        {
            return false;
        }

        // Assert: no percentage scaling occurs in native code and the final original point stays unchanged.
        return CheckLegion(fixture.Registers[0xC540] == 17 && fixture.Registers[0xC541] == 17,
                           "The driver scaled an already-calculated target byte.")
            && CheckLegion(fixture.Registers[0xC542] == 40 && packet.Fan1MaximumRaw == 40
                        && packet.Fan1TargetRaw == 17 && packet.ManualMask == 1,
                           "The raw target state or retained original maximum is incorrect.");
    }

    /// <summary>
    /// Checks that raw table maxima remain readable when target writes are not allowed.
    /// </summary>
    /// <returns>Whether zero and large final-point bytes passed through unchanged.</returns>
    bool TestLegionRawTableMaxima()
    {
        // Arrange
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        fixture.Registers[0xC542] = 201;

        // Act and assert: a final point is a raw register byte, not a driver-interpreted RPM limit.
        if (!CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "The driver rejected a readable raw table maximum.")
         || !CheckLegion(packet.Fan1MaximumRaw == 201, "The driver converted the raw table maximum."))
        {
            return false;
        }

        fixture.Registers[0xC542] = 0;

        // Assert: a zero final point may be read, but cannot become a writable protection baseline.
        return CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS
                        && packet.Fan1MaximumRaw == 0,
                           "A zero raw final point was hidden from the caller.")
            && CheckLegion(LegionEcSetTarget(&io, &session, 0, 0, 40) == LEGION_EC_UNSUPPORTED,
                           "A zero protective baseline accepted a target write.")
            && CheckLegion(fixture.WriteCount == 0 && !session.Active,
                           "Rejected target capture wrote to the EC or retained ownership.");
    }

    /// <summary>
    /// Checks the indexed-port write sequence, including termination on a failed port write.
    /// </summary>
    /// <returns>Whether every selector byte and the interrupted transaction matched expectations.</returns>
    bool TestLegionIndexedAddressSelection()
    {
        // Arrange
        LegionEcFixture   fixture;

        constexpr unsigned short ExpectedPorts[] =
        {
            0x4E, 0x4F, 0x4E, 0x4F, 0x4E, 0x4F, 0x4E, 0x4F, 0x4E, 0x4F, 0x4E,
        };

        constexpr unsigned char ExpectedValues[] =
        {
            0x2E, 0x11, 0x2F, 0xC5, 0x2E, 0x10, 0x2F, 0x40, 0x2E, 0x12, 0x2F,
        };

        // Act
        const auto succeeded = LegionEcSelectAddress(&fixture, LegionEcFixture::WritePort, 0xC540);

        // Assert
        if (!CheckLegion(succeeded && fixture.PortWriteCount == 11, "The complete address selector sequence failed."))
        {
            return false;
        }

        // Verify each addressed port and its selector byte in transaction order.
        for (unsigned int index = 0; index < 11; ++index)
        {
            if (!CheckLegion(fixture.WrittenPorts[index] == ExpectedPorts[index]
                         && fixture.WrittenPortValues[index] == ExpectedValues[index],
                             "The shared address selector changed a port or protocol byte."))
            {
                return false;
            }
        }

        // Act: interrupt a second selector sequence at its fifth port write.
        fixture.PortWriteCount  = 0;
        fixture.FailedPortWrite = 5;

        const auto interrupted = LegionEcSelectAddress(&fixture, LegionEcFixture::WritePort, 0xC540);

        // Assert
        return CheckLegion(!interrupted && fixture.PortWriteCount == 5,
                           "A failed selector write did not stop the remaining port operations.");
    }

    /// <summary>
    /// Verifies that a successful rollback preserves ownership only for a fan table that remains modified.
    /// </summary>
    /// <returns>Whether successful rollback retained only the required session state.</returns>
    bool TestLegionSuccessfulRollbackOwnership()
    {
        // Arrange: interrupt the first ordinary table byte after the two counter writes.
        LegionEcFixture   fixture;
        const auto        io       = fixture.CreateIo();
        legion_ec_session session  = {};
        legion_ec_packet  packet   = {};

        fixture.FirstFailedWrite = 3;

        // Act and assert: a fully rolled-back initial transaction releases its empty snapshot.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_IO_FAILURE,
                         "A failed first transaction reported success.")
         || !CheckLegion(!session.Active && session.ModifiedMask == 0 && !(session.RecoveryMask != 0),
                         "A fully rolled-back first write retained native ownership.")
         || !CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS
                     && packet.ManualMask == 0,
                         "A rolled-back initial transaction left a manual state active."))
        {
            return false;
        }

        // Act: apply one target, then interrupt and roll back a write to the other fan.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_SUCCESS,
                         "The target preceding the second failed transaction was rejected."))
        {
            return false;
        }

        fixture.FirstFailedWrite = fixture.WriteCount + 3;

        // Assert: an already modified table still owns its snapshot after the other transaction rolls back.
        return CheckLegion(LegionEcSetTarget(&io, &session, 1, 24, 48) == LEGION_EC_IO_FAILURE,
                           "The interrupted second-fan transaction reported success.")
            && CheckLegion(session.Active && session.ModifiedMask == 1 && !(session.RecoveryMask != 0),
                           "A rolled-back second-fan transaction discarded the existing owner's snapshot.")
            && CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS
                       && packet.Fan1TargetRaw == 20 && packet.ManualMask == 1,
                           "The confirmed first-fan target was lost after the other fan rolled back.");
    }

    /// <summary>
    /// Checks that a stale maximum cannot start a session or replace an existing target.
    /// </summary>
    /// <returns>Whether every mismatched maximum was rejected before writes.</returns>
    bool TestLegionExpectedMaximum()
    {
        // Arrange: retain the maximum observed before firmware replaces its final table point.
        LegionEcFixture   fixture;
        const auto        io      = fixture.CreateIo();
        legion_ec_session session = {};
        legion_ec_packet  packet  = {};

        if (!CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "The initial maximum could not be queried."))
        {
            return false;
        }

        fixture.Registers[0xC542] = 44;

        // Act and assert: a raw target calculated from the previous maximum cannot start a session.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 17, packet.Fan1MaximumRaw) == LEGION_EC_STATE_CHANGED,
                         "A stale caller maximum accepted a raw target.")
         || !CheckLegion(!session.Active && session.ModifiedMask == 0 && fixture.WriteCount == 0,
                         "A rejected maximum retained ownership or modified the EC.")
         || !CheckLegion(LegionEcSetTarget(&io, &session, 0, 17, 44) == LEGION_EC_SUCCESS,
                         "The current protection maximum was rejected."))
        {
            return false;
        }

        const auto writesBeforeMismatch = fixture.WriteCount;

        // Assert: a mismatch on an existing session retains its previously confirmed target.
        return CheckLegion(LegionEcSetTarget(&io, &session, 0, 18, 43) == LEGION_EC_STATE_CHANGED,
                           "An existing session accepted a different caller maximum.")
            && CheckLegion(session.Active && session.ModifiedMask == 1
                        && fixture.WriteCount == writesBeforeMismatch,
                           "A rejected existing-session maximum changed ownership or registers.")
            && CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS
                        && packet.Fan1TargetRaw == 17 && packet.Fan1MaximumRaw == 44,
                           "Rejecting a stale maximum lost the previously confirmed target.");
    }

    /// <summary>
    /// Verifies that either a change during capture or a change in the final state check aborts the target write.
    /// </summary>
    /// <returns>Whether both changing configurations were rejected before writes.</returns>
    bool TestLegionChangingCaptureAndPrewriteState()
    {
        // Arrange: trigger a firmware change when the fixture first reads register 0xC5FE.
        LegionEcFixture captureFixture;

        captureFixture.ChangeReadAddress = 0xC5FE;

        const auto        captureIo      = captureFixture.CreateIo();
        legion_ec_session captureSession = {};

        // Act and assert: the second fingerprint rejects the inconsistent capture.
        if (!CheckLegion(LegionEcSetTarget(&captureIo, &captureSession, 0, 20, 40) == LEGION_EC_STATE_CHANGED,
                         "A changing firmware fingerprint was captured as stable.")
         || !CheckLegion(captureFixture.FirmwareChanged && captureFixture.WriteCount == 0 && !captureSession.Active,
                         "A rejected changing capture modified registers or retained ownership."))
        {
            return false;
        }

        // Arrange: the second running-state read occurs after capture and immediately before mutation.
        LegionEcFixture prewriteFixture;

        prewriteFixture.ChangeReadAddress = 0xC5FF;
        prewriteFixture.ChangeReadMatch   = 2;

        const auto        prewriteIo      = prewriteFixture.CreateIo();
        legion_ec_session prewriteSession = {};

        // Act and assert: the fresh write-baseline check rejects the new firmware mode.
        return CheckLegion(LegionEcSetTarget(&prewriteIo, &prewriteSession, 0, 20, 40) == LEGION_EC_STATE_CHANGED,
                           "A firmware change after capture reached the write transaction.")
            && CheckLegion(prewriteFixture.FirmwareChanged && prewriteFixture.WriteCount == 0 && !prewriteSession.Active,
                           "The final pre-write rejection modified registers or retained ownership.");
    }

    /// <summary>
    /// Checks that an unchanged flat target table retains ownership of the modified running state.
    /// </summary>
    /// <returns>Whether query retained the session and restoration returned all captured control bytes.</returns>
    bool TestLegionFlatOriginalRetainsRunningState()
    {
        // Arrange: all ordinary points already equal the table's final protective point.
        LegionEcFixture   fixture;
        const auto        io      = fixture.CreateIo();
        legion_ec_session session = {};
        legion_ec_packet  packet  = {};

        fixture.Registers[0xC540] = 47;
        fixture.Registers[0xC541] = 47;
        fixture.Registers[0xC542] = 47;

        // Act: applying the same raw target still resets the controller's running indices and counters.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 47, 47) == LEGION_EC_SUCCESS,
                         "An unchanged flat target table rejected its valid raw target.")
         || !CheckLegion(fixture.Registers[0xC534] == 0 && fixture.Registers[0xC5FE] == 100,
                         "The flat-table transaction did not exercise running-state writes."))
        {
            return false;
        }

        // Assert: identical expected and original target bytes do not prove firmware took ownership back.
        if (!CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                         "The unchanged flat target state could not be queried.")
         || !CheckLegion(session.Active && session.ModifiedMask == 1
                      && packet.ManualMask == 1 && packet.Fan1TargetRaw == 47,
                         "Query discarded the flat-table snapshot while running state remained modified."))
        {
            return false;
        }

        // Act and assert: restore must return all six captured running-state bytes despite unchanged targets.
        return CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_SUCCESS,
                           "The retained flat-table snapshot could not be restored.")
            && CheckLegion(!session.Active && session.ModifiedMask == 0
                        && fixture.Registers[0xC534] == 2 && fixture.Registers[0xC634] == 1
                        && fixture.Registers[0xC635] == 2 && fixture.Registers[0xC636] == 1
                        && fixture.Registers[0xC5FE] == 60 && fixture.Registers[0xC5FF] == 2,
                           "The flat-table restoration lost captured running indices or update counters.");
    }

    /// <summary>
    /// Checks that a firmware mode change suppresses stale rollback writes.
    /// Firmware can then reclaim control by restoring the original tables.
    /// </summary>
    /// <returns>Whether stale writes stopped and the restored firmware state became readable.</returns>
    bool TestLegionFirmwareTakesOverInterruptedWrite()
    {
        // Arrange: firmware changes its mode when the first ordinary target byte is written.
        LegionEcFixture   fixture;
        const auto        io      = fixture.CreateIo();
        legion_ec_session session = {};
        legion_ec_packet  packet  = {};

        fixture.ChangeWriteNumber = 3;

        // Act and assert: verify that a new firmware mode leaves recovery pending but prevents rollback writes.
        if (!CheckLegion(LegionEcSetTarget(&io, &session, 0, 20, 40) == LEGION_EC_STATE_CHANGED,
                         "A firmware mode change during a write was reported as a confirmed target.")
         || !CheckLegion(fixture.FirmwareChanged && fixture.WriteCount == 11
                      && session.Active && session.RecoveryMask != 0,
                         "A different firmware mode received stale rollback writes or lost recovery state."))
        {
            return false;
        }

        const auto writesBeforeRestore = fixture.WriteCount;

        if (!CheckLegion(LegionEcRestore(&io, &session, 0) == LEGION_EC_STATE_CHANGED
                     && fixture.WriteCount == writesBeforeRestore,
                         "An unresolved changed firmware mode accepted stale restoration."))
        {
            return false;
        }

        // Act: the emulated firmware restores its original target table in the new mode.
        fixture.Registers[0xC540] = 10;
        fixture.Registers[0xC541] = 20;

        // Assert: querying restored telemetry releases the session with no further EC writes.
        return CheckLegion(LegionEcQuery(&io, &session, &packet) == LEGION_EC_SUCCESS,
                           "Firmware restoration in the new mode left a permanently stale snapshot.")
            && CheckLegion(!session.Active && session.RecoveryMask == 0 && packet.ManualMask == 0
                        && fixture.WriteCount == writesBeforeRestore,
                           "Accepting the firmware takeover wrote stale state or retained native ownership.");
    }
}

/// <summary>
/// Runs the Legion embedded-controller regressions.
/// </summary>
/// <returns>Whether all Legion assertions passed.</returns>
bool TestLenovoLegionEc()
{
    return TestLegionIdentityAndPackets()
        && TestLegionTargetsAndRestore()
        && TestLegionFailuresAndFirmwareChanges()
        && TestLegionRejectedSnapshots()
        && TestLegionMutableFirmwareState()
        && TestLegionFirmwareRestoresOriginal()
        && TestLegionRawRegisterContract()
        && TestLegionRawTableMaxima()
        && TestLegionIndexedAddressSelection()
        && TestLegionSuccessfulRollbackOwnership()
        && TestLegionExpectedMaximum()
        && TestLegionChangingCaptureAndPrewriteState()
        && TestLegionFlatOriginalRetainsRunningState()
        && TestLegionFirmwareTakesOverInterruptedWrite();
}
