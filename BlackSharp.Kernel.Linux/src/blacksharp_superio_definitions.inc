// SPDX-License-Identifier: MPL-2.0 OR GPL-2.0-only

/** Identifies the ACPI EC command that takes an address byte and returns a value byte. */
#define BLACKSHARP_ACPI_EC_READ_COMMAND 0x80

/** Super I/O configuration register used to select a logical device. */
#define SIO_LDN_SELECT 0x07

/** Logical-device activation register. */
#define SIO_LDN_ACTIVATE 0x30

/** First configuration register containing a logical device's runtime base. */
#define SIO_RUNTIME_BASE 0x60

/** Standard offset from a runtime index port to its data port. */
#define SIO_RUNTIME_DATA_OFFSET 5

/** Configuration-mode exit key used by supported Super I/O families. */
#define SIO_EXIT 0xAA

/** Nuvoton configuration register containing the high device-ID byte. */
#define NUVOTON_DEVICE_ID_HIGH 0x20

/** Nuvoton configuration register containing the low device-ID byte. */
#define NUVOTON_DEVICE_ID_LOW 0x21

/** Nuvoton configuration register containing the high revision byte. */
#define NUVOTON_REVISION_HIGH 0xF0

/** Nuvoton configuration register containing the low revision byte. */
#define NUVOTON_REVISION_LOW 0xF1

/** Nuvoton subtype register used to distinguish compatible variants. */
#define NUVOTON_SUBTYPE 0xEC

/** Nuvoton logical device number for the hardware monitor. */
#define NUVOTON_HWM_LDN 0x0B

/** Nuvoton runtime bank-select register. */
#define NUVOTON_BANK_SELECT 0x4E

/** Nuvoton eSPI semaphore value indicating that firmware released access. */
#define NUVOTON_ESIO_RELEASED 0xFF

/** Exact device ID of the NCT6686A alternate runtime layout. */
#define NUVOTON_NCT6686A 0xD441

/** Exact device ID of the NCT6701D hardware monitor. */
#define NUVOTON_NCT6701D 0xD806

/** ITE configuration register containing the chip revision. */
#define ITE_REVISION 0x22

/** ITE logical device number for the hardware monitor. */
#define ITE_HWM_LDN 0x04

/** Fintek vendor signature expected in the identification register. */
#define FINTEK_VENDOR_ID 0x1934

/** Fintek configuration register containing the vendor signature. */
#define FINTEK_VENDOR_ID_REGISTER 0x23

/** Exact device ID of the F71858 alternate logical-device layout. */
#define FINTEK_F71858 0x0507

/** Synthetic raw identifier assigned to the kernel ACPI EC transport. */
#define ACPI_EC_RAW_ID 0x41435049U

/** ACPI EC register selecting the bank for addresses beyond the first 256 bytes. */
#define ACPI_EC_BANK_SELECT 0xFF

/** Intel PCI vendor identifier. */
#define INTEL_VENDOR_ID 0x8086

/** AMD PCI vendor identifier. */
#define AMD_VENDOR_ID 0x1022

/** Intel LPC/eSPI PCI device number used by supported controller windows. */
#define INTEL_LPC_DEVICE 31

/** AMD LPC PCI device number used by supported controller windows. */
#define AMD_LPC_DEVICE 20

/** AMD LPC PCI function number used by supported controller windows. */
#define AMD_LPC_FUNCTION 3

/** Intel PCI configuration offset containing the primary EC BAR. */
#define INTEL_EC_BAR_OFFSET 0xA8

/** Intel PCI configuration offset containing the firmware EC BAR. */
#define INTEL_FIRMWARE_BAR_OFFSET 0x98

/** Intel PCI configuration offset containing the CS1/GIR1 window. */
#define INTEL_CS1_GIR1_OFFSET 0xAC

/** Maximum Intel embedded-controller MMIO window length accepted by the module. */
#define INTEL_MMIO_LENGTH 0x10000U

/** AMD PCI configuration offset containing EC enable state. */
#define AMD_EC_CONTROL_OFFSET 0x48

/** AMD PCI configuration offset containing the low EC range word. */
#define AMD_EC_BASE_LOW_OFFSET 0x60

/** AMD PCI configuration offset containing the high EC range word. */
#define AMD_EC_BASE_HIGH_OFFSET 0x62

/** AMD control bit that enables the embedded-controller MMIO range. */
#define AMD_EC_ENABLE BIT(5)

/** Candidate Super I/O configuration index ports, ordered by preferred probe sequence. */
static const u16 s_configurationPorts[] =
{
    0x4E,
    0x2E,
    0x3F0,
    0x370,
};

/** High device-ID bytes accepted as Nuvoton/Winbond-family controllers. */
static const u8 s_nuvotonChipHighBytes[] =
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

/** Exact Fintek device IDs supported by the register-layout resolver. */
static const u16 s_fintekChipIDs[] =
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

/** Exact ITE device IDs outside the otherwise accepted numeric device-family ranges. */
static const u16 s_knownIteChipIDs[] =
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

/** Legacy ITE-compatible IDs that appear while probing Nuvoton configuration space. */
static const u16 s_nuvotonIteIDs[] =
{
    0x0708,
    0x0710,
    0x0711,
    0x0890,
};

/** Nuvoton IDs whose configuration lock may be disabled by the supported access path. */
static const u16 s_nuvotonLockIDs[] =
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
    NUVOTON_NCT6701D,
};

/** Nuvoton high-byte families whose runtime base is stored in an alternate register pair. */
static const u8 s_nuvotonAlternateBaseIDs[] =
{
    0xC8,
    0xC9,
    0xD3,
    0xD8,
};

/** National Semiconductor device IDs recognized by the detector. */
static const u8 s_nationalDeviceIDs[] =
{
    0x1C,
    0x85,
    0xA5,
    0xC0,
    0xCF,
    0xD0,
    0xDF,
    0xE0,
    0xE1,
    0xE2,
    0xE4,
    0xE5,
    0xE8,
    0xE9,
    0xEA,
    0xEC,
    0xEE,
    0xF0,
    0xF2,
    0xF3,
    0xF4,
};

/** SMSC device IDs recognized by the detector. */
static const u8 s_smscDeviceIDs[] =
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
};

/** SMSC IDs whose fan registers use the direct runtime layout. */
static const u8 s_smscDirectFanIDs[] =
{
    0x51,
    0x59,
    0x5C,
    0x5F,
    0x60,
    0x6B,
};

/** SMSC IDs using the direct B397-compatible runtime layout. */
static const u8 s_smscDirectB397IDs[] =
{
    0x6F,
    0x81,
    0x85,
    0x8C,
};

/** Serializes detection, snapshot replacement and every transaction using s_chips. */
static DEFINE_MUTEX(s_superIoMutex);

/** Kernel-owned array containing the most recently detected controller descriptions. */
static struct blacksharp_mainboard_chip_info s_chips[BLACKSHARP_HW_MAX_CHIPS];

/** Number of valid controller descriptions currently stored in s_chips. */
static u32 s_chipCount;

/** Suppresses automatic runtime activation while registration reproduces transport metadata under s_superIoMutex. */
static bool s_readOnlyProbe;

/** Controls whether allowlisted runtime and embedded-controller writes are accepted. */
static bool s_allowWrites = true;
module_param_named(allow_writes, s_allowWrites, bool, 0600);
MODULE_PARM_DESC(allow_writes, "Allow runtime Super I/O and ACPI EC writes (default: true)");

/** Controls whether detection may enable exact allowlisted runtime decoding. */
static bool s_initializeHardware = true;
module_param_named(initialize_hardware, s_initializeHardware, bool, 0600);
MODULE_PARM_DESC(
    initialize_hardware,
    "Enable exact allowlisted Super I/O runtime decoding during detection (default: true)");
