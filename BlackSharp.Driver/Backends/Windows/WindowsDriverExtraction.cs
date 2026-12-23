// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Enums;
using BlackSharp.Core.Interop.Windows.Native;
using BlackSharp.Core.Interop.Windows.Structures;
using BlackSharp.Core.Security;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Resources;
using System.ComponentModel;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Backends.Windows
{
    /// <summary>
    /// Provides methods for extracting the embedded Windows driver to a protected local directory.
    /// </summary>
    internal static class WindowsDriverExtraction
    {
        #region Fields

        /// <summary>
        /// Names the product directory under CommonApplicationData.
        /// </summary>
        private const string ProductDirectoryName = "BlackSharp";

        /// <summary>
        /// Names the default directory for HAWK.
        /// </summary>
        private const string DriverDirectoryName = "HAWK";

        /// <summary>
        /// Grants inheritable full control to SYSTEM and administrators.
        /// Local users can read files in this directory.
        /// </summary>
        private const string DirectoryDescriptor = "O:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;;FRFX;;;BU)";

        /// <summary>
        /// Gives SYSTEM and administrators full control. Local users can read this file.
        /// </summary>
        private const string FileDescriptor = "O:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FR;;;BU)";

        /// <summary>
        /// Identifies the security descriptor format revision.
        /// </summary>
        private const uint SecurityDescriptorRevision = 1;

        /// <summary>
        /// Identifies an existing entry when directory creation fails.
        /// </summary>
        private const int AlreadyExists = 183;

        #endregion

        #region Internal

        /// <summary>
        /// Combines the driver filename with an absolute Windows directory.
        /// </summary>
        /// <param name="options">The configured extraction directory and driver filename.</param>
        /// <returns>The absolute driver file path.</returns>
        /// <exception cref="ArgumentException">The configured directory is not a drive-qualified Windows path.</exception>
        /// <exception cref="IOException">The default application data directory is unavailable.</exception>
        internal static string ResolvePath(DriverOptions options)
        {
            var directory = options.DriverExtractionDirectory;

            if (directory == null)
            {
                var commonApplicationDataDirectory = Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData);

                if (string.IsNullOrWhiteSpace(commonApplicationDataDirectory))
                {
                    throw new IOException("Windows CommonApplicationData is unavailable. Set DriverExtractionDirectory to a protected local directory.");
                }

                directory = Path.Combine(commonApplicationDataDirectory, ProductDirectoryName, DriverDirectoryName);
            }

            if (directory.Length < 3
             || directory[0] is not (>= 'A' and <= 'Z' or >= 'a' and <= 'z')
             || directory[1] != ':'
             || directory[2] is not ('\\' or '/')
             || directory.IndexOf(':', 2) >= 0)
            {
                throw new ArgumentException("DriverExtractionDirectory must be an absolute local Windows directory.",
                    nameof(DriverOptions.DriverExtractionDirectory));
            }

            return Path.Combine(Path.GetFullPath(directory), options.DriverFileName);
        }

        /// <summary>
        /// Checks whether the service names the expected local driver image.
        /// </summary>
        /// <param name="configuredPath">The image path reported by the service manager.</param>
        /// <param name="expectedPath">The absolute path selected for extraction.</param>
        /// <returns>Whether the configured path matches the expected path after removing SCM path delimiters.</returns>
        internal static bool MatchesRegisteredImagePath(string configuredPath, string expectedPath)
        {
            if (string.IsNullOrEmpty(configuredPath))
            {
                return false;
            }

            if (configuredPath.Length >= 2 && configuredPath[0] == '"' && configuredPath[configuredPath.Length - 1] == '"')
            {
                configuredPath = configuredPath.Substring(1, configuredPath.Length - 2);
            }

            const string DosDevicePrefix = @"\??\";

            if (configuredPath.StartsWith(DosDevicePrefix, StringComparison.Ordinal))
            {
                configuredPath = configuredPath.Substring(DosDevicePrefix.Length);
            }

            return string.Equals(configuredPath, expectedPath, StringComparison.Ordinal);
        }

        /// <summary>
        /// Ensures the extraction destination exists and is protected by a trusted Windows security descriptor.
        /// </summary>
        /// <param name="driverPath">The absolute extraction destination.</param>
        internal static void PrepareDestination(string driverPath)
        {
            var destination = new DirectoryInfo(Path.GetDirectoryName(driverPath));

            TrustedExecutablePath.EnsureTrustedDirectory(destination.Root.FullName, true);

            if (!destination.Exists)
            {
                CreateDirectories(destination);
            }

            TrustedExecutablePath.EnsureTrustedDirectory(destination.FullName);

            try
            {
                File.GetAttributes(driverPath);
            }
            catch (FileNotFoundException)
            {
                return;
            }

            TrustedExecutablePath.EnsureTrusted(driverPath);
        }

        /// <summary>
        /// Reuses a matching file or writes the embedded image to a new protected file.
        /// </summary>
        /// <param name="options">The driver resource selection.</param>
        /// <param name="driverPath">The previously verified extraction destination.</param>
        /// <exception cref="InvalidOperationException">The embedded driver resource is missing.</exception>
        /// <exception cref="Win32Exception">Windows could not create the protected driver file.</exception>
        internal static void Extract(DriverOptions options, string driverPath)
        {
            if (ResourceFileExtractor.ResourceFileMatchesFilePath(driverPath, options.DriverResourceFileName))
            {
                return;
            }

            using var resource = ResourceFileExtractor.GetResourceFileGZipStream(options.DriverResourceFileName);

            if (resource == null)
            {
                throw new InvalidOperationException($"Embedded driver resource '{options.DriverResourceFileName}' was not found.");
            }

            var security = CreateSecurityAttributes(FileDescriptor);

            try
            {
                File.Delete(driverPath);

                using var handle = Kernel32.CreateFileS(
                    driverPath,
                    DesiredAccess.GenericWrite,
                    FileShareMode.None,
                    ref security,
                    FileCreationDisposition.CreateNew,
                    FileFlagsAndAttributes.Hidden,
                    IntPtr.Zero);

                if (handle.IsInvalid)
                {
                    throw new Win32Exception(Marshal.GetLastWin32Error(),
                        $"Could not create the protected driver file '{driverPath}'.");
                }

                using var destination = new FileStream(handle, FileAccess.Write);

                resource.CopyTo(destination);
                destination.Flush(true);
            }
            finally
            {
                Kernel32.LocalFree(security.SecurityDescriptor);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates missing path components with a protected Windows security descriptor.
        /// </summary>
        /// <param name="destination">The final extraction directory.</param>
        private static void CreateDirectories(DirectoryInfo destination)
        {
            var missing = new Stack<string>();
            var parent  = destination;

            // Collect the missing path components up to their nearest existing ancestor.
            while (parent != null && !parent.Exists)
            {
                missing.Push(parent.FullName);
                parent = parent.Parent;
            }

            if (parent == null)
            {
                throw new DirectoryNotFoundException($"Could not locate a drive for '{destination.FullName}'.");
            }

            TrustedExecutablePath.EnsureTrustedDirectory(parent.FullName, true);

            var security = CreateSecurityAttributes(DirectoryDescriptor);

            try
            {
                // Create each missing directory from its verified parent.
                while (missing.Count != 0)
                {
                    var directory = missing.Pop();

                    if (!Kernel32.CreateDirectory(directory, ref security))
                    {
                        var error = Marshal.GetLastWin32Error();

                        if (error != AlreadyExists)
                        {
                            throw new Win32Exception(error, $"Could not create the protected driver directory '{directory}'.");
                        }
                    }

                    TrustedExecutablePath.EnsureTrustedDirectory(directory, missing.Count != 0);
                }
            }
            finally
            {
                Kernel32.LocalFree(security.SecurityDescriptor);
            }
        }

        /// <summary>
        /// Converts a Windows security descriptor into attributes for native file creation.
        /// </summary>
        /// <param name="descriptorText">The security descriptor in string form.</param>
        /// <returns>The attributes. The caller must release the descriptor with <see cref="Kernel32.LocalFree"/>.</returns>
        private static SecurityAttributes CreateSecurityAttributes(string descriptorText)
        {
            if (!AdvApi32.ConvertStringSecurityDescriptorToSecurityDescriptor(
                descriptorText, SecurityDescriptorRevision, out var descriptor, out _))
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(),
                    "Could not build the security descriptor for HAWK extraction.");
            }

            return new SecurityAttributes
            {
                Length             = (uint)Marshal.SizeOf<SecurityAttributes>(),
                SecurityDescriptor = descriptor
            };
        }

        #endregion
    }
}
