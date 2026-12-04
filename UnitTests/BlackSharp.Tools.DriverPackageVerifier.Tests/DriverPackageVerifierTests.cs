// SPDX-License-Identifier: MPL-2.0

using System.IO.Compression;
using PackageVerifier = BlackSharp.Tools.DriverPackageVerifier.Program;

namespace BlackSharp.Tools.DriverPackageVerifier.Tests
{
    /// <summary>
    /// Verifies build warnings produced for incomplete or unreadable driver packages.
    /// </summary>
    [TestClass]
    public sealed class DriverPackageVerifierTests
    {
        #region Public

        /// <summary>
        /// Verifies that each driver entry is checked.
        /// </summary>
        [TestMethod]
        public void VerifyReportsMissingResourcesAndKeepsInspectingOtherFrameworks()
        {
            // Arrange
            var root = Directory.CreateTempSubdirectory("driver-package-test-");

            try
            {
                var packagePath = Path.Combine(root.FullName, "fixture.nupkg");

                using (var archive = ZipFile.Open(packagePath, ZipArchiveMode.Create))
                {
                    using (var entry = archive.CreateEntry("lib/net8.0/BlackSharp.Driver.dll").Open())
                    {
                        entry.Write(new byte[] { 1, 2, 3 });
                    }

                    archive.CreateEntry("lib/net10.0/another.dll");
                    archive.CreateEntryFromFile(typeof(DriverPackageVerifierTests).Assembly.Location, "lib/net10.0/BlackSharp.Driver.dll");
                }

                using var output = new StringWriter();
                using var error  = new StringWriter();

                // Act
                var exitCode = PackageVerifier.Run(new[] { packagePath }, output, error);

                // Assert
                Assert.AreEqual(0, exitCode);
                Assert.AreEqual(string.Empty, error.ToString());

                var warnings = output.ToString();

                StringAssert.Contains(warnings, "'lib/net8.0/BlackSharp.Driver.dll'");
                StringAssert.Contains(warnings, "could not be inspected");
                StringAssert.Contains(warnings, "'lib/net10.0/BlackSharp.Driver.dll'");
                StringAssert.Contains(warnings, "is missing manifest resource 'libBlackSharp.NativeHardware.so.gz'");
                StringAssert.Contains(warnings, "is missing manifest resource 'BlackSharp.Kernel.Linux.zip'");

                Assert.IsFalse(warnings.Contains("is missing manifest resource 'HAWK.sys.gz'", StringComparison.Ordinal));
                Assert.IsFalse(warnings.Contains("another.dll", StringComparison.Ordinal));
            }
            finally
            {
                root.Delete(true);
            }
        }

        /// <summary>
        /// Verifies the distinction between missing, malformed and empty diagnostic inputs.
        /// </summary>
        /// <param name="fixture">The kind of input package to inspect.</param>
        /// <param name="expectedWarning">The warning describing the input.</param>
        [TestMethod]
        [DataRow("missing", "was not found")]
        [DataRow("invalid", "could not be inspected")]
        [DataRow("empty", "contains no 'BlackSharp.Driver.dll'")]
        public void VerifyReportsWhyInspectionCouldNotFindAnyAssemblies(string fixture, string expectedWarning)
        {
            // Arrange
            var root = Directory.CreateTempSubdirectory("driver-package-invalid-");

            try
            {
                var packagePath = Path.Combine(root.FullName, "fixture.nupkg");

                if (fixture == "empty")
                {
                    using var archive = ZipFile.Open(packagePath, ZipArchiveMode.Create);

                    archive.CreateEntry("unrelated.txt");
                }
                else if (fixture == "invalid")
                {
                    File.WriteAllText(packagePath, "not a package");
                }

                using var output = new StringWriter();
                using var error  = new StringWriter();

                // Act
                var exitCode = PackageVerifier.Run(new[] { packagePath }, output, error);

                // Assert
                Assert.AreEqual(0, exitCode);
                Assert.AreEqual(string.Empty, error.ToString());

                StringAssert.StartsWith(output.ToString(), "BlackSharp.Driver package validation warning:");

                StringAssert.Contains(output.ToString(), expectedWarning);
            }
            finally
            {
                root.Delete(true);
            }
        }

        /// <summary>
        /// Verifies that a missing package argument is a usage error.
        /// </summary>
        [TestMethod]
        public void MissingPackageArgumentReturnsUsageError()
        {
            // Arrange
            using var output = new StringWriter();
            using var error  = new StringWriter();

            // Act
            var exitCode = PackageVerifier.Run(Array.Empty<string>(), output, error);

            // Assert
            Assert.AreEqual(2, exitCode);
            Assert.AreEqual(string.Empty, output.ToString());

            StringAssert.Contains(error.ToString(), "<BlackSharp.Driver.nupkg>");
        }

        #endregion
    }
}
