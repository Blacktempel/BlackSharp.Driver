// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Windows;
using BlackSharp.Driver.Configuration;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests.Backends.Windows
{
    /// <summary>
    /// Verifies resolution of the Windows driver extraction path.
    /// </summary>
    [TestClass]
    public sealed class WindowsDriverExtractionTests
    {
        #region Fields

        /// <summary>
        /// Identifies the expected driver image in the registered path tests.
        /// </summary>
        private const string ExpectedImagePath = @"C:\ProgramData\BlackSharp\HAWK\HAWK.sys";

        #endregion

        #region Public

        /// <summary>
        /// Skips Windows path tests on platforms with different path rules.
        /// </summary>
        [TestInitialize]
        public void RequireWindows()
        {
            if (!PlatformOperatingSystem.IsWindows())
            {
                Assert.Inconclusive("Driver extraction uses Windows path rules.");
            }
        }

        /// <summary>
        /// Verifies that the default path resolves under the common application data directory.
        /// </summary>
        [TestMethod]
        public void ResolvePathUsesCommonApplicationDataDirectoryByDefault()
        {
            // Arrange
            var options = new DriverOptions();
            var commonApplicationDataDirectory = Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData);

            if (string.IsNullOrWhiteSpace(commonApplicationDataDirectory))
            {
                Assert.Inconclusive("Windows did not provide the common application data directory.");
            }

            // Act
            var path = WindowsDriverExtraction.ResolvePath(options);

            // Assert
            Assert.AreEqual(Path.Combine(commonApplicationDataDirectory, @"BlackSharp\HAWK\HAWK.sys"), path);
        }

        /// <summary>
        /// Verifies that an explicit local directory supersedes the default base directory.
        /// </summary>
        [TestMethod]
        public void ResolvePathUsesExplicitDirectory()
        {
            var directory = @"D:\Driver Cache\";

            // Arrange
            var options = new DriverOptions { DriverExtractionDirectory = directory };

            // Act
            var path = WindowsDriverExtraction.ResolvePath(options);

            // Assert
            Assert.AreEqual($@"{directory}HAWK.sys", path);
        }

        /// <summary>
        /// Verifies that an override must be an absolute local directory.
        /// </summary>
        /// <param name="directory">The invalid extraction directory override.</param>
        [TestMethod]
        [DataRow("drivers")]
        [DataRow(@"C:drivers")]
        [DataRow(@"\drivers")]
        [DataRow(@"\\server\share\drivers")]
        [DataRow("")]
        [DataRow(" ")]
        public void ResolvePathRejectsInvalidExplicitDirectory(string directory)
        {
            // Arrange
            var options = new DriverOptions { DriverExtractionDirectory = directory };

            // Act and assert
            Assert.ThrowsExactly<ArgumentException>(() => WindowsDriverExtraction.ResolvePath(options));
        }

        /// <summary>
        /// Verifies that quoting and the SCM path prefix preserve an exact image path match.
        /// </summary>
        /// <param name="registeredPath">The registered image path in an accepted form.</param>
        [TestMethod]
        [DataRow(ExpectedImagePath)]
        [DataRow("\"" + ExpectedImagePath + "\"")]
        [DataRow(@"\??\" + ExpectedImagePath)]
        [DataRow("\"" + @"\??\" + ExpectedImagePath + "\"")]
        public void MatchesRegisteredImagePathAcceptsTheExpectedImage(string registeredPath)
        {
            // Arrange
            const string expectedPath = ExpectedImagePath;

            // Act
            var matches = WindowsDriverExtraction.MatchesRegisteredImagePath(registeredPath, expectedPath);

            // Assert
            Assert.IsTrue(matches);
        }

        /// <summary>
        /// Verifies that only the exact expected image path is accepted.
        /// </summary>
        /// <param name="registeredPath">The registered image path to reject.</param>
        [TestMethod]
        [DataRow(@"C:\OtherDirectory\HAWK.sys")]
        [DataRow(@"BlackSharp\HAWK\HAWK.sys")]
        [DataRow(@"\SystemRoot\System32\drivers\HAWK.sys")]
        [DataRow(@"\\?\" + ExpectedImagePath)]
        [DataRow(@"\\server\share\HAWK.sys")]
        [DataRow(@"%ProgramData%\BlackSharp\HAWK\HAWK.sys")]
        [DataRow(ExpectedImagePath + " /arg")]
        [DataRow("\"" + ExpectedImagePath + "\" /arg")]
        [DataRow("\"" + ExpectedImagePath)]
        [DataRow(ExpectedImagePath + "\"")]
        [DataRow(@"\??\\??\" + ExpectedImagePath)]
        [DataRow(@"c:\ProgramData\BlackSharp\HAWK\HAWK.sys")]
        [DataRow((string)null)]
        public void MatchesRegisteredImagePathRejectsAnUnverifiedImage(string registeredPath)
        {
            // Arrange
            const string expectedPath = ExpectedImagePath;

            // Act
            var matches = WindowsDriverExtraction.MatchesRegisteredImagePath(registeredPath, expectedPath);

            // Assert
            Assert.IsFalse(matches);
        }

        #endregion
    }
}
