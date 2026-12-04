// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Services.Linux;
using System.IO.Compression;
using System.Text.RegularExpressions;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies the embedded Linux DKMS installer contract and payload.
    /// </summary>
    [TestClass]
    public sealed class LinuxDkmsDriverInstallerTests
    {
        #region Public

        /// <summary>
        /// Verifies the contents and version of the embedded DKMS source archive.
        /// </summary>
        [TestMethod]
        public void EmbeddedDkmsArchiveContainsInstallableSourceTree()
        {
            using var stream = typeof(LinuxDkmsDriverInstaller).Assembly.GetManifestResourceStream("BlackSharp.Kernel.Linux.zip");

            Assert.IsNotNull(stream);

            using var archive = new ZipArchive(stream, ZipArchiveMode.Read);

            var entries = archive.Entries
                .Select(entry => entry.FullName)
                .ToHashSet(StringComparer.Ordinal);

            foreach (var requiredEntry in new[]
            {
                "VERSION",
                "Makefile",
                "Kbuild",
                "dkms.conf.in",
                "include/blacksharp_hw_uapi.h",
                "src/blacksharp_hw_main.c",
                "src/blacksharp_i801_main.c",
                "scripts/install.sh",
                "scripts/uninstall.sh",
            })
            {
                Assert.Contains(requiredEntry, entries);
            }

            using var versionReader = new StreamReader(archive.GetEntry("VERSION").Open());

            Assert.IsTrue(Regex.IsMatch(versionReader.ReadToEnd().Trim(), "^\\d+\\.\\d+\\.\\d+$"));
        }

        /// <summary>
        /// Verifies that the Linux-only API fails explicitly on other operating systems.
        /// </summary>
        [TestMethod]
        public async Task EnsureInstalledAsyncRejectsUnsupportedOperatingSystem()
        {
            if (PlatformOperatingSystem.IsLinux())
            {
                return;
            }

            await Assert.ThrowsExactlyAsync<PlatformNotSupportedException>(
                () => LinuxDkmsDriverInstaller.EnsureInstalledAsync(CancellationToken.None));
        }

        /// <summary>
        /// Verifies archive version validation and process argument quoting.
        /// </summary>
        [TestMethod]
        public void ArchiveAndArgumentHelpersHandleValidAndInvalidInputs()
        {
            using (var valid = CreateArchive(new ArchiveEntry("VERSION", "1.2.3")))
            {
                Assert.AreEqual("1.2.3", LinuxDkmsDriverInstaller.ReadVersion(valid));
            }

            using (var missing = CreateArchive(new ArchiveEntry("README", "test")))
            {
                Assert.ThrowsExactly<InvalidDataException>(() => LinuxDkmsDriverInstaller.ReadVersion(missing));
            }

            using (var invalid = CreateArchive(new ArchiveEntry("VERSION", "1.2")))
            {
                Assert.ThrowsExactly<InvalidDataException>(() => LinuxDkmsDriverInstaller.ReadVersion(invalid));
            }

            Assert.AreEqual("simple-value", LinuxDkmsDriverInstaller.QuoteArgument("simple-value"));
            Assert.AreEqual("\"\"", LinuxDkmsDriverInstaller.QuoteArgument(string.Empty));
            Assert.AreEqual("\"two words\"", LinuxDkmsDriverInstaller.QuoteArgument("two words"));
            Assert.AreEqual("\"a\\b\\\"c\"", LinuxDkmsDriverInstaller.QuoteArgument("a\\b\"c"));
            Assert.AreEqual("\"find \\( \\)\"", LinuxDkmsDriverInstaller.QuoteArgument("find \\( \\)"));
            Assert.AreEqual("\"a b\\\\\"", LinuxDkmsDriverInstaller.QuoteArgument("a b\\"));

        }

        /// <summary>
        /// Verifies distribution parsing and installation result semantics.
        /// </summary>
        [TestMethod]
        public void DistributionAndResultHelpersCoverSupportedFallbacks()
        {
            Assert.IsTrue(LinuxDkmsDriverInstaller.IsSupportedDistribution(new[] { "ID=ubuntu" }));
            Assert.IsTrue(LinuxDkmsDriverInstaller.IsSupportedDistribution(new[] { "ID=custom", "ID_LIKE=\"debian linux\"" }));
            Assert.IsFalse(LinuxDkmsDriverInstaller.IsSupportedDistribution(new[] { "", "malformed", "ID=fedora" }));
            Assert.IsFalse(LinuxDkmsDriverInstaller.IsSupportedDistribution(null));

            var installed = LinuxDkmsDriverInstaller.Result(
                LinuxDkmsInstallationState.Installed,
                "1.2.3",
                output: "done");
            var existing = LinuxDkmsDriverInstaller.Result(
                LinuxDkmsInstallationState.AlreadyInstalled,
                "1.2.3");
            var failed = new LinuxDkmsInstallationResult(
                LinuxDkmsInstallationState.Failed,
                "1.2.3",
                new[] { "dkms" },
                "failed",
                "output");

            Assert.IsTrue(installed.IsSuccess);
            Assert.IsTrue(existing.IsSuccess);
            Assert.IsFalse(failed.IsSuccess);
            Assert.AreEqual("1.2.3", failed.Version);
            Assert.AreEqual("dkms", failed.MissingPackages.Single());
            Assert.AreEqual("failed", failed.Error);
            Assert.AreEqual("output", failed.Output);
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates a ZIP archive from the supplied test files.
        /// </summary>
        /// <param name="entries">The files to add to the archive.</param>
        /// <returns>The archive opened for reading.</returns>
        private static ZipArchive CreateArchive(params ArchiveEntry[] entries)
        {
            var stream = new MemoryStream();

            using (var archive = new ZipArchive(stream, ZipArchiveMode.Create, true))
            {
                foreach (var item in entries)
                {
                    var entry = archive.CreateEntry(item.Name);

                    using var writer = new StreamWriter(entry.Open());
                    writer.Write(item.Content);
                }
            }

            stream.Position = 0;

            return new ZipArchive(stream, ZipArchiveMode.Read);
        }

        #endregion

        #region Nested Types

        /// <summary>
        /// Describes a text entry in a DKMS test archive.
        /// </summary>
        private readonly struct ArchiveEntry
        {
            #region Constructor

            /// <summary>
            /// Creates a value that describes a text entry in a DKMS test archive.
            /// </summary>
            /// <param name="name">The archive entry name.</param>
            /// <param name="content">The file content.</param>
            public ArchiveEntry(string name, string content)
            {
                Name    = name;
                Content = content;
            }

            #endregion

            #region Properties

            /// <summary>
            /// Gets the archive entry name.
            /// </summary>
            public string Name { get; }

            /// <summary>
            /// Gets the file content.
            /// </summary>
            public string Content { get; }

            #endregion
        }

        #endregion
    }
}
