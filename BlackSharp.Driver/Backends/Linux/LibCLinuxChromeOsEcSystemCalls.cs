// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Linux.Native;
using System.Diagnostics.CodeAnalysis;

namespace BlackSharp.Driver.Backends.Linux
{
    /// <summary>
    /// Calls the Linux cros_ec character device through the C library.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal sealed class LibCLinuxChromeOsEcSystemCalls : ILinuxChromeOsEcSystemCalls
    {
        #region Fields

        /// <summary>
        /// Identifies the primary ChromeOS EC character device.
        /// </summary>
        private const string DevicePath = "/dev/cros_ec";

        #endregion

        #region Public

        /// <inheritdoc/>
        public int Open()
        {
            return LibC.open(DevicePath, LibC.O_RDONLY | LibC.O_CLOEXEC);
        }

        /// <inheritdoc/>
        public int Ioctl(int descriptor, UIntPtr request, byte[] packet)
        {
            return LibC.ioctl(descriptor, request, packet);
        }

        /// <inheritdoc/>
        public void Close(int descriptor)
        {
            LibC.close(descriptor);
        }

        #endregion
    }
}
