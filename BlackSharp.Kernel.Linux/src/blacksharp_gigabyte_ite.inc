// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

/** Exclusive GIGABYTE ITE snapshot protected by s_superIoMutex. */
static struct
{
    /** Holds the owning file or NULL for a snapshot awaiting recovery after close. */
    struct file* owner;

    /** Holds the physical base validated when the snapshot was acquired. */
    u64 base;

    /** Holds the live chip identifier observed during acquisition. */
    u16 chipID;

    /** Holds the full pre-acquire register byte. */
    u8 originalValue;

    /** Holds the most recent confirmed register byte. */
    u8 currentValue;

    /** Indicates that a write may have changed the register. */
    bool restorePending;
} s_gigabyteIteSession;

/**
 * RestoreGigabyteIteSession - Restores the snapshot under the Super I/O lock.
 *
 * Return: Zero after clearing the snapshot or a negative errno if recovery is still pending.
 */
static int RestoreGigabyteIteSession(void)
{
    if (s_gigabyteIteSession.restorePending)
    {
        u8 value = s_gigabyteIteSession.originalValue;

        int result = AccessGigabyteIteControllerByte(
            &s_gigabyteIteSession.base, &s_gigabyteIteSession.chipID, &value, true);

        if (result)
        {
            return result;
        }
    }

    memset(&s_gigabyteIteSession, 0, sizeof(s_gigabyteIteSession));

    return 0;
}

/**
 * ControlGigabyteIte - Applies a command to the dedicated controller session.
 * @file: File associated with the request.
 * @packet: Validated in-place request and response buffer.
 *
 * Return: Zero on success or a negative errno for validation, policy, ownership or I/O failure.
 */
int ControlGigabyteIte(struct file* file, struct blacksharp_gigabyte_ite_packet* packet)
{
    int result = 0;
    u8 releasedValue = 0;

    if (packet->size != sizeof(*packet) || packet->version != BLACKSHARP_HW_ABI_VERSION || packet->reserved
     || packet->operation > BLACKSHARP_GIGABYTE_ITE_RELEASE
     || (packet->operation == BLACKSHARP_GIGABYTE_ITE_SET_ENABLED && packet->enabled > 1))
    {
        return -EINVAL;
    }

    if (!(file->f_mode & FMODE_WRITE)
     || (packet->operation != BLACKSHARP_GIGABYTE_ITE_RELEASE && !AreHardwareWritesAllowed()))
    {
        return -EACCES;
    }

    mutex_lock(&s_superIoMutex);

    if (s_gigabyteIteSession.owner && s_gigabyteIteSession.owner != file)
    {
        result = -EBUSY;
        goto unlock;
    }

    switch (packet->operation)
    {
        case BLACKSHARP_GIGABYTE_ITE_ACQUIRE:
        {
            if (s_gigabyteIteSession.owner == file)
            {
                break;
            }

            // Recover a closing owner's snapshot before reading a new baseline.
            result = RestoreGigabyteIteSession();

            if (!result)
            {
                result = AccessGigabyteIteControllerByte(
                    &s_gigabyteIteSession.base, &s_gigabyteIteSession.chipID,
                    &s_gigabyteIteSession.originalValue, false);
            }

            if (!result)
            {
                s_gigabyteIteSession.owner = file;
                s_gigabyteIteSession.currentValue = s_gigabyteIteSession.originalValue;
            }
        } break;
        case BLACKSHARP_GIGABYTE_ITE_SET_ENABLED:
        {
            u8 value = packet->enabled;

            if (s_gigabyteIteSession.owner != file)
            {
                result = -EACCES;
                break;
            }

            // Preserve the rollback, even if a write succeeds but verification fails.
            s_gigabyteIteSession.restorePending = true;

            result = AccessGigabyteIteControllerByte(
                &s_gigabyteIteSession.base, &s_gigabyteIteSession.chipID, &value, true);

            if (!result)
            {
                s_gigabyteIteSession.currentValue = value;
            }
        } break;
        case BLACKSHARP_GIGABYTE_ITE_RELEASE:
        {
            releasedValue = s_gigabyteIteSession.originalValue;
            result = RestoreGigabyteIteSession();
        } break;
    }

    if (!result)
    {
        bool active = s_gigabyteIteSession.owner == file;

        packet->session_active = active;
        packet->enabled = (active ? s_gigabyteIteSession.currentValue : releasedValue) != 0;
        packet->original_enabled = (active ? s_gigabyteIteSession.originalValue : releasedValue) != 0;
    }

unlock:
    mutex_unlock(&s_superIoMutex);

    return result;
}

/**
 * ReleaseGigabyteIteFile - Restores the register of a closing owner.
 * @file: File being closed.
 */
void ReleaseGigabyteIteFile(struct file* file)
{
    mutex_lock(&s_superIoMutex);

    if (s_gigabyteIteSession.owner == file)
    {
        int result = RestoreGigabyteIteSession();

        if (result)
        {
            // Retain the snapshot for recovery after the file reference is freed.
            s_gigabyteIteSession.owner = NULL;
            pr_warn("blacksharp_hw: GIGABYTE ITE restoration failed on file close (%d)\n", result);
        }
    }

    mutex_unlock(&s_superIoMutex);
}

/** ShutdownGigabyteIte - Attempts the final restoration of a retained snapshot. */
void ShutdownGigabyteIte(void)
{
    int result;

    mutex_lock(&s_superIoMutex);
    result = RestoreGigabyteIteSession();
    mutex_unlock(&s_superIoMutex);

    if (result)
    {
        pr_err("blacksharp_hw: GIGABYTE ITE restoration failed during module teardown (%d)\n", result);
    }
}
