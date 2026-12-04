// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Backends.Linux
{
    /// <summary>
    /// Provides system calls for the Linux ChromeOS EC device.
    /// </summary>
    internal interface ILinuxChromeOsEcSystemCalls
    {
        /// <summary>
        /// Opens the ChromeOS EC character device for reading.
        /// </summary>
        /// <returns>The file descriptor, or a negative value on failure.</returns>
        int Open();

        /// <summary>
        /// Executes one ChromeOS EC ioctl with a mutable packet.
        /// </summary>
        /// <param name="descriptor">The open file descriptor.</param>
        /// <param name="request">The encoded ioctl number.</param>
        /// <param name="packet">The request and response bytes.</param>
        /// <returns>The number of bytes read, or a negative value on failure.</returns>
        int Ioctl(int descriptor, UIntPtr request, byte[] packet);

        /// <summary>
        /// Closes the ChromeOS EC file descriptor.
        /// </summary>
        /// <param name="descriptor">The open file descriptor.</param>
        void Close(int descriptor);
    }
}
