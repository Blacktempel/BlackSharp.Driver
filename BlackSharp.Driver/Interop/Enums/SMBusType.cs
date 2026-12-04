// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Interop.Enums
{
    /// <summary>
    /// Defines the supported SMBus type values.
    /// </summary>
    public enum SMBusType : ushort
    {
        /// <summary>
        /// Indicates that the SMBus type value could not be determined.
        /// </summary>
        Unknown = 0,

        /// <summary>
        /// Identifies the unsupported SMBus type option.
        /// </summary>
        Unsupported = 1,

        /// <summary>
        /// Identifies the I 801 start SMBus type option.
        /// </summary>
        I801_Start = 10,

        /// <summary>
        /// Identifies the I 801 any SMBus type option.
        /// </summary>
        I801_Any = 11,

        /// <summary>
        /// Identifies an unverified controller accessed through the I801 register layout.
        /// </summary>
        I801_Experimental = 998,

        /// <summary>
        /// Identifies the I 801 end SMBus type option.
        /// </summary>
        I801_End = 999,

        /// <summary>
        /// Identifies the first PIIX4-compatible SMBus controller type.
        /// </summary>
        Piix4_Start = 1000,

        /// <summary>
        /// Matches any PIIX4-compatible SMBus controller type.
        /// </summary>
        Piix4_Any = 1001,

        /// <summary>
        /// Identifies an unverified controller accessed through the legacy PIIX4 register layout.
        /// </summary>
        Piix4_Experimental = 1998,

        /// <summary>
        /// Identifies the final PIIX4-compatible SMBus controller type.
        /// </summary>
        Piix4_End = 1999,

        /// <summary>
        /// Identifies the skylake IMC SMBus type option.
        /// </summary>
        SkylakeIMC = 2000,

        /// <summary>
        /// Identifies the Nuvoton NCT67 SMBus type option.
        /// </summary>
        NuvotonNct679x = 3000,
    }
}
