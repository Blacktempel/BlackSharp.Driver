// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <HardwareAccessPorts.h>
#include <Limits.h>

/// <summary>
/// Defines the driver inventory capacity of 32 mainboard controllers.
/// </summary>
constexpr auto SUPERIO_MAX_CHIP_COUNT = 32;

/// <summary>
/// Lists every legacy index port probed for a Super I/O configuration interface.
/// </summary>
constexpr uint16 SuperIoConfigPorts[] =
{
    HardwareAccessPorts::SuperIoSecondaryIndexPort,
    HardwareAccessPorts::SuperIoPrimaryIndexPort,
    HardwareAccessPorts::SuperIoLegacyLowIndexPort,
    HardwareAccessPorts::SuperIoLegacyHighIndexPort,
};

/// <summary>
/// Marks the shared Nuvoton eSIO page selector as unowned.
/// </summary>
constexpr uint8  NuvotonEsioPageReleased      = 0xFF;

/// <summary>
/// Maximum time, in milliseconds, spent waiting for firmware to release the Nuvoton eSIO page selector.
/// </summary>
constexpr uint32 NuvotonEsioPageWaitTimeoutMs = 60;

/// <summary>
/// Configuration register used to select a Super I/O logical device.
/// </summary>
constexpr uint8  SuperIoRegisterLogicalDeviceSelect   = 0x07;

/// <summary>
/// Configuration register controlling activation of the selected logical device.
/// </summary>
constexpr uint8  SuperIoRegisterLogicalDeviceActivate = 0x30;

/// <summary>
/// First configuration register containing a logical device's runtime I/O base.
/// </summary>
constexpr uint8  SuperIoRegisterRuntimeBaseHigh       = 0x60;

/// <summary>
/// Offset from an indexed runtime base to its data port.
/// </summary>
constexpr uint16 SuperIoRuntimeDataPortOffset         = 5;

/// <summary>
/// Activation-register value indicating that the selected logical device is enabled.
/// </summary>
constexpr uint8 SuperIoLogicalDeviceActivateEnabled = 0x01;

/// <summary>
/// Single-byte configuration-entry key used by SMSC-compatible devices.
/// </summary>
constexpr uint8 SuperIoConfigEnter55                = 0x55;

/// <summary>
/// Common key written to leave Super I/O configuration mode.
/// </summary>
constexpr uint8 SuperIoConfigExit                   = 0xAA;

/// <summary>
/// ITE configuration register used to request exit from configuration mode.
/// </summary>
constexpr uint8  IteConfigRegisterExit                         = 0x02;

/// <summary>
/// Value written to the ITE exit register to leave configuration mode.
/// </summary>
constexpr uint8  IteConfigExitValue                            = 0x02;

/// <summary>
/// Packed legacy ITE configuration-entry key.
/// </summary>
constexpr uint16 IteConfigKeyLegacy                            = 0x8701;

/// <summary>
/// Empty ITE key used for devices that require only repeated entry bytes.
/// </summary>
constexpr uint16 IteConfigKeyZero                              = 0x0000;

/// <summary>
/// Packed ITE configuration-entry key used by the 0x8761 protocol.
/// </summary>
constexpr uint16 IteConfigKey8761                              = 0x8761;

/// <summary>
/// Packed ITE configuration-entry key used by the 0x8228 protocol.
/// </summary>
constexpr uint16 IteConfigKey8228                              = 0x8228;

/// <summary>
/// Repeated ITE unlock byte used to enter configuration mode.
/// </summary>
constexpr uint8  IteConfigEnter87                              = 0x87;

/// <summary>
/// First unlock byte for the ITE legacy low-port configuration sequence.
/// </summary>
constexpr uint8  IteLegacyEntryLowPortStep1                    = 0x87;

/// <summary>
/// Second unlock byte for the ITE legacy low-port configuration sequence.
/// </summary>
constexpr uint8  IteLegacyEntryLowPortStep2                    = 0x01;

/// <summary>
/// First unlock byte for the ITE legacy high-port configuration sequence.
/// </summary>
constexpr uint8  IteLegacyEntryHighPortStep1                   = 0x86;

/// <summary>
/// Second unlock byte for the ITE legacy high-port configuration sequence.
/// </summary>
constexpr uint8  IteLegacyEntryHighPortStep2                   = 0x61;

/// <summary>
/// Dell BIOS EC mailbox register that reports command status.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerStatusRegister      = 0x82;

/// <summary>
/// Dell BIOS EC mailbox register that receives a command selector.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerCommandRegister     = 0x82;

/// <summary>
/// First Dell BIOS EC mailbox argument register.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerArgument0Register   = 0x84;

/// <summary>
/// Second Dell BIOS EC mailbox argument register.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerArgument1Register   = 0x85;

/// <summary>
/// Third Dell BIOS EC mailbox argument register.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerArgument2Register   = 0x86;

/// <summary>
/// Dell BIOS EC command that queries whether a fan index exists.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerCommandFanAvailable = 0x00;

/// <summary>
/// Dell BIOS EC command that applies a manual fan duty.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerCommandFanSetDuty   = 0x01;

/// <summary>
/// Dell BIOS EC command that reads fan state.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerCommandFanRead      = 0x20;

/// <summary>
/// Value written to the Dell BIOS EC status port to execute the prepared mailbox command.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerCommandExecute      = 0x2E;

/// <summary>
/// Dell BIOS EC mode selector for direct manual fan-duty control.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerManualDutyMode      = 0x03;

/// <summary>
/// Sentinel returned when a Dell BIOS EC mailbox value is unavailable.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerUnavailable         = 0xFF;

/// <summary>
/// Maximum status polls while waiting for a Dell BIOS EC mailbox command.
/// </summary>
constexpr uint32 DellBiosEmbeddedControllerWaitRetries         = 0x7530;

/// <summary>
/// Number of fan indices tested when validating Dell BIOS EC support.
/// </summary>
constexpr uint8  DellBiosEmbeddedControllerProbeFanCount       = 3;

/// <summary>
/// ACPI EC status bit indicating that a response byte is ready.
/// </summary>
constexpr uint8  AcpiEcStatusOutputBufferFull = 0x01;

/// <summary>
/// ACPI EC status bit indicating that a command or data byte has not yet been consumed.
/// </summary>
constexpr uint8  AcpiEcStatusInputBufferFull  = 0x02;

/// <summary>
/// ACPI EC command that reads one byte from the selected address.
/// </summary>
constexpr uint8  AcpiEcCommandRead            = 0x80;

/// <summary>
/// ACPI EC command that writes one byte to the selected address.
/// </summary>
constexpr uint8  AcpiEcCommandWrite           = 0x81;

/// <summary>
/// Sentinel used when an ACPI EC byte cannot be read.
/// </summary>
constexpr uint8  AcpiEcUnavailable            = 0xFF;

/// <summary>
/// Maximum status polls for each ACPI EC command phase.
/// </summary>
constexpr uint32 AcpiEcWaitRetries            = 0x7530;

/// <summary>
/// Maximum stale response bytes discarded before issuing a new ACPI EC command.
/// </summary>
constexpr uint32 AcpiEcOutputFlushLimit       = 16;

/// <summary>
/// Four-character <c>ACPI</c> identifier stored for the generic ACPI EC transport.
/// </summary>
constexpr uint32 AcpiEcRawChipID              = 0x41435049;

/// <summary>
/// Selects the bank used by ASUS board EC registers beyond the first 256 bytes.
/// </summary>
constexpr uint8 AcpiEcBankSelectRegister      = 0xFF;

/// <summary>
/// Unlock byte used to enter Aspeed Super I/O configuration mode.
/// </summary>
constexpr uint8 AspeedConfigEnter   = 0xA5;

/// <summary>
/// Device identifier shared by the supported Aspeed AST26xx family.
/// </summary>
constexpr uint8 AspeedDeviceAst26xx = 0x26;

/// <summary>
/// SMSC legacy configuration register used to confirm the active configuration port.
/// </summary>
constexpr uint8 SmscLegacyRegisterPortDetect         = 0x12;

/// <summary>
/// SMSC legacy configuration register containing the high chip-ID byte.
/// </summary>
constexpr uint8 SmscLegacyRegisterChipHigh           = 0x0D;

/// <summary>
/// SMSC legacy configuration register containing the low chip-ID byte.
/// </summary>
constexpr uint8 SmscLegacyRegisterChipLow            = 0x0E;

/// <summary>
/// Standard SMSC configuration register containing the high device-ID byte.
/// </summary>
constexpr uint8 SmscRegisterDeviceIDHigh             = 0x20;

/// <summary>
/// Standard SMSC configuration register containing the low device-ID byte.
/// </summary>
constexpr uint8 SmscRegisterDeviceIDLow              = 0x21;

/// <summary>
/// Selects the standard SMSC hardware-monitor logical device.
/// </summary>
constexpr uint8 SmscLogicalDeviceHardwareMonitor     = 0x05;

/// <summary>
/// Selects the SMSC B397-compatible hardware-monitor logical device.
/// </summary>
constexpr uint8 SmscLogicalDeviceB397HardwareMonitor = 0x08;

/// <summary>
/// Selects the SMSC fan-monitor logical device.
/// </summary>
constexpr uint8 SmscLogicalDeviceFanMonitor          = 0x0A;

/// <summary>
/// Identifies the SMSC SCH5627 monitoring controller.
/// </summary>
constexpr uint8 SmscDeviceSch5627                    = 0xC6;

/// <summary>
/// Identifies the SMSC SCH5636 monitoring controller.
/// </summary>
constexpr uint8 SmscDeviceSch5636                    = 0xC7;

/// <summary>
/// Preserves the documented SCH5636 status nibble while validating the reserved low bits.
/// </summary>
constexpr uint8 SmscSch5636ReservedLowNibbleMask     = 0xF0;

/// <summary>
/// Expected SCH5636 reserved-bit pattern after applying the validation mask.
/// </summary>
constexpr uint8 SmscSch5636ReservedLowNibbleValue    = 0x30;

/// <summary>
/// SMSC device IDs whose runtime base directly exposes the fan-monitor layout.
/// </summary>
constexpr uint8 SmscDirectFanMonitorDeviceIDs[] =
{
    0x51,
    0x59,
    0x5C,
    0x5F,
    0x60,
    0x6B,
};

/// <summary>
/// SMSC device IDs whose runtime base exposes the B397-compatible index/data pair.
/// </summary>
constexpr uint8 SmscB397MonitorDeviceIDs[] =
{
    0x6F,
    0x81,
    0x85,
    0x8C,
};

/// <summary>
/// SMSC device IDs supported through the standard logical-device layout.
/// </summary>
constexpr uint8 SmscStandardDeviceIDs[] =
{
    0x01,
    0x02,
    0x03,
    0x07,
    0x09,
    0x0A,
    0x0B,
    0x0E,
    0x14,
    0x15,
    0x16,
    0x28,
    0x2E,
    0x30,
    0x32,
    0x34,
    0x35,
    0x36,
    0x37,
    0x40,
    0x42,
    0x43,
    0x44,
    0x46,
    0x47,
    0x48,
    0x4C,
    0x4D,
    0x51,
    0x52,
    0x54,
    0x56,
    0x57,
    0x58,
    0x59,
    0x5A,
    0x5B,
    0x5C,
    0x5D,
    0x5F,
    0x60,
    0x62,
    0x65,
    0x67,
    0x68,
    0x6B,
    0x6F,
    0x74,
    0x76,
    0x77,
    0x78,
    0x79,
    0x7A,
    0x7C,
    0x7D,
    0x7F,
    0x81,
    0x83,
    0x85,
    0x89,
    0x8C,
    0x90,
    0xC4,
    0xC6,
    0xC7,
};

/// <summary>
/// National Semiconductor configuration register containing the device identifier.
/// </summary>
constexpr uint8 NationalRegisterDeviceID        = 0x20;

/// <summary>
/// Revision register used by the PC87307 family.
/// </summary>
constexpr uint8 NationalRegisterPc87307Revision = 0x21;

/// <summary>
/// Standard National Semiconductor configuration register containing the revision.
/// </summary>
constexpr uint8 NationalRegisterRevision        = 0x27;

/// <summary>
/// Identifies the National Semiconductor NPCD379 controller.
/// </summary>
constexpr uint8 NationalDeviceNpcd379          = 0x1C;

/// <summary>
/// Identifies the ITE IT8500 through the National-compatible probe path.
/// </summary>
constexpr uint8 NationalDeviceIteIt8500        = 0x85;

/// <summary>
/// Identifies the National Semiconductor PC87308 controller.
/// </summary>
constexpr uint8 NationalDevicePc87308          = 0xA5;

/// <summary>
/// Identifies the National Semiconductor PC87307 controller.
/// </summary>
constexpr uint8 NationalDevicePc87307          = 0xC0;

/// <summary>
/// Identifies the National Semiconductor PC97307 controller.
/// </summary>
constexpr uint8 NationalDevicePc97307          = 0xCF;

/// <summary>
/// Identifies the National Semiconductor PC87317 controller.
/// </summary>
constexpr uint8 NationalDevicePc87317          = 0xD0;

/// <summary>
/// Identifies the alternate PC87317 device-code encoding.
/// </summary>
constexpr uint8 NationalDevicePc87317Alternate = 0xDF;

/// <summary>
/// Identifies the National Semiconductor PC87309 controller.
/// </summary>
constexpr uint8 NationalDevicePc87309          = 0xE0;

/// <summary>
/// Identifies the National Semiconductor PC87360 controller.
/// </summary>
constexpr uint8 NationalDevicePc87360          = 0xE1;

/// <summary>
/// Identifies the National Semiconductor PC87351 controller.
/// </summary>
constexpr uint8 NationalDevicePc87351          = 0xE2;

/// <summary>
/// Identifies the National Semiconductor PC87364 controller.
/// </summary>
constexpr uint8 NationalDevicePc87364          = 0xE4;

/// <summary>
/// Identifies the National Semiconductor PC87365 controller.
/// </summary>
constexpr uint8 NationalDevicePc87365          = 0xE5;

/// <summary>
/// Identifies the National Semiconductor PC87363 controller.
/// </summary>
constexpr uint8 NationalDevicePc87363          = 0xE8;

/// <summary>
/// Identifies the National Semiconductor PC87366 controller.
/// </summary>
constexpr uint8 NationalDevicePc87366          = 0xE9;

/// <summary>
/// Identifies the National Semiconductor PC87392 controller.
/// </summary>
constexpr uint8 NationalDevicePc87392          = 0xEA;

/// <summary>
/// Identifies the National Semiconductor PC87591 controller.
/// </summary>
constexpr uint8 NationalDevicePc87591          = 0xEC;

/// <summary>
/// Identifies the National Semiconductor PC87417 controller.
/// </summary>
constexpr uint8 NationalDevicePc87417          = 0xEE;

/// <summary>
/// Identifies the National Semiconductor PC87372 controller.
/// </summary>
constexpr uint8 NationalDevicePc87372          = 0xF0;

/// <summary>
/// Identifies the National Semiconductor PC87427 controller.
/// </summary>
constexpr uint8 NationalDevicePc87427          = 0xF2;

/// <summary>
/// Identifies the National Semiconductor PC87373 controller.
/// </summary>
constexpr uint8 NationalDevicePc87373          = 0xF3;

/// <summary>
/// Identifies the National Semiconductor PC87382 controller.
/// </summary>
constexpr uint8 NationalDevicePc87382          = 0xF4;

/// <summary>
/// Selects the fan-monitor logical device on PC873xx controllers.
/// </summary>
constexpr uint8 NationalPc873xxLogicalDeviceFan         = 0x09;

/// <summary>
/// Selects the voltage-monitor logical device on PC873xx controllers.
/// </summary>
constexpr uint8 NationalPc873xxLogicalDeviceVoltage     = 0x0D;

/// <summary>
/// Selects the temperature-monitor logical device on PC873xx controllers.
/// </summary>
constexpr uint8 NationalPc873xxLogicalDeviceTemperature = 0x0E;

/// <summary>
/// Runtime register used to select a PC873xx monitoring bank.
/// </summary>
constexpr uint8 NationalPc873xxBankRegister             = 0x09;

/// <summary>
/// Number of direct I/O ports in a PC8736x monitor logical device.
/// </summary>
constexpr uint16 NationalPc873xxRuntimePortCount        = 0x10;

/// <summary>
/// Number of direct I/O ports in an SMSC LPC47M1-compatible fan monitor.
/// </summary>
constexpr uint16 SmscFanMonitorRuntimePortCount         = 0x80;

/// <summary>
/// Nuvoton configuration register containing the high device-ID byte.
/// </summary>
constexpr uint8  NuvotonConfigRegisterDeviceIDHigh         = 0x20;

/// <summary>
/// Nuvoton configuration register containing the low device-ID byte.
/// </summary>
constexpr uint8  NuvotonConfigRegisterDeviceIDLow          = 0x21;

/// <summary>
/// Nuvoton configuration register containing the high revision byte.
/// </summary>
constexpr uint8  NuvotonConfigRegisterRevisionHigh         = 0xF0;

/// <summary>
/// Nuvoton configuration register containing the low revision byte.
/// </summary>
constexpr uint8  NuvotonConfigRegisterRevisionLow          = 0xF1;

/// <summary>
/// Nuvoton configuration register distinguishing compatible device subtypes.
/// </summary>
constexpr uint8  NuvotonConfigRegisterDeviceSubtype        = 0xEC;

/// <summary>
/// Nuvoton configuration register that can lock hardware-monitor I/O decoding.
/// </summary>
constexpr uint8  NuvotonHardwareMonitorIoSpaceLockRegister = 0x28;

/// <summary>
/// Bit that reports or controls the Nuvoton hardware-monitor I/O-space lock.
/// </summary>
constexpr uint8  NuvotonHardwareMonitorIoSpaceLockMask     = 0x10;

/// <summary>
/// Alternate first configuration register containing the runtime I/O base on selected Nuvoton chips.
/// </summary>
constexpr uint8  NuvotonAlternateRuntimeBaseHigh           = 0x64;

/// <summary>
/// Nuvoton runtime register used to select the active hardware-monitor bank.
/// </summary>
constexpr uint8  NuvotonBankSelectRegister                 = 0x4E;

/// <summary>
/// Nuvoton hardware-monitor bank containing VBAT control registers.
/// </summary>
constexpr uint8  NuvotonVbatBank                           = 0x00;

/// <summary>
/// Nuvoton runtime register that enables VBAT-backed monitoring.
/// </summary>
constexpr uint8  NuvotonVbatEnableRegister                 = 0x5D;

/// <summary>
/// Bit enabling VBAT-backed monitoring on affected Nuvoton generations.
/// </summary>
constexpr uint8  NuvotonVbatEnableMask                     = 0x01;

/// <summary>
/// Nuvoton runtime register that separately enables VBAT voltage measurement.
/// </summary>
constexpr uint8  NuvotonVbatVoltageEnableRegister          = 0x47;

/// <summary>
/// Bit enabling VBAT voltage measurement on affected Nuvoton generations.
/// </summary>
constexpr uint8  NuvotonVbatVoltageEnableMask              = 0x04;

/// <summary>
/// Removes the silicon revision nibble from a Nuvoton eSIO device ID.
/// </summary>
constexpr uint16 NuvotonEsioChipFamilyMask                 = 0xFFF0;

/// <summary>
/// Identifies the NCT6683 eSIO device family.
/// </summary>
constexpr uint16 NuvotonNct6683ChipFamily                  = 0xC730;

/// <summary>
/// Identifies the NCT6686 eSIO device family.
/// </summary>
constexpr uint16 NuvotonNct6686ChipFamily                  = 0xD440;

/// <summary>
/// Identifies the NCT6687 eSIO device family.
/// </summary>
constexpr uint16 NuvotonNct6687ChipFamily                  = 0xD590;

/// <summary>
/// Defines the Nuvoton NCT5887D chip identifier used by the native driver.
/// </summary>
constexpr uint16 NuvotonNct5887DChipID                     = 0xD505;

/// <summary>
/// Configuration chip identifier of the Nuvoton NCT6701D.
/// </summary>
constexpr uint16 NuvotonNct6701DChipID                     = 0xD806;

/// <summary>
/// Defines the subtype mask for the Nuvoton NCT5887D.
/// </summary>
constexpr uint8  NuvotonNct5887DSubtypeMask                = 0x80;

/// <summary>
/// Defines the revision flag that identifies the Nuvoton NCT5887D.
/// </summary>
constexpr uint32 NuvotonRevisionFlagNct5887D               = 0x80000000;

/// <summary>
/// ITE configuration register containing the silicon revision.
/// </summary>
constexpr uint8  IteConfigRegisterRevision                 = 0x22;

/// <summary>
/// Nuvoton chip families that require the VBAT-backed monitoring enable bit.
/// </summary>
constexpr uint8 NuvotonVbatEnableChipIDs[] =
{
    0x52,
    0xA0,
    0xA5,
    0xB3,
    0xB4,
    0xC3,
    0xC5,
    0xC8,
    0xC9,
    0xD1,
    0xD3,
    0xD4,
    0xD8,
};

/// <summary>
/// Nuvoton chip families that require the separate VBAT voltage enable bit.
/// </summary>
constexpr uint8 NuvotonVbatVoltageEnableChipIDs[] =
{
    0xA5,
    0xB3,
    0xB4,
    0xC3,
    0xC5,
};

/// <summary>
/// Nuvoton chip families whose runtime base starts at the alternate configuration register.
/// </summary>
constexpr uint8 NuvotonAlternateRuntimeBaseChipIDs[] =
{
    0xC8,
    0xC9,
    0xD3,
    0xD8,
};

/// <summary>
/// Nuvoton chip identifiers that implement the hardware-monitor I/O-space lock bit.
/// </summary>
constexpr uint16 NuvotonHardwareMonitorIoSpaceLockChipIDs[] =
{
    0xC803,
    0xC911,
    0xC913,
    0xD121,
    0xD352,
    0xD423,
    0xD42A,
    0xD42B,
    0xD451,
    0xD802,
    NuvotonNct6701DChipID,
};

/// <summary>
/// High device-ID bytes accepted by the Nuvoton-compatible runtime implementation.
/// </summary>
constexpr uint8 NuvotonCompatibleChipIDs[] =
{
    0x03,
    0x04,
    0x05,
    0x06,
    0x07,
    0x08,
    0x09,
    0x10,
    0x11,
    0x15,
    0x1C,
    0x21,
    0x30,
    0x3C,
    0x40,
    0x52,
    0x59,
    0x60,
    0x68,
    0x70,
    0x71,
    0x72,
    0x79,
    0x7A,
    0x7B,
    0x80,
    0x82,
    0x85,
    0x87,
    0x88,
    0x96,
    0x97,
    0xA0,
    0xA2,
    0xA5,
    0xB0,
    0xB2,
    0xB3,
    0xB4,
    0xC3,
    0xC4,
    0xC5,
    0xC7,
    0xC8,
    0xC9,
    0xCA,
    0xD1,
    0xD2,
    0xD3,
    0xD4,
    0xD5,
    0xD8,
};

/// <summary>
/// Exact Fintek chip identifiers accepted by the hardware-monitor implementation.
/// </summary>
constexpr uint16 FintekCompatibleChipIDs[] =
{
    0x0341,
    0x0406,
    0x0408,
    0x0501,
    0x0507,
    0x0541,
    0x0581,
    0x0601,
    0x0704,
    0x0723,
    0x0814,
    0x0901,
    0x0909,
    0x1001,
    0x1005,
    0x1014,
    0x101D,
    0x1106,
    0x1117,
    0x1118,
    0x150F,
    0x1C10,
};

/// <summary>
/// Family identifier used to recognize Fintek devices whose revision is encoded in the low nibble.
/// </summary>
constexpr uint16 FintekCompatibleMaskedID     = 0x1C10;

/// <summary>
/// Removes the revision nibble before matching the compatible Fintek family identifier.
/// </summary>
constexpr uint16 FintekCompatibleMaskedIDMask = 0xFFF0;

/// <summary>
/// ITE identifiers handled by the Nuvoton-compatible runtime register protocol.
/// </summary>
constexpr uint16 NuvotonIteCompatibleChipIDs[] =
{
    0x0708,
    0x0710,
    0x0711,
    0x0890,
};

/// <summary>
/// High chip-ID byte of the VIA controller handled through the Nuvoton-compatible protocol.
/// </summary>
constexpr uint8 NuvotonViaCompatibleChipHigh           = 0x3C;

/// <summary>
/// High chip-ID byte of the ASUS controller handled through the Nuvoton-compatible protocol.
/// </summary>
constexpr uint8 NuvotonAsusCompatibleChipHigh          = 0x59;

/// <summary>
/// Alternate ASUS high chip-ID byte handled through the Nuvoton-compatible protocol.
/// </summary>
constexpr uint8 NuvotonAsusCompatibleAlternateChipHigh = 0x87;

/// <summary>
/// Exact ITE chip identifiers accepted before applying the guarded family-range heuristic.
/// </summary>
constexpr uint16 KnownIteChipIDs[] =
{
    0x5121,
    0x5570,
    0x5571,
    0x5770,
    0x8228,
    0x8390,
    0x8882,
    0x8883,
    0x8987,
    0x8991,
};

/// <summary>
/// First ITE family identifier eligible for guarded compatibility probing.
/// </summary>
constexpr uint16 IteChipIDRangeStart                      = 0x8500;

/// <summary>
/// Last ITE family identifier eligible for guarded compatibility probing.
/// </summary>
constexpr uint16 IteChipIDRangeEnd                        = 0x8799;

/// <summary>
/// Identifies the Fintek F71858 controller and its distinct logical-device layout.
/// </summary>
constexpr uint16 FintekF71858ChipID                       = 0x0507;

/// <summary>
/// Vendor signature returned by supported Fintek configuration interfaces.
/// </summary>
constexpr uint16 FintekVendorID                           = 0x1934;

/// <summary>
/// Fintek configuration register containing the vendor signature.
/// </summary>
constexpr uint8  FintekVendorIDRegister                   = 0x23;

/// <summary>
/// Selects the hardware-monitor logical device on the Fintek F71858.
/// </summary>
constexpr uint8  FintekF71858HardwareMonitorLogicalDevice = 0x02;

/// <summary>
/// Selects the standard Fintek hardware-monitor logical device.
/// </summary>
constexpr uint8  FintekHardwareMonitorLogicalDevice       = 0x04;

/// <summary>
/// Offset from the Fintek runtime base to its register-index port.
/// </summary>
constexpr uint16 FintekRuntimeIndexPortOffset             = 0x0005;

/// <summary>
/// Low bits that must be clear for an aligned Fintek runtime base.
/// </summary>
constexpr uint16 FintekRuntimeBaseAlignmentMask           = 0x0007;

/// <summary>
/// Extracts the aligned I/O address from Fintek runtime-base registers.
/// </summary>
constexpr uint16 FintekRuntimeBaseAddressMask             = 0xFFF8;

/// <summary>
/// Rejects reserved high and low bits in a Fintek runtime-base encoding.
/// </summary>
constexpr uint16 FintekRuntimeBaseValidationMask          = 0xF007;

/// <summary>
/// Rejects Fintek runtime windows mapped into the legacy low-port range.
/// </summary>
constexpr uint16 FintekMinimumRuntimeBase                 = 0x0100;

/// <summary>
/// Selects the Nuvoton hardware-monitor logical device.
/// </summary>
constexpr uint8  NuvotonHardwareMonitorLogicalDevice      = 0x0B;

/// <summary>
/// Selects the ITE hardware-monitor logical device.
/// </summary>
constexpr uint8  IteHardwareMonitorLogicalDevice          = 0x04;

/// <summary>
/// Selects the ITE GPIO logical device.
/// </summary>
constexpr uint8  IteGpioLogicalDevice                     = 0x07;

/// <summary>
/// Selects the GPIO data port base address in the ITE GPIO logical device.
/// </summary>
constexpr uint8  IteGpioRuntimeBaseRegister               = 0x62;

/// <summary>
/// Selects the upper address bits and alignment bits that must be zero in an ITE GPIO base address.
/// </summary>
constexpr uint16 IteGpioRuntimeBaseValidationMask         = 0xF007;

/// <summary>
/// Identifies the IT8712F GPIO layout.
/// </summary>
constexpr uint16 IteIt8712FChipID                         = 0x8712;

/// <summary>
/// Identifies the IT8716F GPIO layout.
/// </summary>
constexpr uint16 IteIt8716FChipID                         = 0x8716;

/// <summary>
/// Identifies the IT8718F GPIO layout.
/// </summary>
constexpr uint16 IteIt8718FChipID                         = 0x8718;

/// <summary>
/// Identifies the IT8720F GPIO layout.
/// </summary>
constexpr uint16 IteIt8720FChipID                         = 0x8720;

/// <summary>
/// Identifies the IT8721F GPIO layout.
/// </summary>
constexpr uint16 IteIt8721FChipID                         = 0x8721;

/// <summary>
/// Identifies the IT8726F GPIO layout.
/// </summary>
constexpr uint16 IteIt8726FChipID                         = 0x8726;

/// <summary>
/// Identifies the IT8772E GPIO layout.
/// </summary>
constexpr uint16 IteIt8772EChipID                         = 0x8772;
