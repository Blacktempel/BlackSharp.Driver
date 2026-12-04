// SPDX-License-Identifier: MPL-2.0

using System.Globalization;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Models
{
    /// <summary>
    /// Describes a failed hardware I/O control request.
    /// </summary>
    public readonly struct DriverIoctlFailure
    {
        #region Constructor

        /// <summary>
        /// Initializes a failed I/O control request.
        /// </summary>
        /// <param name="controlCode">The I/O control code for the request.</param>
        /// <param name="nativeErrorCode">The Win32 error or Linux errno returned by the transport.</param>
        /// <param name="inputBufferSize">The number of input bytes supplied.</param>
        /// <param name="outputBufferSize">The number of output bytes requested.</param>
        /// <param name="bytesReturned">The number of output bytes actually returned.</param>
        /// <param name="isInvalidResponse">Whether the transport succeeded but returned an invalid response.</param>
        /// <param name="deviceStatusCode">An optional status code returned by the device or firmware.</param>
        public DriverIoctlFailure(
            uint controlCode,
            int nativeErrorCode,
            uint inputBufferSize,
            uint outputBufferSize,
            uint bytesReturned,
            bool isInvalidResponse = false,
            int? deviceStatusCode = null)
        {
            ControlCode          = controlCode;
            NativeErrorCode      = nativeErrorCode;
            NativeErrorDomain    = PlatformOperatingSystem.IsWindows() ? "Win32" : "errno";
            InputBufferSize      = inputBufferSize;
            OutputBufferSize     = outputBufferSize;
            BytesReturned        = bytesReturned;
            IsInvalidResponse    = isInvalidResponse;
            IsAccessMutexTimeout = false;
            DeviceStatusCode     = deviceStatusCode;
        }

        /// <summary>
        /// Records a timeout during access mutex acquisition.
        /// </summary>
        /// <param name="controlCode">The I/O control code for the blocked request.</param>
        /// <param name="nativeErrorCode">The platform's timeout code.</param>
        private DriverIoctlFailure(uint controlCode, int nativeErrorCode)
            : this(controlCode, nativeErrorCode, 0, 0, 0)
        {
            IsAccessMutexTimeout = true;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the I/O control code.
        /// </summary>
        public uint ControlCode { get; }

        /// <summary>
        /// Gets the native Win32 error or Linux errno, or zero for an invalid response.
        /// </summary>
        public int NativeErrorCode { get; }

        /// <summary>
        /// Gets the native error family used by the current operating system.
        /// </summary>
        public string NativeErrorDomain { get; }

        /// <summary>
        /// Gets the size of the input buffer in bytes.
        /// </summary>
        public uint InputBufferSize { get; }

        /// <summary>
        /// Gets the requested output buffer size.
        /// </summary>
        public uint OutputBufferSize { get; }

        /// <summary>
        /// Gets the number of output bytes returned.
        /// </summary>
        public uint BytesReturned { get; }

        /// <summary>
        /// Gets whether a successful transport returned an invalid response.
        /// </summary>
        public bool IsInvalidResponse { get; }

        /// <summary>
        /// Gets whether the access mutex timed out before the request was sent.
        /// </summary>
        public bool IsAccessMutexTimeout { get; }

        /// <summary>
        /// Gets a status code returned by the device or firmware, when available.
        /// </summary>
        public int? DeviceStatusCode { get; }

        #endregion

        #region Public

        /// <summary>
        /// Formats diagnostic control metadata for the failed request.
        /// </summary>
        /// <returns>A diagnostic description of the failed request.</returns>
        public override string ToString()
        {
            var reason = IsInvalidResponse ? "InvalidResponse" : "NativeError";

            return string.Format(
                CultureInfo.InvariantCulture,
                "Reason={0} ControlCode=0x{1:X8} ErrorDomain={2} NativeErrorCode={3} InputBytes={4} OutputBytes={5} BytesReturned={6} DeviceStatusCode={7}",
                reason,
                ControlCode,
                NativeErrorDomain,
                NativeErrorCode,
                InputBufferSize,
                OutputBufferSize,
                BytesReturned,
                DeviceStatusCode?.ToString(CultureInfo.InvariantCulture) ?? "(none)");
        }

        #endregion

        #region Internal

        /// <summary>
        /// Creates a failure for an expired access mutex wait.
        /// </summary>
        /// <param name="controlCode">The I/O control code for the blocked request.</param>
        /// <param name="nativeErrorCode">The platform's timeout code.</param>
        /// <returns>The timeout failure for the request.</returns>
        internal static DriverIoctlFailure FromAccessMutexTimeout(uint controlCode, int nativeErrorCode)
        {
            return new DriverIoctlFailure(controlCode, nativeErrorCode);
        }

        #endregion
    }
}
