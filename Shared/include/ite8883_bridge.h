// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

#pragma once

/** Identifies the Super I/O port that can expose the IT8883 bridge. */
#define ITE8883_SECONDARY_PORT 0x4EU

/** Identifies the bridge in Super I/O configuration space. */
#define ITE8883_BRIDGE_ID 0x8883U

/** Selects the bridge forwarding register. */
#define ITE8883_FORWARDING_REGISTER 0x22U

/** Enables transparent access to the monitor behind the bridge. */
#define ITE8883_TRANSPARENT_FORWARDING 0x80U

/** Selects the high byte of the visible chip ID. */
#define ITE8883_CHIP_ID_HIGH_REGISTER 0x20U

/** Selects the low byte of the visible chip ID. */
#define ITE8883_CHIP_ID_LOW_REGISTER 0x21U

/** Defines the delay after enabling transparent forwarding, in milliseconds. */
#define ITE8883_FORWARDING_DELAY_MS 1U

/**
 * IsIte8883Bridge - Checks the live bridge identity at the secondary port.
 * @port: The configuration index port.
 * @chipID: The chip ID read from configuration space.
 *
 * Return: True for IT8883 on the secondary port. False otherwise.
 */
static inline bool IsIte8883Bridge(unsigned short port, unsigned short chipID)
{
    return port == ITE8883_SECONDARY_PORT && chipID == ITE8883_BRIDGE_ID;
}

/**
 * IsIte8883Monitor - Checks for an ITE monitor ID accepted after bridge recovery.
 * @chipID: The chip ID read from configuration space.
 *
 * Return: True for an IT8733F or IT8792E. False otherwise.
 */
static inline bool IsIte8883Monitor(unsigned short chipID)
{
    return chipID == 0x8733U || chipID == 0x8792U;
}

/**
 * IsOpenSecondaryIteMonitor - Checks which visible monitors can retain their configuration mode.
 * @chipID: The chip ID read from the secondary port.
 *
 * Return: True when the monitor can be probed in its current configuration mode.
 */
static inline bool IsOpenSecondaryIteMonitor(unsigned short chipID)
{
    return IsIte8883Monitor(chipID) || chipID == 0x8695U || chipID == 0x8790U;
}

/**
 * RecoverIte8883Bridge - Makes a confirmed IT8883 bridge transparent.
 * @port: The configuration index port held by the caller.
 * @chipID: The live chip ID read from that port.
 * @writeConfiguration: Writes a byte through the configuration port pair.
 * @waitMilliseconds: Delays the identity read after the bridge write.
 * @readConfiguration: Reads a byte through the configuration port pair.
 *
 * Return: The visible hardware monitor ID if recognized. Zero otherwise.
 */
static inline unsigned short RecoverIte8883Bridge(
    unsigned short port,
    unsigned short chipID,
    void (*writeConfiguration)(unsigned short, unsigned char, unsigned char),
    void (*waitMilliseconds)(unsigned int),
    unsigned char (*readConfiguration)(unsigned short, unsigned char))
{
    unsigned char idHigh;
    unsigned char idLow;
    unsigned short monitorID;

    if (!IsIte8883Bridge(port, chipID))
    {
        return 0;
    }

    // Enable transparent forwarding before checking the downstream identity.
    writeConfiguration(port, ITE8883_FORWARDING_REGISTER, ITE8883_TRANSPARENT_FORWARDING);
    waitMilliseconds(ITE8883_FORWARDING_DELAY_MS);

    idHigh = readConfiguration(port, ITE8883_CHIP_ID_HIGH_REGISTER);
    idLow = readConfiguration(port, ITE8883_CHIP_ID_LOW_REGISTER);
    monitorID = (unsigned short)(((unsigned short)idHigh << 8) | idLow);

    return IsIte8883Monitor(monitorID) ? monitorID : 0;
}
