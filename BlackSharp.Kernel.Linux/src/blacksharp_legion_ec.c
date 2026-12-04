// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#include <linux/dmi.h>
#include <linux/errno.h>
#include <linux/io.h>
#include <linux/ioport.h>
#include <linux/irqflags.h>
#include <linux/kernel.h>
#include <linux/mutex.h>

#include "blacksharp_legion_control.h"
#include "blacksharp_superio.h"
#include "lenovo_legion_ec_impl.h"

/**
 * Serializes ownership changes and complete Legion table transactions.
 */
static DEFINE_MUTEX(s_legionMutex);

/**
 * Stores the original and last-verified firmware tables of the active session.
 */
static struct legion_ec_session s_legionSession;

/**
 * Identifies the file allowed to change the captured tables, or null for pending recovery.
 */
static struct file* s_legionOwner;

/**
 * WriteLegionPort - Writes one byte to the reserved Legion EC I/O window.
 * @context: Unused platform transport context.
 * @port: Reserved index or data port.
 * @value: Byte to write to the port.
 *
 * Return: True after issuing the port write.
 */
static bool WriteLegionPort(void* context, unsigned short port, unsigned char value)
{
    (void)context;
    outb(value, port);

    return true;
}

/**
 * ReadLegionByte - Reads a 16-bit ITE EC RAM address through the index/data window.
 * @context: Platform context passed to the port-write callback.
 * @address: EC RAM byte address.
 * @value: Receives the byte read from the controller.
 *
 * Return: Whether the complete selector and data transaction succeeded.
 */
static bool ReadLegionByte(void* context, unsigned short address, unsigned char* value)
{
    unsigned long flags;
    bool          succeeded;

    local_irq_save(flags);
    succeeded = LegionEcSelectAddress(context, WriteLegionPort, address);

    if (succeeded)
    {
        *value = inb(LEGION_EC_DATA_PORT);
    }

    local_irq_restore(flags);

    return succeeded;
}

/**
 * WriteLegionByte - Writes a 16-bit ITE EC RAM address through the index/data window.
 * @context: Platform context passed to the port-write callback.
 * @address: EC RAM byte address.
 * @value: Byte to write to the controller.
 *
 * Return: Whether the complete selector and data transaction succeeded.
 */
static bool WriteLegionByte(void* context, unsigned short address, unsigned char value)
{
    unsigned long flags;
    bool          succeeded;

    local_irq_save(flags);
    succeeded = LegionEcSelectAddress(context, WriteLegionPort, address);

    if (succeeded)
    {
        succeeded = WriteLegionPort(context, LEGION_EC_DATA_PORT, value);
    }

    local_irq_restore(flags);

    return succeeded;
}

/**
 * Binds the portable Legion transaction logic to the reserved I/O window.
 */
static const struct legion_ec_register_access s_legionIo =
{
    .Context = NULL,
    .Read = ReadLegionByte,
    .Write = WriteLegionByte,
};

/**
 * LegionResultToError - Converts a portable controller result to a Linux error.
 * @result: A legion_ec_result value.
 *
 * Return: Zero on success or a negative errno value.
 */
static int LegionResultToError(enum legion_ec_result result)
{
    switch (result)
    {
        case LEGION_EC_SUCCESS:
        {
            return 0;
        }
        case LEGION_EC_UNSUPPORTED:
        {
            return -EOPNOTSUPP;
        }
        case LEGION_EC_INVALID:
        {
            return -EINVAL;
        }
        case LEGION_EC_STATE_CHANGED:
        {
            return -ESTALE;
        }
        default:
        {
            return -EIO;
        }
    }
}

/**
 * ControlLegionEc - Dispatches one model-gated Legion request through the shared controller logic.
 * @file: The kernel file that owns a write session.
 * @packet: The fixed request and response packet.
 *
 * Return: Zero on success or a negative errno value.
 */
int ControlLegionEc(struct file* file, struct legion_ec_packet* packet)
{
    enum legion_ec_result operationResult;
    int                   result;

    if (!LegionEcValidatePacket(packet))
    {
        return -EINVAL;
    }

    if (!LegionEcIsSupported(
        dmi_get_system_info(DMI_SYS_VENDOR),
        dmi_get_system_info(DMI_PRODUCT_NAME),
        dmi_get_system_info(DMI_PRODUCT_VERSION),
        dmi_get_system_info(DMI_BIOS_VERSION)))
    {
        return -EOPNOTSUPP;
    }

    if (packet->Operation != LEGION_EC_QUERY && (file->f_mode & FMODE_WRITE) == 0)
    {
        return -EACCES;
    }

    if (packet->Operation == LEGION_EC_SET_TARGET && !AreHardwareWritesAllowed())
    {
        return -EACCES;
    }

    mutex_lock(&s_legionMutex);

    if (request_region(LEGION_EC_INDEX_PORT, 2, "blacksharp-legion-ec") == NULL)
    {
        result = -EBUSY;
        goto unlock;
    }

    // Recover a closing owner's pending snapshot only for operations that permit restoration writes.
    if (packet->Operation != LEGION_EC_QUERY && s_legionSession.Active && s_legionOwner == NULL)
    {
        result = LegionResultToError(LegionEcRelease(&s_legionIo, &s_legionSession));

        if (result != 0)
        {
            goto release;
        }
    }

    if (packet->Operation != LEGION_EC_QUERY && s_legionSession.Active && s_legionOwner != file)
    {
        result = -EBUSY;
        goto release;
    }

    switch (packet->Operation)
    {
        case LEGION_EC_QUERY:
        {
            operationResult = LegionEcQuery(&s_legionIo, &s_legionSession, packet);
        } break;
        case LEGION_EC_SET_TARGET:
        {
            operationResult = LegionEcSetTarget(
                &s_legionIo,
                &s_legionSession,
                (u8)packet->FanIndex,
                (u8)packet->TargetRaw,
                packet->ExpectedMaximumRaw);

            // A failed write may still retain a snapshot for a later verified rollback.
            if (s_legionSession.Active)
            {
                s_legionOwner = file;
            }
        } break;
        case LEGION_EC_RESTORE:
        {
            operationResult = LegionEcRestore(&s_legionIo, &s_legionSession, (u8)packet->FanIndex);
        } break;
        default:
        {
            operationResult = LegionEcRelease(&s_legionIo, &s_legionSession);
        } break;
    }

    if (operationResult == LEGION_EC_SUCCESS && packet->Operation != LEGION_EC_QUERY)
    {
        operationResult = LegionEcQuery(&s_legionIo, &s_legionSession, packet);
    }

    if (!s_legionSession.Active)
    {
        s_legionOwner = NULL;
    }

    result = LegionResultToError(operationResult);

release:
    release_region(LEGION_EC_INDEX_PORT, 2);
unlock:
    mutex_unlock(&s_legionMutex);

    return result;
}

/**
 * ReleaseLegionEcFile - Restores the tables of a closing owner or retains them for recovery.
 * @file: The kernel file being closed.
 */
void ReleaseLegionEcFile(struct file* file)
{
    int result = -EBUSY;

    mutex_lock(&s_legionMutex);

    if (s_legionOwner != file)
    {
        goto unlock;
    }

    if (request_region(LEGION_EC_INDEX_PORT, 2, "blacksharp-legion-ec") != NULL)
    {
        result = LegionResultToError(LegionEcRelease(&s_legionIo, &s_legionSession));
        release_region(LEGION_EC_INDEX_PORT, 2);
    }

    // File storage is being freed; an active snapshot remains ownerless until recovery succeeds.
    s_legionOwner = NULL;

    if (result != 0)
    {
        pr_warn("blacksharp_hw: Legion EC restoration failed on file close (%d)\n", result);
    }

unlock:
    mutex_unlock(&s_legionMutex);
}

/**
 * ShutdownLegionEc - Attempts a final restoration of a retained Legion snapshot.
 */
void ShutdownLegionEc(void)
{
    int result = 0;

    mutex_lock(&s_legionMutex);

    if (s_legionSession.Active)
    {
        result = -EBUSY;

        if (request_region(LEGION_EC_INDEX_PORT, 2, "blacksharp-legion-ec") != NULL)
        {
            result = LegionResultToError(LegionEcRelease(&s_legionIo, &s_legionSession));
            release_region(LEGION_EC_INDEX_PORT, 2);
        }

        if (result != 0)
        {
            pr_err("blacksharp_hw: Legion EC restoration failed during module teardown (%d)\n", result);
        }
    }

    s_legionOwner = NULL;
    mutex_unlock(&s_legionMutex);
}
