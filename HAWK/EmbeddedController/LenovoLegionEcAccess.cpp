// SPDX-License-Identifier: MPL-2.0

#include <EmbeddedController/LenovoLegionEcAccess.h>

#include <Core/Core.h>
#include <Core/SmbiosTable.h>
#include <Device.h>
#include <Driver/HardwareAccessSynchronization.h>
#include <include/lenovo_legion_ec_impl.h>
#include <Firmware/LenovoLegionFirmware.h>

#include <cstddef>

static_assert(sizeof(legion_ec_packet) == 40, "Unexpected Legion EC packet size.");
static_assert(offsetof(legion_ec_packet, ExpectedMaximumRaw) == 39, "Unexpected Legion EC expected-maximum offset.");

namespace
{
    /// <summary>
    /// Stores the file object that owns the current controller snapshot.
    /// </summary>
    PFILE_OBJECT g_Owner             = nullptr;

    /// <summary>
    /// Records whether a complete firmware identity query has been evaluated.
    /// </summary>
    bool         g_FirmwareChecked   = false;

    /// <summary>
    /// Stores the supported-model result of the last complete firmware identity query.
    /// </summary>
    bool         g_FirmwareSupported = false;

    /// <summary>
    /// Writes one byte through the existing checked port helper.
    /// </summary>
    /// <param name="context">Unused port transport context.</param>
    /// <param name="port">The fixed EC port.</param>
    /// <param name="value">The byte to write.</param>
    /// <returns>Whether the port write succeeded.</returns>
    bool WritePort(void* context, unsigned short port, unsigned char value)
    {
        UNREFERENCED_PARAMETER(context);

        return NT_SUCCESS(Device::WriteIoPortUInt8(port, value));
    }

    /// <summary>
    /// Reads a byte from the selected EC RAM address.
    /// </summary>
    /// <param name="context">The context forwarded to selector writes.</param>
    /// <param name="address">The EC RAM address.</param>
    /// <param name="value">Receives the byte.</param>
    /// <returns>Whether address selection and the read succeeded.</returns>
    bool ReadRegister(void* context, unsigned short address, unsigned char* value)
    {
        return LegionEcSelectAddress(context, WritePort, address)
            && NT_SUCCESS(Device::ReadIoPortUInt8(LEGION_EC_DATA_PORT, *value));
    }

    /// <summary>
    /// Writes a byte to the selected EC RAM address.
    /// </summary>
    /// <param name="context">The context forwarded to port writes.</param>
    /// <param name="address">The EC RAM address.</param>
    /// <param name="value">The byte to write.</param>
    /// <returns>Whether address selection and the write succeeded.</returns>
    bool WriteRegister(void* context, unsigned short address, unsigned char value)
    {
        return LegionEcSelectAddress(context, WritePort, address)
            && WritePort(context, LEGION_EC_DATA_PORT, value);
    }

    /// <summary>
    /// Provides fixed-port register operations to the shared Legion policy.
    /// </summary>
    constexpr legion_ec_register_access Registers = { nullptr, ReadRegister, WriteRegister };

    /// <summary>
    /// Owns captured raw tables, expected writes and pending restoration state.
    /// </summary>
    legion_ec_session g_Session = {};

    /// <summary>
    /// Reads the firmware identity before permitting indexed EC transactions.
    /// </summary>
    /// <returns>Whether SMBIOS matches an allowlisted Legion model and BIOS.</returns>
    bool IsSupportedFirmware()
    {
        if (g_FirmwareChecked)
        {
            return g_FirmwareSupported;
        }

        SmbiosTable table;

        if (table.Data() == nullptr)
        {
            return false;
        }

        g_FirmwareSupported = LenovoLegionFirmware::IsSupported(table.Data(), table.Length());
        g_FirmwareChecked   = true;

        return g_FirmwareSupported;
    }

    /// <summary>
    /// Converts the shared controller result into a Windows request status.
    /// </summary>
    /// <param name="result">The shared operation outcome.</param>
    /// <returns>The corresponding NTSTATUS.</returns>
    NTSTATUS ToStatus(legion_ec_result result)
    {
        switch (result)
        {
            case LEGION_EC_SUCCESS:
            {
                return STATUS_SUCCESS;
            }
            case LEGION_EC_UNSUPPORTED:
            {
                return STATUS_NOT_SUPPORTED;
            }
            case LEGION_EC_INVALID:
            {
                return STATUS_INVALID_PARAMETER;
            }
            case LEGION_EC_STATE_CHANGED:
            {
                return STATUS_REVISION_MISMATCH;
            }
            default:
            {
                return STATUS_IO_DEVICE_ERROR;
            }
        }
    }
}

namespace LenovoLegionEcAccess
{
    /// <inheritdoc/>
    NTSTATUS HandleControl(
        PFILE_OBJECT fileObject,
        void* buffer,
        uint32 inputLength,
        uint32 outputLength,
        uint64& information)
    {
        information = 0;

        if (KeGetCurrentIrql() != PASSIVE_LEVEL || fileObject == nullptr)
        {
            return STATUS_INVALID_DEVICE_STATE;
        }

        // The request and response share the same packet buffer.
        if (buffer == nullptr
         || inputLength < sizeof(legion_ec_packet)
         || outputLength < sizeof(legion_ec_packet))
        {
            return STATUS_BUFFER_TOO_SMALL;
        }

        auto* packet = static_cast<legion_ec_packet*>(buffer);

        if (!LegionEcValidatePacket(packet))
        {
            return STATUS_INVALID_PARAMETER;
        }

        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return superIoGuard.Status();
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return embeddedControllerGuard.Status();
        }

        if (!IsSupportedFirmware())
        {
            return STATUS_NOT_SUPPORTED;
        }

        const auto operation = static_cast<legion_ec_operation>(packet->Operation);
        const auto modifying = operation != LEGION_EC_QUERY;

        // Reject modifications from other file objects when the session has an owner.
        if (modifying && g_Owner != nullptr && g_Owner != fileObject)
        {
            return STATUS_DEVICE_BUSY;
        }

        // Retry restoration when a modifying request finds an active snapshot with no owner.
        if (modifying && g_Owner == nullptr && g_Session.Active)
        {
            const auto recovery = LegionEcRelease(&Registers, &g_Session);

            if (recovery != LEGION_EC_SUCCESS)
            {
                return ToStatus(recovery);
            }
        }

        auto result = LEGION_EC_SUCCESS;

        switch (operation)
        {
            case LEGION_EC_QUERY:
            {
                result = LegionEcQuery(&Registers, &g_Session, packet);
            } break;
            case LEGION_EC_SET_TARGET:
            {
                result = LegionEcSetTarget(
                    &Registers,
                    &g_Session,
                    static_cast<unsigned char>(packet->FanIndex),
                    static_cast<unsigned char>(packet->TargetRaw),
                    packet->ExpectedMaximumRaw);
            } break;
            case LEGION_EC_RESTORE:
            {
                result = LegionEcRestore(&Registers, &g_Session, static_cast<unsigned char>(packet->FanIndex));
            } break;
            case LEGION_EC_RELEASE:
            {
                result = LegionEcRelease(&Registers, &g_Session);
            } break;
            default:
            {
                return STATUS_INVALID_PARAMETER;
            }
        }

        if (modifying)
        {
            // Associate the caller with any snapshot that remains active.
            g_Owner = g_Session.Active ? fileObject : nullptr;

            // Return the current controller state in the response to a successful modification.
            if (result == LEGION_EC_SUCCESS)
            {
                result = LegionEcQuery(&Registers, &g_Session, packet);
            }
        }

        if (!g_Session.Active)
        {
            g_Owner = nullptr;
        }

        if (result == LEGION_EC_SUCCESS)
        {
            information = sizeof(*packet);
        }

        return ToStatus(result);
    }

    /// <inheritdoc/>
    void CleanupSession(PFILE_OBJECT fileObject)
    {
        if (KeGetCurrentIrql() != PASSIVE_LEVEL || fileObject == nullptr)
        {
            return;
        }

        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return;
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return;
        }

        if (g_Owner == fileObject)
        {
            const auto result = LegionEcRelease(&Registers, &g_Session);

            if (result != LEGION_EC_SUCCESS)
            {
                DRIVER_LOG_ERROR("Could not restore the Legion fan session while closing its owner: %d.\n", static_cast<int>(result));
            }

            // Keep a failed restoration snapshot for recovery by a later authorized controller request.
            g_Owner = nullptr;
        }
    }

    /// <inheritdoc/>
    void Cleanup()
    {
        if (KeGetCurrentIrql() != PASSIVE_LEVEL)
        {
            return;
        }

        HardwareAccessSynchronization::Guard superIoGuard(HardwareAccessSynchronization::Resource::SuperIo);

        if (!superIoGuard.IsAcquired())
        {
            return;
        }

        HardwareAccessSynchronization::Guard embeddedControllerGuard(HardwareAccessSynchronization::Resource::EmbeddedController);

        if (!embeddedControllerGuard.IsAcquired())
        {
            return;
        }

        const auto result = LegionEcRelease(&Registers, &g_Session);

        if (result != LEGION_EC_SUCCESS)
        {
            DRIVER_LOG_ERROR("Could not restore the Legion fan session during driver cleanup: %d.\n", static_cast<int>(result));
        }

        g_Owner = nullptr;
    }
}
