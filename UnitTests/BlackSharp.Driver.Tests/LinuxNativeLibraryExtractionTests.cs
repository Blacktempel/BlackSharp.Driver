// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Resources;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;
using SecureTemporaryDirectory = BlackSharp.Core.IO.SecureTemporaryDirectory;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Checks that native payload extraction never trusts a caller-controlled destination.
    /// </summary>
    [TestClass]
    public sealed class LinuxNativeLibraryExtractionTests
    {
        #region Public

        /// <summary>
        /// Verifies that each extraction uses an independent private directory outside the working directory.
        /// </summary>
        [TestMethod]
        public void ExtractionUsesIndependentPrivateDirectories()
        {
            // Arrange
            var sourceOptions = CreateOptions();

            sourceOptions.LinuxLibraryFileName = "native-library.so";

            string first  = null;
            string second = null;

            try
            {
                // Act
                first  = LinuxNativeHardwareBackend.ExtractLibraryToPrivateDirectory(sourceOptions);
                second = LinuxNativeHardwareBackend.ExtractLibraryToPrivateDirectory(sourceOptions);

                // Assert
                Assert.IsNotNull(first);
                Assert.IsNotNull(second);

                Assert.AreNotEqual(Path.GetFullPath(sourceOptions.LinuxLibraryFileName), first);
                Assert.AreNotEqual(Path.GetDirectoryName(first), Path.GetDirectoryName(second));
                Assert.AreEqual("native-library.so", Path.GetFileName(first));

                Assert.IsTrue(ResourceFileExtractor.ResourceFileMatchesFilePath(
                    first,
                    sourceOptions.LinuxLibraryResourceFileName));
                Assert.IsTrue(ResourceFileExtractor.ResourceFileMatchesFilePath(
                    second,
                    sourceOptions.LinuxLibraryResourceFileName));

#if NET8_0_OR_GREATER
                if (PlatformOperatingSystem.IsLinux())
                {
                    Assert.AreEqual(
                        UnixFileMode.UserRead | UnixFileMode.UserWrite | UnixFileMode.UserExecute,
                        File.GetUnixFileMode(Path.GetDirectoryName(first)));
                }
#endif
            }
            finally
            {
                // Cleanup
                DeleteExtracted(first);
                DeleteExtracted(second);
            }
        }

        /// <summary>
        /// Verifies that an absolute caller path is rejected.
        /// </summary>
        [TestMethod]
        public void ExtractionRejectsAbsolutePathsWithoutChangingCallerFiles()
        {
            // Arrange
            var callerDirectory = SecureTemporaryDirectory.Create("BlackSharp.Driver.Test-");
            var callerPath      = Path.Combine(callerDirectory, "native-library.so");

            try
            {
                File.WriteAllText(callerPath, "untrusted caller file");

                var options = new DriverOptions
                {
                    LinuxLibraryFileName = callerPath,
                };

                // Act and assert
                Assert.ThrowsExactly<ArgumentException>(
                    () => LinuxNativeHardwareBackend.ExtractLibraryToPrivateDirectory(options));

                // Assert
                Assert.AreEqual("untrusted caller file", File.ReadAllText(callerPath));
            }
            finally
            {
                // Cleanup
                File.Delete(callerPath);
                Directory.Delete(callerDirectory);
            }
        }

        /// <summary>
        /// Verifies that extraction requires a simple, nonempty file name.
        /// </summary>
        /// <param name="fileName">The invalid library name that must be rejected before reserving a directory.</param>
        [TestMethod]
        [DataRow(null)]
        [DataRow("")]
        [DataRow(" ")]
        [DataRow(".")]
        [DataRow("..")]
        [DataRow("../outside.so")]
        [DataRow("folder/native.so")]
        [DataRow(@"folder\native.so")]
        public void ExtractionRejectsInvalidLibraryNames(string fileName)
        {
            // Arrange
            var options = new DriverOptions
            {
                LinuxLibraryFileName = fileName,
            };

            // Act and assert
            Assert.ThrowsExactly<ArgumentException>(
                () => LinuxNativeHardwareBackend.ExtractLibraryToPrivateDirectory(options));
        }

        /// <summary>
        /// Verifies that extraction refuses a payload that does not match the caller's expected hash.
        /// </summary>
        [TestMethod]
        public void ExtractionRejectsAnExpectedHashMismatch()
        {
            // Arrange
            var options = CreateOptions();

            options.ExpectedLinuxLibraryHash = new string('0', 128);

            // Act and assert
            Assert.ThrowsExactly<InvalidOperationException>(
                () => LinuxNativeHardwareBackend.ExtractLibraryToPrivateDirectory(options));
        }

        #endregion

        #region Private

        /// <summary>
        /// Selects an embedded native payload that can be extracted.
        /// </summary>
        /// <returns>Options referring to a payload available on the current test platform.</returns>
        private static DriverOptions CreateOptions()
        {
            var options = new DriverOptions();

            // Windows CI can exercise extraction with the bundled driver bytes.
            if (PlatformOperatingSystem.IsWindows())
            {
                options.LinuxLibraryResourceFileName = options.DriverResourceFileName;
            }

            using var resource = ResourceFileExtractor.GetResourceFileGZipStream(options.LinuxLibraryResourceFileName);

            if (resource == null)
            {
                Assert.Inconclusive("This managed-only build does not contain a native test payload.");
            }

            return options;
        }

        /// <summary>
        /// Removes one extracted test payload and its empty private parent directory.
        /// </summary>
        /// <param name="path">The extracted payload path, or an empty value when extraction did not complete.</param>
        private static void DeleteExtracted(string path)
        {
            if (string.IsNullOrWhiteSpace(path))
            {
                return;
            }

            File.SetAttributes(path, FileAttributes.Normal);
            File.Delete(path);

            Directory.Delete(Path.GetDirectoryName(path));
        }

        #endregion
    }
}
