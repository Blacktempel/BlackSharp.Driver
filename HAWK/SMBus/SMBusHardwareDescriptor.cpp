// SPDX-License-Identifier: MPL-2.0

#include <SMBusHardwareDescriptor.h>

#include <Device.h>
#include <HardwareAccessPorts.h>
#include <PciVendorIdentifiers.h>

#include <SMBusI801.h>
#include <SMBusPiix4.h>
#include <SMBusSkylakeIMC.h>
#include <SMBus/SMBusSkylakeIMCHardware.h>

/// <summary>
/// PCI configuration offset of the command register controlling I/O decoding.
/// </summary>
constexpr auto PCI_CMD = 0x04;

/// <summary>
/// PCI command bit enabling the controller's I/O BAR.
/// </summary>
constexpr auto PCI_CMD_IO_BIT = 0x01;

/// <summary>
/// Number of consecutive ports required by a PCI-backed SMBus controller.
/// </summary>
constexpr uint32 SMBUS_IO_PORT_WINDOW_LENGTH = 0x20;

/// <summary>
/// Selects an AMD FCH power-management register on legacy southbridges.
/// </summary>
constexpr auto AMD_PM_INDEX_PORT    = 0xCD6;

/// <summary>
/// Transfers the AMD FCH power-management register selected through the index port.
/// </summary>
constexpr auto AMD_PM_DATA_PORT     = 0xCD7;

/// <summary>
/// Physical base of the AMD FCH power-management MMIO register window.
/// </summary>
constexpr auto AMD_FCH_PM_MMIO_BASE = 0xFED80300ull;

/// <summary>
/// Byte length of the AMD FCH power-management MMIO register window.
/// </summary>
constexpr auto AMD_FCH_PM_MMIO_SIZE = 8u;

/// <summary>
/// Identifies the AMD Hudson-2 SMBus controller.
/// </summary>
constexpr auto PCI_DEVICE_AMD_HUDSON2 = 0x780B;

/// <summary>
/// Identifies the AMD KernCZ SMBus controller.
/// </summary>
constexpr auto PCI_DEVICE_AMD_KERNCZ  = 0x790B;

/// <summary>
/// PCI configuration offset of the controller revision identifier.
/// </summary>
constexpr auto PCI_REVISION_ID        = 0x08;

/// <summary>
/// Indicates that descriptor discovery requires no temporary PCI state change.
/// </summary>
static constexpr uint32 SMBusDescriptorFlagNone             = 0x00000000;

/// <summary>
/// Requests temporary PCI I/O-space decoding when firmware left the controller disabled.
/// </summary>
static constexpr uint32 SMBusDescriptorFlagEnablePciIoSpace = 0x00000001;

/// <summary>
/// Enables descriptor-required host bits and resolves a PCI-backed SMBus I/O base.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyPciIoBase               (uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Selects the generation-specific SB600/SB800 base discovery path.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyAtiSb600OrAmdSb800Base  (uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Resolves an AMD FCH SMBus base through power-management MMIO or indexed I/O registers.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyAmdFchPmIoBase          (uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Resolves the auxiliary SMBus window on recent AMD KernCZ chipsets.
/// </summary>
/// <param name="pciAddress">The packed PCI address of the chipset function.</param>
/// <param name="desc">The auxiliary host descriptor.</param>
/// <param name="result">Receives the discovered port and PCI configuration.</param>
/// <param name="ownership">Receives any temporary configuration ownership.</param>
/// <returns>The discovery status.</returns>
static NTSTATUS IdentifyAmdFchAuxiliaryIoBase   (uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Completes discovery for mailbox-backed controllers that do not expose an I/O base.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyNoBase                  (uint32 pciAddress, const SMBusHardwareDescriptor& desc, SMBusIdentificationResult& result, SMBusConfigurationOwnership& ownership);

/// <summary>
/// Creates the Intel I801 interface bound to the discovered PCI function and I/O base.
/// </summary>
/// <param name="identification">The identification used by the operation.</param>
/// <param name="smbusIndex">The SMBus index used by the operation.</param>
/// <param name="interface">The interface used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS CreateI801Interface             (const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface);

/// <summary>
/// Creates the PIIX4-compatible interface bound to the discovered PCI function and I/O base.
/// </summary>
/// <param name="identification">The identification used by the operation.</param>
/// <param name="smbusIndex">The SMBus index used by the operation.</param>
/// <param name="interface">The interface used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS CreatePiix4Interface            (const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface);

/// <summary>
/// Creates a PIIX4-compatible interface that uses the AMD FCH auxiliary host.
/// </summary>
/// <param name="identification">The validated auxiliary host information.</param>
/// <param name="smbusIndex">The descriptor's zero-based interface index.</param>
/// <param name="interface">Receives the auxiliary host interface.</param>
/// <returns>The interface initialization status.</returns>
static NTSTATUS CreateAmdFchAuxiliaryInterface  (const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface);

/// <summary>
/// Creates an SMBus interface for one Skylake IMC PCI mailbox.
/// </summary>
/// <param name="identification">The identification result containing the PCI address.</param>
/// <param name="smbusIndex">The zero-based mailbox index.</param>
/// <param name="interface">Receives the allocated interface on success.</param>
/// <returns>STATUS_SUCCESS, STATUS_NOT_SUPPORTED for an unavailable optional mailbox, or STATUS_INSUFFICIENT_RESOURCES if allocation fails.</returns>
static NTSTATUS CreateSkylakeIMCInterface       (const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface);

/// <summary>
/// Declares an exact-match Intel I801 descriptor with standard PCI BAR discovery.
/// </summary>
#define SMBUS_I801(vendor, device, offset, name) \
    { { SMBusType::I801_Any, vendor, device, offset, name }, IdentifyPciIoBase, CreateI801Interface, 1, 0xFFFE, 0x0000, 0x40, 0x01, SMBusDescriptorFlagEnablePciIoSpace }

/// <summary>
/// Declares a masked Intel I801 descriptor for a PCI device family.
/// </summary>
#define SMBUS_I801_MASK(vendor, device, offset, mask, name) \
    { { SMBusType::I801_Any, vendor, device, offset, name }, IdentifyPciIoBase, CreateI801Interface, 1, mask, 0x0000, 0x00, 0x00, SMBusDescriptorFlagEnablePciIoSpace }

/// <summary>
/// Declares an exact-match PIIX4-compatible descriptor with standard PCI BAR discovery.
/// </summary>
#define SMBUS_PIIX4(vendor, device, offset, name) \
    { { SMBusType::Piix4_Any, vendor, device, offset, name }, IdentifyPciIoBase, CreatePiix4Interface, 1, 0xFFFE, 0x0000, 0xD2, 0x01, SMBusDescriptorFlagEnablePciIoSpace }

/// <summary>
/// Declares a PIIX4-compatible descriptor whose decoded BAR requires a fixed offset.
/// </summary>
#define SMBUS_PIIX4_ADD(vendor, device, offset, mask, add, name) \
    { { SMBusType::Piix4_Any, vendor, device, offset, name }, IdentifyPciIoBase, CreatePiix4Interface, 1, mask, add, 0x00, 0x00, SMBusDescriptorFlagEnablePciIoSpace }

/// <summary>
/// Declares an ATI SB600 or AMD SB800 descriptor using generation-specific base discovery.
/// </summary>
#define SMBUS_AMD_SB600_SB800(vendor, device, name) \
    { { SMBusType::Piix4_Any, vendor, device, 0x90, name }, IdentifyAtiSb600OrAmdSb800Base, CreatePiix4Interface, 1, 0xFFFE, 0x0000, 0xD2, 0x01, SMBusDescriptorFlagEnablePciIoSpace }

/// <summary>
/// Declares an AMD FCH descriptor whose base is stored in power-management registers.
/// </summary>
#define SMBUS_AMD_FCH(vendor, device, name) \
    { { SMBusType::Piix4_Any, vendor, device, 0x00, name }, IdentifyAmdFchPmIoBase, CreatePiix4Interface, 1, 0xFFE0, 0x0000, 0x00, 0x00, SMBusDescriptorFlagNone }

/// <summary>
/// Declares the Intel IMC descriptor for SMBus access through PCI mailboxes.
/// </summary>
#define SMBUS_SKYLAKE_IMC(vendor, device, name) \
    { { SMBusType::SkylakeIMC, vendor, device, 0x00, name }, IdentifyNoBase, CreateSkylakeIMCInterface, SMBusSkylakeIMCHardware::ChannelCount, 0x0000, 0x0000, 0x00, 0x00, SMBusDescriptorFlagNone }

static constexpr SMBusHardwareDescriptor SMBusDescriptors[] =
{
    // Intel I801/PCH-compatible SMBus controllers using the standard PCI I/O base register.
    // The common I801 base is read from PCI config offset 0x20 and only bit 0 is masked.
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xE422, 0x20, "PTL-H SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xE322, 0x20, "PTL-H SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xAE22, 0x20, "ARL-S/HX SOC"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA822, 0x20, "LNL SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7F23, 0x20, "ARL-S/HX PCH"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7722, 0x20, "ARL-U/H SMBus"     ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7E22, 0x20, "MTL-U/P/H SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x6E23, 0x20, "NVL-S SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x4D22, 0x20, "WCL-U SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x18DF, 0x20, "ICX-D SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x20AE, 0x20, "ARL-H SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x207E, 0x20, "MTL-P SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA0A3, 0x20, "TGL-LP SMBus"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x34A3, 0x20, "ICL-LP SMBus"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x51A3, 0x20, "ADL-P/M SMBus"     ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x54A3, 0x20, "ADL-N SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7A23, 0x20, "RPL-S SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7AA3, 0x20, "ADL-S SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x43A3, 0x20, "RKL-H SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x38A3, 0x20, "X500 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x06A3, 0x20, "CML-H SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x02A3, 0x20, "CML-LP SMBus"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA3A3, 0x20, "CML-V SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA323, 0x20, "CNL SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x9DA3, 0x20, "CNL-LP SMBus"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA2A3, 0x20, "KabyLake SMBus"    ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA223, 0x20, "Lewisburg-NS"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA1A3, 0x20, "Lewisburg SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0xA123, 0x20, "Skylake-H SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x9D23, 0x20, "Skylake-U/Y SMBus" ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x9CA2, 0x20, "Broadwell-LP SMBus"),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x8CA2, 0x20, "9-series SMBus"    ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x9C22, 0x20, "LynxPoint-LP SMBus"),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x8C22, 0x20, "LynxPoint SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x8D22, 0x20, "Wellsburg SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1E22, 0x20, "PPT SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1EA2, 0x20, "CPT SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1D22, 0x20, "PBG SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1DA2, 0x20, "PBG SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1D72, 0x20, "X79 SMBus-?"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1C22, 0x20, "CPT SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1CA2, 0x20, "CPT SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x3B30, 0x20, "IBX SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x23B0, 0x20, "Coleto Creek"      ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2330, 0x20, "Cave Creek"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x1BC9, 0x20, "Emmitsburg SMBus"  ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x3A60, 0x20, "ICH10 Corp SMBus"  ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x3A30, 0x20, "ICH10 Cons SMBus"  ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2930, 0x20, "ICH9 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x283E, 0x20, "ICH8 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x27DA, 0x20, "ICH7 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x266A, 0x20, "ICH6 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x25A4, 0x20, "6300ESB SMBus"     ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x269B, 0x20, "3100/ESB2 SMBus"   ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x24D3, 0x20, "ICH5 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x24C3, 0x20, "ICH4 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2483, 0x20, "ICH3 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2453, 0x20, "C-ICH SMBus"       ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2443, 0x20, "ICH2 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2423, 0x20, "ICH0 SMBus"        ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x2413, 0x20, "ICH SMBus"         ),
    SMBUS_I801(PciVendorIdentifiers::IntelVendorID, 0x7603, 0x20, "82468GX SMBus"     ),

    // Intel Atom/Tolapai-derived I801-compatible paths.
    // These chipsets need wider base alignment than the common I801 path.
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x5032, 0x20, 0xFFE0, "Tolapai SMBus"    ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x4B23, 0x20, 0xFFE0, "EHL SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x4DA3, 0x20, 0xFFE0, "JSL SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x31D4, 0x20, 0xFFE0, "GLK SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x5AD4, 0x20, 0xFFE0, "APL SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x0AD4, 0x20, 0xFFE0, "BXT SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x19DF, 0x20, 0xFFE0, "DNV SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x1F3C, 0x20, 0xFFE0, "AVN SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x1F3D, 0x20, 0xFFE0, "Avoton SMBus-B"   ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x1F15, 0x20, 0xFFE0, "Avoton SMBus-C"   ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x2292, 0x20, 0xFFE0, "CHV/BSW SMBus"    ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x0F12, 0x20, 0xFFE0, "VLW SMBus"        ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x0C60, 0x40, 0xFFC0, "Centerton SMBus"  ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x8119, 0x40, 0xFFC0, "Poulsbo SMBus"    ),
    SMBUS_I801_MASK(PciVendorIdentifiers::IntelVendorID, 0x8186, 0x40, 0xFFC0, "TunnelCreek SMBus"),

    // PIIX4/AMD-compatible SMBus controllers.
    SMBUS_PIIX4(PciVendorIdentifiers::IntelVendorID, 0x7113, 0x90, "PIIX4 SMBus"     ),
    SMBUS_PIIX4(PciVendorIdentifiers::IntelVendorID, 0x719B, 0x98, "i440MX SMBus"    ),
    SMBUS_PIIX4(PciVendorIdentifiers::AtiVendorID  , 0x4353, 0x98, "ATI SB200C SMBus"),
    SMBUS_PIIX4(PciVendorIdentifiers::AtiVendorID  , 0x4363, 0x98, "ATI SB300C SMBus"),
    SMBUS_PIIX4(PciVendorIdentifiers::AtiVendorID  , 0x4372, 0x90, "ATI SB400 SMBus" ),
    SMBUS_PIIX4(0x1055                             , 0x9463, 0x90, "SLC90E66 SMBus"  ),

    // The ATI device 0x4385 can be old SB600-compatible or newer SB800/Hudson-1.
    // PCI revision selects the base discovery method: < 0x40 uses PCI 0x90,
    // >= 0x40 uses AMD PM 0x2C/0x2D.
    SMBUS_AMD_SB600_SB800(PciVendorIdentifiers::AtiVendorID, 0x4385, "ATI/AMD SB600+ SMBus"),

    // Modern AMD FCH/Hudson/CZ SMBus base lookup via AMD PM indexed registers.
    SMBUS_AMD_FCH(PciVendorIdentifiers::AmdVendorID  , 0x780B, "AMD Hudson SMBus"),
    SMBUS_AMD_FCH(PciVendorIdentifiers::AmdVendorID  , 0x790B, "AMD CZ/FCH SMBus"),
    { { SMBusType::Piix4_Any, PciVendorIdentifiers::AmdVendorID, PCI_DEVICE_AMD_KERNCZ, 0x00, "AMD CZ/FCH Auxiliary SMBus" },
        IdentifyAmdFchAuxiliaryIoBase, CreateAmdFchAuxiliaryInterface, 1, 0xFFE0, 0x0000, 0x00, 0x00, SMBusDescriptorFlagNone },
    SMBUS_AMD_FCH(PciVendorIdentifiers::HygonVendorID, 0x790B, "AMD CZ/FCH SMBus"),

    // Older AMD SMBus controllers: base is PCI config 0x58 plus the SMBus register window offset 0xE0.
    SMBUS_PIIX4_ADD(PciVendorIdentifiers::AmdVendorID, 0x7403, 0x58, 0xFFF0, 0x00E0, "AMD 755 SMBus" ),
    SMBUS_PIIX4_ADD(PciVendorIdentifiers::AmdVendorID, 0x740B, 0x58, 0xFFF0, 0x00E0, "AMD 756 SMBus" ),
    SMBUS_PIIX4_ADD(PciVendorIdentifiers::AmdVendorID, 0x7413, 0x58, 0xFFF0, 0x00E0, "AMD 766 SMBus" ),
    SMBUS_PIIX4_ADD(PciVendorIdentifiers::AmdVendorID, 0x7443, 0x58, 0xFFF0, 0x00E0, "AMD 768 SMBus" ),
    SMBUS_PIIX4_ADD(PciVendorIdentifiers::AmdVendorID, 0x746B, 0x58, 0xFFF0, 0x00E0, "AMD 8111 SMBus"),

    // Skylake-family IMC mailbox-backed SMBus controllers.
    SMBUS_SKYLAKE_IMC(PciVendorIdentifiers::IntelVendorID, SMBusSkylakeIMCHardware::PCIDeviceID, "Skylake IMC SMBus"),
};

/// <inheritdoc/>
const SMBusHardwareDescriptor* GetSMBusHardwareDescriptors(uint32& count)
{
    count = constArraySize(SMBusDescriptors);

    return SMBusDescriptors;
}

/// <inheritdoc/>
bool TryCreateExperimentalSMBusDescriptor(uint16 vendorID, uint16 deviceID, SMBusHardwareDescriptor& descriptor)
{
    // No enable bits are written for experimental hardware. An already configured I/O BAR is mandatory.
    if (vendorID == PciVendorIdentifiers::IntelVendorID)
    {
        descriptor = { { SMBusType::I801_Experimental, vendorID, deviceID, 0x20, "Experimental Intel SMBus" },
            IdentifyPciIoBase, CreateI801Interface, 1, 0xFFFE, 0, 0, 0, SMBusDescriptorFlagNone };

        return true;
    }

    if (vendorID == PciVendorIdentifiers::AmdVendorID || vendorID == PciVendorIdentifiers::AtiVendorID)
    {
        descriptor = { { SMBusType::Piix4_Experimental, vendorID, deviceID, 0x90, "Experimental AMD SMBus" },
            IdentifyPciIoBase, CreatePiix4Interface, 1, 0xFFFE, 0, 0, 0, SMBusDescriptorFlagNone };

        return true;
    }

    return false;
}

/// <summary>
/// Determines whether a decoded SMBus base is nonzero and its complete register window is allowlisted.
/// </summary>
/// <param name="baseAddress">The base address used by the operation.</param>
/// <returns>
/// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
/// </returns>
static bool IsValidSmbusIoBase(uint16 baseAddress)
{
    return baseAddress != 0
        && baseAddress < 0xFF00
        && HardwareAccessPorts::IsSafeIoPortRange(baseAddress, SMBUS_IO_PORT_WINDOW_LENGTH);
}

/// <summary>
/// Reads the PCI command register and refreshes the identification record's I/O-decoding state.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS RefreshPciIoState(uint32 pciAddress, SMBusIdentificationResult& result)
{
    uint16 pciCommand = 0;

    // Read the authoritative PCI command register before reporting or modifying I/O decoding.
    auto   status     = Device::ReadPciConfigUInt16(pciAddress, PCI_CMD, pciCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    result.PCICommand  = pciCommand;
    result.IsIOEnabled = (pciCommand & PCI_CMD_IO_BIT) != 0;

    return STATUS_SUCCESS;
}

/// <summary>
/// Clears and verifies only the PCI configuration bits previously enabled by HAWK.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="offset">The offset used by the operation.</param>
/// <param name="mask">The mask used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS ClearPciConfigBits(uint32 pciAddress, uint8 offset, uint8 mask)
{
    if (mask == 0)
    {
        return STATUS_SUCCESS;
    }

    uint8 currentValue = 0;

    // Re-read shared configuration so unrelated firmware or driver changes are preserved.
    auto  status       = Device::ReadPciConfigUInt8(pciAddress, offset, currentValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto restoredValue = static_cast<uint8>(currentValue & ~mask);

    if (restoredValue == currentValue)
    {
        return STATUS_SUCCESS;
    }

    // Clear only the bits recorded in the ownership mask.
    status = Device::WritePciConfigUInt8(pciAddress, offset, restoredValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    uint8 verifiedValue = 0;
    // Verify that hardware accepted the requested restoration.
    status              = Device::ReadPciConfigUInt8(pciAddress, offset, verifiedValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    return (verifiedValue & mask) == 0
         ? STATUS_SUCCESS
         : STATUS_DEVICE_CONFIGURATION_ERROR;
}

/// <summary>
/// Clears and verifies the PCI command I/O-space bit while preserving other command flags.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS ClearPciIoSpaceEnable(uint32 pciAddress)
{
    uint16 currentCommand = 0;

    // Re-read the shared command register so bus-mastering and memory-decoding changes are preserved.
    auto   status         = Device::ReadPciConfigUInt16(pciAddress, PCI_CMD, currentCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto restoredCommand = static_cast<uint16>(currentCommand & ~PCI_CMD_IO_BIT);

    if (restoredCommand == currentCommand)
    {
        return STATUS_SUCCESS;
    }

    // Clear only I/O decoding, which is the bit owned by HAWK for this controller.
    status = Device::WritePciConfigUInt16(pciAddress, PCI_CMD, restoredCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    uint16 verifiedCommand = 0;
    // Verify that the chipset stopped decoding the controller's I/O window.
    status                 = Device::ReadPciConfigUInt16(pciAddress, PCI_CMD, verifiedCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    return (verifiedCommand & PCI_CMD_IO_BIT) == 0
         ? STATUS_SUCCESS
         : STATUS_DEVICE_CONFIGURATION_ERROR;
}

/// <summary>
/// Enables PCI I/O-space decoding when required and records whether HAWK owns that change.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="enabledByDriver">The enabled by driver used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS EnsurePciIoSpaceEnabled(uint32 pciAddress, SMBusIdentificationResult& result, bool& enabledByDriver)
{
    enabledByDriver = false;

    auto status = RefreshPciIoState(pciAddress, result);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (result.IsIOEnabled)
    {
        return STATUS_SUCCESS;
    }

    auto pciCommand = static_cast<uint16>(result.PCICommand | PCI_CMD_IO_BIT);

    // Enable the controller's I/O BAR without changing any other PCI command bits.
    status = Device::WritePciConfigUInt16(pciAddress, PCI_CMD, pciCommand);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    enabledByDriver = true;

    status = RefreshPciIoState(pciAddress, result);

    if (!NT_SUCCESS(status))
    {
        if (NT_SUCCESS(ClearPciIoSpaceEnable(pciAddress)))
        {
            enabledByDriver = false;
        }

        return status;
    }

    if (!result.IsIOEnabled)
    {
        if (NT_SUCCESS(ClearPciIoSpaceEnable(pciAddress)))
        {
            enabledByDriver = false;
        }

        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    return STATUS_SUCCESS;
}

/// <summary>
/// Enables missing host-controller configuration bits and records exactly which bits HAWK changed.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="offset">The offset used by the operation.</param>
/// <param name="mask">The mask used by the operation.</param>
/// <param name="enabledByDriver">The enabled by driver used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS EnablePciConfigBits(uint32 pciAddress, uint8 offset, uint8 mask, uint8& enabledByDriver)
{
    enabledByDriver = 0;

    if (offset == 0 || mask == 0)
    {
        return STATUS_SUCCESS;
    }

    uint8 value  = 0;

    // Read the shared host-configuration byte before computing the missing enable bits.
    auto  status = Device::ReadPciConfigUInt8(pciAddress, offset, value);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto missingBits = static_cast<uint8>(mask & ~value);

    if (missingBits == 0)
    {
        return STATUS_SUCCESS;
    }

    const auto enabledValue = static_cast<uint8>(value | missingBits);

    // Set only descriptor-required bits that were not already owned by firmware or another driver.
    status = Device::WritePciConfigUInt8(pciAddress, offset, enabledValue);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    enabledByDriver = missingBits;

    uint8 verifiedValue = 0;
    // Verify every newly owned bit before allowing access to the controller.
    status              = Device::ReadPciConfigUInt8(pciAddress, offset, verifiedValue);

    if (!NT_SUCCESS(status) || (verifiedValue & missingBits) != missingBits)
    {
        if (NT_SUCCESS(ClearPciConfigBits(pciAddress, offset, missingBits)))
        {
            enabledByDriver = 0;
        }

        return NT_SUCCESS(status) ? STATUS_DEVICE_CONFIGURATION_ERROR : status;
    }

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
NTSTATUS RestoreSMBusControllerConfiguration(uint32 pciAddress, const SMBusConfigurationOwnership& ownership)
{
    NTSTATUS status = STATUS_SUCCESS;

    if (ownership.PciIoSpaceEnabled)
    {
        status = ClearPciIoSpaceEnable(pciAddress);
    }

    if (ownership.HostConfigMask != 0)
    {
        const auto hostStatus = ClearPciConfigBits(pciAddress, ownership.HostConfigOffset, ownership.HostConfigMask);

        if (NT_SUCCESS(status) && !NT_SUCCESS(hostStatus))
        {
            status = hostStatus;
        }
    }

    return status;
}

/// <summary>
/// Normalizes a raw controller BAR by clearing descriptor-specific flags and adding its instance offset.
/// </summary>
/// <param name="rawBaseAddress">The raw base address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <returns>The value produced by apply base mask and add.</returns>
static uint16 ApplyBaseMaskAndAdd(uint16 rawBaseAddress, const SMBusHardwareDescriptor& desc)
{
    return static_cast<uint16>((rawBaseAddress & desc.BaseMask) + desc.BaseAdd);
}

/// <summary>
/// Reads one AMD FCH power-management register through fixed MMIO or legacy indexed I/O.
/// </summary>
/// <param name="pmRegister">The pm register used by the operation.</param>
/// <param name="useMmio">The use MMIO used by the operation.</param>
/// <param name="value">The value read from or written to the target.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS ReadAmdPmRegister(uint8 pmRegister, bool useMmio, uint8& value)
{
    if (useMmio)
    {
        if (pmRegister >= AMD_FCH_PM_MMIO_SIZE)
        {
            return STATUS_INVALID_PARAMETER;
        }

        HAWKHardwareAccessPacket packet = {};
        packet.Space     = HAWKHardwareAccessSpace::PhysicalMemory;
        packet.Operation = HAWKHardwareAccessOperation::Read;
        packet.Length    = sizeof(uint8);
        packet.Address   = AMD_FCH_PM_MMIO_BASE + pmRegister;

        // Read the selected FCH PM register through the physical-memory access helper.
        const auto status = Device::AccessPhysicalMemory(packet);

        if (NT_SUCCESS(status))
        {
            value = static_cast<uint8>(packet.Value);
        }

        return status;
    }

    // Select the PM register on the legacy FCH index port.
    auto status = Device::WriteIoPortUInt8(AMD_PM_INDEX_PORT, pmRegister);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    // Read the selected PM byte from the adjacent data port.
    return Device::ReadIoPortUInt8(AMD_PM_DATA_PORT, value);
}

/// <summary>
/// Reads two adjacent AMD FCH PM bytes that encode one controller base.
/// </summary>
/// <param name="lowRegister">The low register used by the operation.</param>
/// <param name="useMmio">The use MMIO used by the operation.</param>
/// <param name="low">The low used by the operation.</param>
/// <param name="high">The high used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS ReadAmdPmRegisterPair(uint8 lowRegister, bool useMmio, uint8& low, uint8& high)
{
    auto status = ReadAmdPmRegister(lowRegister, useMmio, low);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    return ReadAmdPmRegister(static_cast<uint8>(lowRegister + 1), useMmio, high);
}

/// <summary>
/// Normalizes and validates a controller I/O base, then establishes its PCI decoding state.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS FinalizeIoBase(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    result.SMBusBaseAddress = ApplyBaseMaskAndAdd(result.RawSMBusBaseAddress, desc);

    if (!IsValidSmbusIoBase(result.SMBusBaseAddress))
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    if ((desc.Flags & SMBusDescriptorFlagEnablePciIoSpace) != 0)
    {
        return EnsurePciIoSpaceEnabled(pciAddress, result, ownership.PciIoSpaceEnabled);
    }

    return RefreshPciIoState(pciAddress, result);
}

/// <summary>
/// Resolves and validates a standard SMBus I/O BAR from PCI configuration space.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyPciIoBase(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    // Enable the descriptor's host-config bits before reading and normalizing its PCI I/O BAR.
    if (desc.Descriptor.PCIBaseOffset == 0)
    {
        DRIVER_LOG_INFO("Descriptor for %s has no PCI base offset defined\n", desc.Descriptor.Name);

        return STATUS_SUCCESS;
    }

    ownership.HostConfigOffset = desc.HostConfigOffset;

    auto status = EnablePciConfigBits(
        pciAddress,
        desc.HostConfigOffset,
        desc.HostConfigEnableMask,
        ownership.HostConfigMask);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_TRACE("Failed to enable SMBus config bits for %s at PCI address 0x%08X: 0x%08X\n",
            desc.Descriptor.Name,
            pciAddress,
            status);

        return status;
    }

    uint16 rawBaseAddress = 0;

    // Read the raw controller BAR only after all descriptor-required host-enable bits are active.
    status = Device::ReadPciConfigUInt16(pciAddress, desc.Descriptor.PCIBaseOffset, rawBaseAddress);

    if (!NT_SUCCESS(status))
    {
        DRIVER_LOG_TRACE("Failed to read PCI base address at address 0x%08X: 0x%08X\n", pciAddress, status);

        return status;
    }

    result.RawSMBusBaseAddress = rawBaseAddress;

    return FinalizeIoBase(pciAddress, desc, result, ownership);
}

/// <summary>
/// Selects the generation-specific ATI SB600 or AMD SB800/FCH base discovery protocol.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyAtiSb600OrAmdSb800Base(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    // SB600 revisions use the PCI BAR, while SB800 and newer parts publish their base through FCH PM registers.
    uint8 revision = 0;

    // Read silicon revision to distinguish the PCI-BAR SB600 path from the FCH PM-register path.
    auto  status   = Device::ReadPciConfigUInt8(pciAddress, PCI_REVISION_ID, revision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (revision >= 0x40)
    {
        uint8 low  = 0;
        uint8 high = 0;

        status = ReadAmdPmRegisterPair(0x2C, false, low, high);

        if (!NT_SUCCESS(status))
        {
            return status;
        }

        if ((low & 0x01) == 0)
        {
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }

        result.RawSMBusBaseAddress = static_cast<uint16>(low | (high << 8));
        result.SMBusBaseAddress    = result.RawSMBusBaseAddress & 0xFFE0;

        if (!IsValidSmbusIoBase(result.SMBusBaseAddress))
        {
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        }

        status = RefreshPciIoState(pciAddress, result);

        if (NT_SUCCESS(status))
        {
            // SB800 and newer controllers are enabled by the PM decode register, not PCI Command.IOSpace.
            result.IsIOEnabled = true;
        }

        return status;
    }

    return IdentifyPciIoBase(pciAddress, desc, result, ownership);
}

/// <summary>
/// Validates an AMD/Hygon FCH generation and decodes its PM-register-published SMBus base.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyAmdFchPmIoBase(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    // Confirm the AMD FCH identity and revision before choosing its PM index/data or MMIO discovery path.
    UNREFERENCED_PARAMETER(ownership);

    uint16 vendorID = 0;
    uint16 deviceID = 0;
    uint8  revision = 0;

    // Read PCI identity and revision before selecting generation-specific PM register encoding.
    auto status = Device::ReadPciConfigUInt16(pciAddress, 0x00, vendorID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = Device::ReadPciConfigUInt16(pciAddress, 0x02, deviceID);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = Device::ReadPciConfigUInt8(pciAddress, PCI_REVISION_ID, revision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto usesDecodeEnable = (vendorID == PciVendorIdentifiers::AmdVendorID   && deviceID == PCI_DEVICE_AMD_HUDSON2 && revision >= 0x41)
                               || (vendorID == PciVendorIdentifiers::AmdVendorID   && deviceID == PCI_DEVICE_AMD_KERNCZ  && revision >= 0x49)
                               || (vendorID == PciVendorIdentifiers::HygonVendorID && deviceID == PCI_DEVICE_AMD_KERNCZ);

    const auto useMmio = vendorID == PciVendorIdentifiers::AmdVendorID && deviceID == PCI_DEVICE_AMD_KERNCZ && revision >= 0x51;

    const uint8 lowRegister = usesDecodeEnable ? 0x00 : 0x2C;

    uint8 low  = 0;
    uint8 high = 0;

    status = ReadAmdPmRegisterPair(lowRegister, useMmio, low, high);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    const auto enabled = usesDecodeEnable
                      ? (low & 0x10) != 0
                      : (low & 0x01) != 0;

    if (!enabled)
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    result.RawSMBusBaseAddress = usesDecodeEnable
                               ? static_cast<uint16>((low >> 4) | (high << 8))
                               : static_cast<uint16>(low | (high << 8));
    result.SMBusBaseAddress    = ApplyBaseMaskAndAdd(result.RawSMBusBaseAddress, desc);

    if (!IsValidSmbusIoBase(result.SMBusBaseAddress))
    {
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    }

    status = RefreshPciIoState(pciAddress, result);

    if (NT_SUCCESS(status))
    {
        // FCH PM decode-enable is authoritative even when PCI Command.IOSpace is clear.
        result.IsIOEnabled = true;
    }

    return status;
}

/// <inheritdoc/>
static NTSTATUS IdentifyAmdFchAuxiliaryIoBase(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    // The fixed PM window describes the chipset SMBus function at 00:14.0.
    if (pciAddress != PciBusDevFunc(0, 0x14, 0))
    {
        return STATUS_NOT_SUPPORTED;
    }

    uint8 revision = 0;
    auto  status   = Device::ReadPciConfigUInt8(pciAddress, PCI_REVISION_ID, revision);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (revision < 0x51)
    {
        return STATUS_NOT_SUPPORTED;
    }

    status = IdentifyAmdFchPmIoBase(pciAddress, desc, result, ownership);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (result.SMBusBaseAddress != PIIX4_SMBA_0 || !IsValidSmbusIoBase(PIIX4_SMBA_1))
    {
        return STATUS_NOT_SUPPORTED;
    }

    result.SMBusBaseAddress = PIIX4_SMBA_1;

    return STATUS_SUCCESS;
}

/// <summary>
/// Identifies a transport that uses PCI configuration mailboxes and therefore has no I/O base.
/// </summary>
/// <param name="pciAddress">The PCI address used by the operation.</param>
/// <param name="desc">The desc used by the operation.</param>
/// <param name="result">The result used by the operation.</param>
/// <param name="ownership">The ownership used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS IdentifyNoBase(
    uint32 pciAddress,
    const SMBusHardwareDescriptor& desc,
    SMBusIdentificationResult& result,
    SMBusConfigurationOwnership& ownership)
{
    UNREFERENCED_PARAMETER(desc);
    UNREFERENCED_PARAMETER(ownership);

    result.RawSMBusBaseAddress = 0;
    result.SMBusBaseAddress    = 0;

    return RefreshPciIoState(pciAddress, result);
}

/// <summary>
/// Constructs an Intel I801-compatible I/O-port transport from validated discovery data.
/// </summary>
/// <param name="identification">The identification used by the operation.</param>
/// <param name="smbusIndex">The SMBus index used by the operation.</param>
/// <param name="interface">The interface used by the operation.</param>
/// <returns>An NTSTATUS code that describes success or the encountered failure.</returns>
static NTSTATUS CreateI801Interface(const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface)
{
    UNREFERENCED_PARAMETER(smbusIndex);

    interface.Reset(new SMBusI801(identification.PCIAddress, identification.SMBusBaseAddress));

    return interface ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

/// <summary>
/// Creates a PIIX4-compatible transport and checks its initialization status.
/// </summary>
/// <param name="identification">The validated host information.</param>
/// <param name="auxiliary">Selects the AMD FCH auxiliary host.</param>
/// <param name="interface">Receives the initialized host interface.</param>
/// <returns>The interface initialization status.</returns>
static NTSTATUS CreatePiix4Host(const SMBusIdentificationResult& identification, bool auxiliary, KernelUniquePtr<SMBusInterface>& interface)
{
    auto piix4 = new SMBusPiix4(identification.PCIAddress, identification.SMBusBaseAddress, auxiliary);

    if (piix4 == nullptr)
    {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    const auto status = piix4->GetInitializationStatus();

    if (!NT_SUCCESS(status))
    {
        delete piix4;

        return status;
    }

    interface.Reset(piix4);

    return STATUS_SUCCESS;
}

/// <inheritdoc/>
static NTSTATUS CreatePiix4Interface(const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface)
{
    UNREFERENCED_PARAMETER(smbusIndex);

    return CreatePiix4Host(identification, false, interface);
}

/// <inheritdoc/>
static NTSTATUS CreateAmdFchAuxiliaryInterface(const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface)
{
    UNREFERENCED_PARAMETER(smbusIndex);

    return CreatePiix4Host(identification, true, interface);
}

/// <summary>
/// Creates an SMBus interface for one Skylake IMC PCI mailbox.
/// </summary>
/// <param name="identification">The identification result containing the PCI address.</param>
/// <param name="smbusIndex">The zero-based mailbox index.</param>
/// <param name="interface">Receives the allocated interface on success.</param>
/// <returns>STATUS_SUCCESS, STATUS_NOT_SUPPORTED for an unavailable optional mailbox, or STATUS_INSUFFICIENT_RESOURCES if allocation fails.</returns>
static NTSTATUS CreateSkylakeIMCInterface(const SMBusIdentificationResult& identification, uint8 smbusIndex, KernelUniquePtr<SMBusInterface>& interface)
{
    if (smbusIndex == SMBusSkylakeIMCHardware::ChannelCount - 1)
    {
        const auto registers = SMBusSkylakeIMCHardware::GetMailboxRegisters(smbusIndex);
        const auto address   = identification.PCIAddress;

        uint32 command = 0;
        uint32 status  = 0;
        uint32 data    = 0;

        // Treat failed reads or all-ones registers as an unavailable mailbox.
        // A register group that reads entirely as zero is also inconclusive.
        if (!NT_SUCCESS(Device::ReadPciConfigUInt32(address, registers.Command, command))
         || !NT_SUCCESS(Device::ReadPciConfigUInt32(address, registers.Status, status))
         || !NT_SUCCESS(Device::ReadPciConfigUInt32(address, registers.Data, data))
         || command == MAXULONG || status == MAXULONG || data == MAXULONG
         || (command | status | data) == 0)
        {
            return STATUS_NOT_SUPPORTED;
        }
    }

    interface.Reset(new SMBusSkylakeIMC(identification.PCIAddress, smbusIndex));

    return interface ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}
