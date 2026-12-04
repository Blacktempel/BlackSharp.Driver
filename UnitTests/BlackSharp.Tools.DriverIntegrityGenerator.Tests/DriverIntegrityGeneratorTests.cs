// SPDX-License-Identifier: MPL-2.0

using System.IO.Compression;
using System.Text;
using IntegrityGenerator = BlackSharp.Tools.DriverIntegrityGenerator.Program;

namespace BlackSharp.Tools.DriverIntegrityGenerator.Tests
{
    /// <summary>
    /// Verifies generation of integrity source from packaged gzip payloads.
    /// </summary>
    [TestClass]
    public sealed class DriverIntegrityGeneratorTests
    {
        #region Fields

        /// <summary>
        /// Stores the known SHA3-512 digest for the UTF-8 bytes of abc.
        /// </summary>
        private const string SampleDigest = "B751850B1A57168A5693CD924B6B096E08F621827444F70D884F5D0240D2712E10"
                                          + "E116E9192AF3C91A7EC57647E3934057340B4CF408D5A56592F8274EEC53F0";

        #endregion

        #region Public

        /// <summary>
        /// Verifies that the generator hashes the decompressed payload and leaves matching output unchanged.
        /// </summary>
        [TestMethod]
        public void IntegritySourceUsesPayloadHashAndPreservesAnUnchangedOutput()
        {
            // Arrange
            var root = Directory.CreateTempSubdirectory("driver-integrity-test-");

            try
            {
                var input        = Path.Combine(root.FullName, "fixture.sys.gz");
                var source       = Path.Combine(root.FullName, "fixture.sys");
                var destination  = Path.Combine(root.FullName, "generated", "Integrity.g.cs");
                var previousTime = new DateTime(2024, 1, 1, 0, 0, 0, DateTimeKind.Utc);
                var args         = new[] { input, source, destination };

                using (var file = File.Create(input))
                using (var gzip = new GZipStream(file, CompressionLevel.Optimal))
                {
                    gzip.Write(Encoding.UTF8.GetBytes("abc"));
                }

                using var output = new StringWriter();
                using var error  = new StringWriter();

                // Act
                var firstExitCode = IntegrityGenerator.Run(args, output, error);

                Assert.AreEqual(0, firstExitCode, error.ToString());
                File.SetLastWriteTimeUtc(destination, previousTime);

                var secondExitCode = IntegrityGenerator.Run(args, output, error);

                // Assert
                Assert.AreEqual(0, secondExitCode, error.ToString());
                Assert.AreEqual(string.Empty, error.ToString());
                Assert.AreEqual(previousTime, File.GetLastWriteTimeUtc(destination));

                Assert.IsTrue(File.ReadAllText(destination).Contains("hash = \"" + SampleDigest + "\";", StringComparison.OrdinalIgnoreCase));
                Assert.IsTrue(output.ToString().Contains(SampleDigest, StringComparison.OrdinalIgnoreCase));
            }
            finally
            {
                root.Delete(true);
            }
        }

        /// <summary>
        /// Verifies that a failed input read leaves a previously generated source file intact.
        /// </summary>
        [TestMethod]
        public void InvalidGzipDoesNotOverwriteExistingIntegritySource()
        {
            // Arrange
            var root = Directory.CreateTempSubdirectory("driver-integrity-invalid-");

            try
            {
                var input       = Path.Combine(root.FullName, "fixture.sys.gz");
                var destination = Path.Combine(root.FullName, "Integrity.g.cs");

                File.WriteAllText(input, "not gzip data");
                File.WriteAllText(destination, "previous source");

                using var output = new StringWriter();
                using var error  = new StringWriter();

                // Act
                var exitCode = IntegrityGenerator.Run(new[] { input, "fixture.sys", destination }, output, error);

                // Assert
                Assert.AreEqual(1, exitCode);
                Assert.AreEqual("previous source", File.ReadAllText(destination));
                Assert.AreEqual(string.Empty, output.ToString());

                Assert.IsFalse(string.IsNullOrWhiteSpace(error.ToString()));
            }
            finally
            {
                root.Delete(true);
            }
        }

        /// <summary>
        /// Verifies that a missing output path is reported as a usage error.
        /// </summary>
        [TestMethod]
        public void MissingOutputArgumentReturnsUsageError()
        {
            // Arrange
            using var output = new StringWriter();
            using var error  = new StringWriter();

            // Act
            var exitCode = IntegrityGenerator.Run(new[] { "fixture.sys.gz", "fixture.sys" }, output, error);

            // Assert
            Assert.AreEqual(2, exitCode);
            Assert.AreEqual(string.Empty, output.ToString());

            StringAssert.Contains(error.ToString(), "<generated-csharp>");
        }

        /// <summary>
        /// Verifies that a missing input makes the generator exit with an error and leaves no output file.
        /// </summary>
        [TestMethod]
        public void EntryPointReportsMissingPayloadAsGenerationError()
        {
            // Arrange
            var root = Directory.CreateTempSubdirectory("driver-integrity-missing-");

            try
            {
                var input       = Path.Combine(root.FullName, "missing.sys.gz");
                var destination = Path.Combine(root.FullName, "new.cs");

                // Act
                var exitCode = IntegrityGenerator.Main(new[] { input, "fixture.sys", destination });

                // Assert
                Assert.AreEqual(1, exitCode);
                Assert.IsFalse(File.Exists(destination));
            }
            finally
            {
                root.Delete(true);
            }
        }

        #endregion
    }
}
