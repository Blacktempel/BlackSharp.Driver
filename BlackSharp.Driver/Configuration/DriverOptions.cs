// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Integrity;

namespace BlackSharp.Driver.Configuration
{
    /// <summary>
    /// Specifies configuration used by the driver component.
    /// </summary>
    public sealed class DriverOptions
    {
        #region Properties

        /// <summary>
        /// Gets or sets the service name.
        /// </summary>
        public string ServiceName { get; internal set; } = "HAWK";

        /// <summary>
        /// Gets or sets the display name.
        /// </summary>
        public string DisplayName { get; internal set; } = "HAWK";

        /// <summary>
        /// Gets the Windows object-manager path of the HAWK control device.
        /// </summary>
        public string DevicePath { get; internal set; } = @"\\?\GLOBALROOT\Device\HAWK";

        /// <summary>
        /// Gets or sets the absolute local directory for the extracted Windows driver.
        /// </summary>
        /// <remarks>
        /// A null value selects the BlackSharp\HAWK directory under CommonApplicationData.
        /// This requires administrator privileges.
        /// </remarks>
        public string DriverExtractionDirectory { get; set; }

        /// <summary>
        /// Gets or sets the driver file name.
        /// </summary>
        public string DriverFileName { get; internal set; } = "HAWK.sys";

        /// <summary>
        /// Gets or sets the driver resource file name.
        /// </summary>
        public string DriverResourceFileName { get; internal set; } = "HAWK.sys.gz";

        /// <summary>
        /// Gets or sets an optional destination for the driver assembly's diagnostic file.
        /// </summary>
        public string LogFilePath { get; set; }

        /// <summary>
        /// Gets or sets whether disposal requests a stop of the driver service.
        /// </summary>
        public bool StopServiceOnDispose { get; set; } = true;

        /// <summary>
        /// Gets or sets whether disposal removes the extracted driver binary when the service is stopped or absent.
        /// </summary>
        public bool DeleteExtractedDriverOnDispose { get; set; } = true;

        /// <summary>
        /// Gets or sets whether disposal deletes a stopped driver service registration.
        /// </summary>
        public bool DeleteServiceOnDispose { get; set; } = true;

        /// <summary>
        /// Gets or sets the expected driver hash.
        /// </summary>
        public string ExpectedDriverHash { get; set; } = EmbeddedDriverIntegrity.ExpectedDriverHash;

        /// <summary>
        /// Gets or sets the simple file name used to extract the native Linux library into a private directory.
        /// </summary>
        /// <remarks>
        /// Absolute paths and names containing directory separators are rejected during backend initialization.
        /// </remarks>
        public string LinuxLibraryFileName { get; internal set; } = "libBlackSharp.NativeHardware.so";

        /// <summary>
        /// Gets or sets the manifest-resource name of the compressed native Linux library.
        /// </summary>
        public string LinuxLibraryResourceFileName { get; internal set; } = "libBlackSharp.NativeHardware.so.gz";

        /// <summary>
        /// Gets or sets whether the extracted native Linux library is deleted when the driver is disposed.
        /// </summary>
        public bool DeleteExtractedLinuxLibraryOnDispose { get; set; } = true;

        /// <summary>
        /// Gets or sets the expected SHA-256 hash of the extracted native Linux library.
        /// </summary>
        public string ExpectedLinuxLibraryHash { get; set; } = string.Empty;

        #endregion
    }
}
