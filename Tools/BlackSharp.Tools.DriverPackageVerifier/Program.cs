// SPDX-License-Identifier: MPL-2.0

using System.IO.Compression;
using System.Reflection.Metadata;
using System.Reflection.PortableExecutable;

namespace BlackSharp.Tools.DriverPackageVerifier
{
    /// <summary>
    /// Reports missing native resources in BlackSharp.Driver packages.
    /// </summary>
    internal static class Program
    {
        #region Fields

        /// <summary>
        /// Defines the expected argument count.
        /// </summary>
        const int ExpectedArgumentCount     = 1;

        /// <summary>
        /// Defines the successful process exit code.
        /// </summary>
        const int SuccessExitCode           = 0;

        /// <summary>
        /// Defines the invalid-arguments process exit code.
        /// </summary>
        const int InvalidArgumentsExitCode  = 2;

        /// <summary>
        /// Defines the package warning prefix recognized by the calling MSBuild target.
        /// </summary>
        const string WarningPrefix          = "BlackSharp.Driver package validation warning:";

        /// <summary>
        /// Defines the managed driver assembly file name.
        /// </summary>
        const string DriverAssemblyFileName = "BlackSharp.Driver.dll";

        /// <summary>
        /// Defines the embedded Windows driver resource name.
        /// </summary>
        const string WindowsDriverResource  = "HAWK.sys.gz";

        /// <summary>
        /// Defines the embedded Linux native-library resource name.
        /// </summary>
        const string LinuxNativeResource    = "libBlackSharp.NativeHardware.so.gz";

        /// <summary>
        /// Defines the embedded Linux DKMS source-package resource name.
        /// </summary>
        const string LinuxDkmsResource      = "BlackSharp.Kernel.Linux.zip";

        #endregion

        #region Public

        /// <summary>
        /// Reports missing native manifest resources in a driver package.
        /// </summary>
        /// <param name="args">The path to the NuGet package.</param>
        /// <returns>The process exit code.</returns>
        public static int Main(string[] args)
        {
            return Run(args, Console.Out, Console.Error);
        }

        #endregion

        #region Internal

        /// <summary>
        /// Inspects the driver assemblies in the package and reports resource warnings.
        /// </summary>
        /// <param name="args">The path to the NuGet package.</param>
        /// <param name="output">The writer for build warnings.</param>
        /// <param name="error">The writer for usage errors.</param>
        /// <returns>The process exit code.</returns>
        internal static int Run(string[] args, TextWriter output, TextWriter error)
        {
            if (args.Length != ExpectedArgumentCount)
            {
                error.WriteLine("Usage: BlackSharp.Tools.DriverPackageVerifier <BlackSharp.Driver.nupkg>");

                return InvalidArgumentsExitCode;
            }

            VerifyPackage(Path.GetFullPath(args[0]), output);

            return SuccessExitCode;
        }

        #endregion

        #region Private

        /// <summary>
        /// Verifies the driver assemblies stored in a NuGet package.
        /// </summary>
        /// <param name="packagePath">The absolute NuGet package path.</param>
        /// <param name="output">The writer for package warnings.</param>
        private static void VerifyPackage(string packagePath, TextWriter output)
        {
            if (!File.Exists(packagePath))
            {
                WriteWarning(
                    output,
                    $"The NuGet package '{packagePath}' was not found. Its cross-platform manifest " +
                    "resources could not be verified.");

                return;
            }

            try
            {
                using var packageStream = new FileStream(packagePath, FileMode.Open, FileAccess.Read, FileShare.Read);

                using var archive = new ZipArchive(packageStream, ZipArchiveMode.Read);

                int driverAssemblyCount = 0;

                // Inspect each packaged driver assembly, regardless of its target framework directory.
                foreach (var entry in archive.Entries)
                {
                    if (!string.Equals(
                            Path.GetFileName(entry.FullName),
                            DriverAssemblyFileName,
                            StringComparison.OrdinalIgnoreCase))
                    {
                        continue;
                    }

                    ++driverAssemblyCount;

                    VerifyDriverAssembly(packagePath, entry, output);
                }

                if (driverAssemblyCount == 0)
                {
                    WriteWarning(
                        output,
                        $"The NuGet package '{packagePath}' contains no '{DriverAssemblyFileName}'. " +
                        "Its cross-platform manifest resources could not be verified.");
                }
            }
            catch (Exception exception)
            {
                WriteWarning(
                    output,
                    $"The NuGet package '{packagePath}' could not be inspected: {exception.Message}. " +
                    "Its cross-platform manifest resources could not be verified.");
            }
        }

        /// <summary>
        /// Verifies a managed driver assembly stored in the supplied package.
        /// </summary>
        /// <param name="packagePath">The absolute NuGet package path.</param>
        /// <param name="entry">The package entry containing the managed driver assembly.</param>
        /// <param name="output">The writer for assembly warnings.</param>
        private static void VerifyDriverAssembly(string packagePath, ZipArchiveEntry entry, TextWriter output)
        {
            try
            {
                var manifestResources = ReadManifestResources(entry);

                VerifyManifestResource(packagePath, entry.FullName, manifestResources, WindowsDriverResource, output);
                VerifyManifestResource(packagePath, entry.FullName, manifestResources, LinuxNativeResource  , output);
                VerifyManifestResource(packagePath, entry.FullName, manifestResources, LinuxDkmsResource    , output);
            }
            catch (Exception exception)
            {
                WriteWarning(
                    output,
                    $"'{entry.FullName}' in '{packagePath}' could not be inspected: {exception.Message}. " +
                    "Its cross-platform manifest resources could not be verified.");
            }
        }

        /// <summary>
        /// Reads the manifest resource names from a managed assembly package entry.
        /// </summary>
        /// <param name="entry">The package entry containing the managed assembly.</param>
        /// <returns>The manifest resource names.</returns>
        private static HashSet<string> ReadManifestResources(ZipArchiveEntry entry)
        {
            using var entryStream    = entry.Open();
            using var assemblyStream = new MemoryStream();

            entryStream.CopyTo(assemblyStream);
            assemblyStream.Position = 0;

            using var peReader = new PEReader(assemblyStream);

            if (!peReader.HasMetadata)
            {
                throw new InvalidDataException("The package entry is not a managed assembly.");
            }

            var metadataReader    = peReader.GetMetadataReader();
            var manifestResources = new HashSet<string>(StringComparer.Ordinal);

            // Read each embedded manifest resource name from the assembly metadata.
            foreach (var resourceHandle in metadataReader.ManifestResources)
            {
                var resource = metadataReader.GetManifestResource(resourceHandle);

                manifestResources.Add(metadataReader.GetString(resource.Name));
            }

            return manifestResources;
        }

        /// <summary>
        /// Verifies that the supplied manifest resource set contains a required resource.
        /// </summary>
        /// <param name="packagePath">The absolute NuGet package path.</param>
        /// <param name="assemblyPath">The managed assembly path within the package.</param>
        /// <param name="manifestResources">The manifest resources exposed by the managed assembly.</param>
        /// <param name="requiredResource">The required manifest resource name.</param>
        /// <param name="output">The writer for missing-resource warnings.</param>
        private static void VerifyManifestResource(
            string packagePath,
            string assemblyPath,
            HashSet<string> manifestResources,
            string requiredResource,
            TextWriter output)
        {
            if (manifestResources.Contains(requiredResource))
            {
                return;
            }

            WriteWarning(
                output,
                $"'{assemblyPath}' in '{packagePath}' is missing manifest resource '{requiredResource}'. " +
                $"The BlackSharp.Driver NuGet package is not cross-platform unless " +
                $"'{WindowsDriverResource}', '{LinuxNativeResource}' and '{LinuxDkmsResource}' are embedded.");
        }

        /// <summary>
        /// Writes a package validation warning recognized by the calling MSBuild target.
        /// </summary>
        /// <param name="output">The writer for build warnings.</param>
        /// <param name="message">The warning message.</param>
        private static void WriteWarning(TextWriter output, string message)
        {
            output.WriteLine($"{WarningPrefix} {message}");
        }

        #endregion
    }
}
