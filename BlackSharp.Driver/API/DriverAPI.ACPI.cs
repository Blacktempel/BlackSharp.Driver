// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Interop;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;
using IoControlAccess = BlackSharp.Core.Interop.Windows.Enums.IoControlAccess;
using IoControlMethod = BlackSharp.Core.Interop.Windows.Enums.IoControlMethod;
using Kernel32        = BlackSharp.Core.Interop.Windows.Native.Kernel32;

namespace BlackSharp.Driver.API
{
    /// <summary>
    /// Provides ACPI thermal-zone operations.
    /// </summary>
    public static partial class DriverAPI
    {
        #region Fields

        /// <summary>
        /// Limits the UTF-16 device path passed to the native driver.
        /// </summary>
        private const int MaximumThermalZonePathLength = 511;

        /// <summary>
        /// Identifies the ACPI thermal-zone device interface.
        /// </summary>
        private const string ThermalZoneInterfaceSuffix = "#{4afa3d51-74a7-11d0-be5e-00a0c9062857}";

        /// <summary>
        /// Identifies the read-only HAWK ACPI thermal-zone request.
        /// </summary>
        private static readonly uint IOCTL_ACPI_THERMAL_TEMPERATURE_READ = Kernel32.CtlCode(
            InteropConstants.HAWK_DEVICE_TYPE,
            InteropConstants.HAWK_IOCTL_ACPI_THERMAL_BASE,
            IoControlMethod.Buffered,
            IoControlAccess.Read);

        #endregion

        #region Public

        /// <summary>
        /// Reads the temperature of an ACPI thermal zone.
        /// </summary>
        /// <param name="backend">The open native backend.</param>
        /// <param name="devicePath">The thermal-zone device interface path.</param>
        /// <param name="decikelvin">Receives the temperature in tenths of a kelvin.</param>
        /// <param name="failure">Receives the failure for this request.</param>
        /// <returns>Whether a complete temperature was received.</returns>
        public static bool TryReadAcpiThermalZoneTemperature(
            NativeHardwareBackend backend,
            string devicePath,
            out uint decikelvin,
            out DriverIoctlFailure? failure)
        {
            decikelvin = 0;
            failure    = null;

            if (backend == null
             || string.IsNullOrWhiteSpace(devicePath)
             || devicePath.Length > MaximumThermalZonePathLength
             || devicePath.IndexOf('\0') >= 0
             || !devicePath.StartsWith(@"\\?\", StringComparison.Ordinal)
             || !devicePath.EndsWith(ThermalZoneInterfaceSuffix, StringComparison.OrdinalIgnoreCase))
            {
                return false;
            }

            var input  = IntPtr.Zero;
            var output = IntPtr.Zero;

            try
            {
                input  = Marshal.StringToHGlobalUni(devicePath);
                output = Marshal.AllocHGlobal(sizeof(uint));

                Marshal.WriteInt32(output, 0);

                var succeeded = backend.TryControlObserved(
                    IOCTL_ACPI_THERMAL_TEMPERATURE_READ,
                    input,
                    (uint)((devicePath.Length + 1) * sizeof(char)),
                    output,
                    sizeof(uint),
                    out var bytesReturned,
                    out _,
                    out failure);

                if (succeeded && bytesReturned != sizeof(uint))
                {
                    failure = backend.ReportInvalidIoctlResponse(
                        IOCTL_ACPI_THERMAL_TEMPERATURE_READ,
                        (uint)((devicePath.Length + 1) * sizeof(char)),
                        sizeof(uint),
                        bytesReturned);
                }

                if (!succeeded || bytesReturned != sizeof(uint))
                {
                    return false;
                }

                decikelvin = unchecked((uint)Marshal.ReadInt32(output));

                return true;
            }
            finally
            {
                if (output != IntPtr.Zero)
                {
                    Marshal.FreeHGlobal(output);
                }

                if (input != IntPtr.Zero)
                {
                    Marshal.FreeHGlobal(input);
                }
            }
        }

        #endregion
    }
}
