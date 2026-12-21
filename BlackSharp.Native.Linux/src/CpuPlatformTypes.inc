// SPDX-License-Identifier: MPL-2.0

constexpr std::uint32_t IoctlCpuAmdPmtConfiguration = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x03,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuAmdPmtRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x04,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuAmdSmuCommand = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x07,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelBiosMailboxRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x09,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuIntelBiosMailboxWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0A,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelDmrMailboxRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0B,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuIntelDmrMailboxWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0C,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelMchbarMailboxRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0D,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuIntelMchbarMailboxWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x0E,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelOcMailboxRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x10,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelOcMailboxWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x11,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelPciMailboxRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x12,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuIntelPciMailboxWrite = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x13,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuIntelSidebandRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x14,
    MethodBuffered,
    FileReadAccess);

constexpr std::uint32_t IoctlCpuPcctRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x16,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the Family 0Fh selector-based temperature register.
/// </summary>
constexpr std::uint32_t IoctlCpuAmdLegacyThermtripRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x17,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IoctlCpuTpmiClear = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x19,
    MethodBuffered,
    FileWriteAccess);

constexpr std::uint32_t IoctlCpuTpmiRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x1A,
    MethodBuffered,
    FileReadAccess);

/// <summary>
/// Selects the pre-Zen southbridge C2/C3 counter request.
/// </summary>
constexpr std::uint32_t IoctlCpuAmdLegacyCstateRead = ctl_code(
    HawkDeviceType,
    HawkCpuBase + 0x1C,
    MethodBuffered,
    FileReadAccess | FileWriteAccess);

constexpr std::uint32_t IntelVendorEbx = 0x756E6547;
constexpr std::uint32_t IntelVendorEdx = 0x49656E69;
constexpr std::uint32_t IntelVendorEcx = 0x6C65746E;
constexpr std::uint32_t AmdVendorEbx   = 0x68747541;
constexpr std::uint32_t AmdVendorEdx   = 0x69746E65;
constexpr std::uint32_t AmdVendorEcx   = 0x444D4163;

using PciVendorIdentifiers::AmdVendorID;
using PciVendorIdentifiers::IntelVendorID;

constexpr std::uint32_t MsrIntelOcMailbox          = 0x00000150;
constexpr std::uint32_t MsrIntelBiosMailboxCommand = 0x00000607;
constexpr std::uint32_t MsrIntelBiosMailboxData    = 0x00000608;
constexpr std::uint64_t IntelOcMailboxBusyMask     = 0x8000000000000000ull;
constexpr std::uint32_t IntelMailboxBusyMask       = 0x80000000u;

constexpr std::uint32_t DefaultTimeoutMicroseconds = 100000;
constexpr std::uint32_t MaximumTimeoutMicroseconds = 1000000;

constexpr std::uint32_t AmdPmtMailboxAddressOffset     = 0xB8;
constexpr std::uint32_t AmdPmtMailboxDataOffset        = 0xBC;
constexpr std::uint32_t AmdPmtFallbackLength           = 0x1000;
constexpr std::uint32_t AmdPmtMaximumLength            = 0x1D00;
constexpr std::uint32_t AmdPmtMaximumAttempts          = 4;
constexpr std::uint32_t AmdPmtMailboxPollCount         = 4;
constexpr std::uint32_t AmdPmtMailboxDelayMicroseconds = 10000;
constexpr std::uint32_t AmdPmtEnableDelayMicroseconds  = 20000;
constexpr std::uint32_t AmdPmtSuccessResponse          = 1;

constexpr std::uint32_t IntelSidebandCommandOffset       = 0xD0;
constexpr std::uint32_t IntelSidebandDataOffset          = 0xD4;
constexpr std::uint32_t IntelMchbarMailboxDataOffset     = 0x5DA0;
constexpr std::uint32_t IntelMchbarMailboxCommandOffset  = 0x5DA4;
constexpr std::uint32_t IntelDmrMailboxDataOffset        = 0x1A8;
constexpr std::uint32_t IntelDmrMailboxCommandOffset     = 0x1AC;
constexpr std::uint16_t IntelIceLakePcuCr1DeviceID       = 0x3459;
constexpr std::uint16_t IntelXeonPcuCr1DeviceID          = 0x3259;

constexpr std::uint32_t AcpiTableHeaderLength       = 36;
constexpr std::uint32_t PcctSubspaceOffset          = 48;
constexpr std::uint32_t DmarStructureOffset         = 48;
constexpr std::uint32_t MaximumAcpiTableLength      = 1024 * 1024;
constexpr std::uint32_t MaximumBlockReadLength      = 0x4000;
constexpr std::uint32_t MaximumPcctRegionOffset     = 0x01000000;
constexpr std::uint32_t MaximumPcctSubspaceCount    = 256;
constexpr std::uint32_t MaximumDmarDrhdCount        = 64;

constexpr std::uint32_t TpmiExtendedCapabilityStart = 0x100;
constexpr std::uint32_t TpmiExtendedCapabilityEnd   = 0x1000;
constexpr std::uint16_t TpmiExtendedCapabilityID    = 0x000B;
constexpr std::uint16_t TpmiDvsecID                 = 0x0042;
constexpr std::uint8_t  TpmiPlrEntryType            = 0x0C;
constexpr std::uint32_t TpmiEntryHeaderLength       = 6;
constexpr std::uint32_t TpmiEntryBlockOffset        = 4;
constexpr std::uint32_t TpmiControlOffset           = 0x08;
constexpr std::uint32_t TpmiValue0Offset            = 0x10;
constexpr std::uint32_t TpmiValue1Offset            = 0x18;
constexpr std::uint64_t TpmiBusyMask                = 0x8000000000000000ull;
constexpr std::uint8_t  MaximumTpmiPlrIndex         = 0x0F;

enum class CpuVendor
{
    Unknown,
    Intel,
    Amd,
};

struct CpuInfo
{
    CpuVendor     Vendor = CpuVendor::Unknown;
    std::uint32_t Family = 0;
    std::uint32_t Model  = 0;
};

#pragma pack(push, 4)
struct CpuIntelOcMailboxPacket
{
    std::uint32_t             Size;
    std::uint32_t             Version;
    CpuLogicalProcessorTarget Target;
    std::uint8_t              Command;
    std::uint8_t              Domain;
    std::uint16_t             Parameter;
    std::uint32_t             Data;
    std::uint32_t             TimeoutMicroseconds;
    std::uint8_t              CompletionCode;
    std::uint8_t              Reserved[3];
};

struct CpuIntelBiosMailboxPacket
{
    std::uint32_t             Size;
    std::uint32_t             Version;
    CpuLogicalProcessorTarget Target;
    std::uint16_t             Mailbox;
    std::uint16_t             Command;
    std::uint32_t             Data;
    std::uint32_t             TimeoutMicroseconds;
    std::uint32_t             Status;
};

struct CpuIntelSidebandPacket
{
    std::uint32_t             Size;
    std::uint32_t             Version;
    CpuLogicalProcessorTarget Target;
    std::uint16_t             Segment;
    std::uint8_t              Bus;
    std::uint8_t              Device;
    std::uint8_t              Function;
    std::uint8_t              Port;
    std::uint16_t             Register;
    std::uint8_t              Length;
    CpuRegisterOperation      Operation;
    std::uint16_t             Reserved;
    std::uint32_t             Value;
};

struct CpuAmdSmuPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint32_t HostBridgeIndex;
    std::uint32_t MessageRegister;
    std::uint32_t ResponseRegister;
    std::uint32_t ArgumentRegister;
    std::uint32_t Message;
    std::uint32_t ArgumentCount;
    std::uint32_t ResultCount;
    std::uint32_t TimeoutMicroseconds;
    std::uint32_t Arguments[AmdSmuCommandPolicy::AmdSmuMailboxArgumentRegisterCount];
    std::uint32_t Response;
};

struct CpuAmdPmtReadPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint8_t  Bus;
    std::uint8_t  Device;
    std::uint8_t  Function;
    std::uint8_t  Reserved;
    std::uint32_t MessageRegister;
    std::uint32_t ResponseRegister;
    std::uint32_t ArgumentRegisters[6];
    std::uint32_t EnableMessage;
    std::uint32_t VersionMessage;
    std::uint32_t TransferMessage;
    std::uint32_t TransferArgument;
    std::uint32_t SetMessage;
    std::uint32_t SetArgument;
    std::uint32_t AddressMessage;
    std::uint32_t AddressArgument;
    std::uint32_t TableLength;
    std::uint32_t RetryCount;
    std::uint32_t TableVersion;
    std::uint64_t PhysicalAddress;
    std::uint32_t Response;
    std::uint32_t BytesReturned;
};

struct CpuAmdPmtConfigurationPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint32_t HostBridgeIndex;
    std::uint16_t VendorID;
    std::uint16_t DeviceID;
    std::uint8_t  Bus;
    std::uint8_t  Device;
    std::uint8_t  Function;
    std::uint8_t  Reserved;
    std::uint32_t MessageRegister;
    std::uint32_t ResponseRegister;
    std::uint32_t ArgumentRegisters[6];
};

struct CpuPcctReadPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint32_t SubspaceIndex;
    std::uint32_t RegionOffset;
    std::uint32_t Length;
    std::uint32_t BytesReturned;
};

struct CpuTpmiPlrPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint16_t Segment;
    std::uint8_t  Bus;
    std::uint8_t  Device;
    std::uint8_t  Function;
    std::uint8_t  PlrIndex;
    std::uint16_t Reserved;
    std::uint32_t TimeoutMicroseconds;
    std::uint64_t Value0;
    std::uint64_t Value1;
};

struct CpuIntelMchbarMailboxPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint16_t Segment;
    std::uint8_t  Bus;
    std::uint8_t  Device;
    std::uint8_t  Function;
    std::uint8_t  BarRegister;
    std::uint16_t Mailbox;
    std::uint32_t Command;
    std::uint32_t Data;
    std::uint32_t TimeoutMicroseconds;
    std::uint32_t Status;
};

struct CpuIntelPciMailboxPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint16_t Segment;
    std::uint8_t  Bus;
    std::uint8_t  Device;
    std::uint8_t  Function;
    std::uint8_t  Reserved;
    std::uint16_t DataOffset;
    std::uint16_t CommandOffset;
    std::uint16_t Mailbox;
    std::uint16_t Reserved2;
    std::uint32_t Command;
    std::uint32_t Data;
    std::uint32_t TimeoutMicroseconds;
    std::uint32_t Status;
};

struct CpuIntelDmrMailboxPacket
{
    std::uint32_t Size;
    std::uint32_t Version;
    std::uint32_t DrhdIndex;
    std::uint16_t Mailbox;
    std::uint16_t Reserved;
    std::uint32_t Command;
    std::uint32_t Data;
    std::uint32_t TimeoutMicroseconds;
    std::uint32_t Status;
};
#pragma pack(pop)

static_assert(sizeof(CpuIntelOcMailboxPacket) == 28);
static_assert(sizeof(CpuIntelBiosMailboxPacket) == 28);
static_assert(sizeof(CpuIntelSidebandPacket) == 28);
static_assert(sizeof(CpuAmdSmuPacket) == 68);
static_assert(sizeof(CpuAmdPmtReadPacket) == 104);
static_assert(offsetof(CpuAmdPmtReadPacket, TableLength) == 76);
static_assert(offsetof(CpuAmdPmtReadPacket, PhysicalAddress) == 88);
static_assert(offsetof(CpuAmdPmtReadPacket, BytesReturned) == 100);
static_assert(sizeof(CpuAmdPmtConfigurationPacket) == 52);
static_assert(offsetof(CpuAmdPmtConfigurationPacket, VendorID) == 12);
static_assert(offsetof(CpuAmdPmtConfigurationPacket, Bus) == 16);
static_assert(offsetof(CpuAmdPmtConfigurationPacket, MessageRegister) == 20);
static_assert(offsetof(CpuAmdPmtConfigurationPacket, ArgumentRegisters) == 28);
static_assert(sizeof(CpuPcctReadPacket) == 24);
static_assert(sizeof(CpuTpmiPlrPacket) == 36);
static_assert(sizeof(CpuIntelMchbarMailboxPacket) == 32);
static_assert(sizeof(CpuIntelPciMailboxPacket) == 40);
static_assert(sizeof(CpuIntelDmrMailboxPacket) == 32);

struct AmdPmtVersionLength
{
    std::uint32_t Version;
    std::uint32_t Length;
};

constexpr AmdPmtVersionLength AmdPmtVersionLengths[] =
{
    { 0x00621202, 0x0994 },
    { 0x00621102, 0x0724 },
    { 0x00620205, 0x0994 },
    { 0x00620105, 0x077C },
    { 0x005D0008, 0x0D40 },
    { 0x005C0303, 0x0E00 },
    { 0x005C0402, 0x0974 },
    { 0x00540004, 0x08BC },
    { 0x00540005, 0x08E0 },
    { 0x00540104, 0x06BC },
    { 0x00540105, 0x06BC },
    { 0x004C0006, 0x0B00 },
    { 0x004C0007, 0x0B00 },
    { 0x004C0009, 0x0B00 },
    { 0x00470004, 0x1D00 },
    { 0x00450005, 0x0700 },
    { 0x00400005, 0x06C0 },
    { 0x00380005, 0x1AB0 },
    { 0x00380505, 0x1000 },
    { 0x00380804, 0x08A4 },
    { 0x00380805, 0x08F0 },
    { 0x00380904, 0x05A4 },
    { 0x00380905, 0x05D0 },
    { 0x00370005, 0x08C8 },
    { 0x00370004, 0x08AC },
    { 0x00370002, 0x088C },
    { 0x00370001, 0x0884 },
    { 0x00370000, 0x0794 },
    { 0x002D0008, 0x1AB0 },
    { 0x002D0208, 0x1000 },
    { 0x00240002, 0x1A00 },
    { 0x00240003, 0x1A00 },
    { 0x00240502, 0x1000 },
    { 0x00240503, 0x1000 },
    { 0x00240802, 0x07E0 },
    { 0x00240803, 0x07E4 },
    { 0x00240902, 0x0514 },
    { 0x00240903, 0x0518 },
    { 0x001E0004, 0x0608 },
    { 0x002B0000, 0x0400 },
    { 0x00190001, 0x0400 },
};

struct AmdPmtMailboxConfiguration
{
    std::uint16_t DeviceID;
    std::uint32_t MessageRegister;
    std::uint32_t ResponseRegister;
    std::uint32_t ArgumentRegisters[6];
};

constexpr AmdPmtMailboxConfiguration AmdPmtMailboxConfigurations[] =
{
    { 0x1450, 0x03B1051C, 0x03B10568, { 0x03B10590, 0x03B10594, 0x03B10598, 0x03B1059C, 0x03B105A0, 0x03B105A4 } },
    { AmdSmuCommandPolicy::MatisseVermeerHostBridgeDeviceID,
      AmdSmuCommandPolicy::RsmuMessageRegister,
      AmdSmuCommandPolicy::RsmuResponseRegister,
      { AmdSmuCommandPolicy::RsmuArgumentRegister, 0x03B10A44, 0x03B10A48, 0x03B10A4C, 0x03B10A50, 0x03B10A54 } },
    { 0x14A4, 0x03B10524, 0x03B10570, { 0x03B10A40, 0x03B10A44, 0x03B10A48, 0x03B10A4C, 0x03B10A50, 0x03B10A54 } },
    { 0x14D8, 0x03B10524, 0x03B10570, { 0x03B10A40, 0x03B10A44, 0x03B10A48, 0x03B10A4C, 0x03B10A50, 0x03B10A54 } },
    { 0x14B5, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x14E8, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x1507, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x15D0, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x15F8, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x1630, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
    { 0x1645, 0x03B10A20, 0x03B10A80, { 0x03B10A88, 0x03B10A8C, 0x03B10A90, 0x03B10A94, 0x03B10A98, 0x03B10A9C } },
};

constexpr AmdSmuCommandPolicy::MailboxRegisterSet AmdSmuMailboxRegisterSets[] =
{
    AmdSmuCommandPolicy::EarlyDesktopMailbox,
    AmdSmuCommandPolicy::RsmuMailbox,
    AmdSmuCommandPolicy::EarlyApuMailbox,
};
