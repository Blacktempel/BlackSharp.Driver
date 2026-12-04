// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Security.Cryptography;
using BlackSharp.Core.Utilities;
using System.IO.Compression;
using System.Text;

namespace BlackSharp.Tools.DriverIntegrityGenerator
{
    /// <summary>
    /// Generates the integrity source for the embedded HAWK driver.
    /// </summary>
    internal static class Program
    {
        #region Fields

        /// <summary>
        /// Defines the expected size of expected argument count.
        /// </summary>
        const int ExpectedArgumentCount     = 3 ;

        /// <summary>
        /// Defines the expected size of hash byte length.
        /// </summary>
        const int HashByteLength            = 64;

        /// <summary>
        /// Defines the fixed success exit code value used by this component.
        /// </summary>
        const int SuccessExitCode           = 0 ;

        /// <summary>
        /// Defines the fixed invalid arguments exit code value used by this component.
        /// </summary>
        const int InvalidArgumentsExitCode  = 2 ;

        /// <summary>
        /// Defines the fixed generation error exit code value used by this component.
        /// </summary>
        const int GenerationErrorExitCode   = 1 ;

        #endregion

        #region Public

        /// <summary>
        /// Generates the embedded driver integrity source from the command-line inputs.
        /// </summary>
        /// <param name="args">The gzip input, driver source path and generated source path.</param>
        /// <returns>The generation exit code.</returns>
        public static int Main(string[] args)
        {
            return Run(args, Console.Out, Console.Error);
        }

        #endregion

        #region Internal

        /// <summary>
        /// Hashes the decompressed payload and writes its integrity constant as C# source.
        /// </summary>
        /// <param name="args">The gzip input, driver source path and generated source path.</param>
        /// <param name="output">The writer for the generated hash and source path.</param>
        /// <param name="error">The writer for usage and generation errors.</param>
        /// <returns>The generation exit code.</returns>
        internal static int Run(string[] args, TextWriter output, TextWriter error)
        {
            if (args.Length != ExpectedArgumentCount)
            {
                error.WriteLine(
                    "Usage: BlackSharp.Tools.DriverIntegrityGenerator " +
                    "<embedded-driver-gzip> <driver-source> <generated-csharp>");

                return InvalidArgumentsExitCode;
            }

            try
            {
                // Resolve paths before hashing so build invocations are independent of their working directory.
                var embeddedDriverGZipPath = Path.GetFullPath(args[0]);
                var driverSourcePath       = Path.GetFullPath(args[1]);
                var generatedSourcePath    = Path.GetFullPath(args[2]);
                var hash                   = CalculateEmbeddedDriverHash(embeddedDriverGZipPath);
                var generatedSource        = CreateGeneratedSource(hash);

                // The generated constant ties the embedded compressed payload to the driver source used by the build.
                WriteGeneratedSource(generatedSourcePath, generatedSource);

                output.WriteLine($"Generated integrity hash for {driverSourcePath}: {hash}");

                return SuccessExitCode;
            }
            catch (Exception exception)
            {
                error.WriteLine(exception);

                return GenerationErrorExitCode;
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Calculates embedded driver hash.
        /// </summary>
        /// <param name="embeddedDriverGZipPath">The embedded driver G zip path used by the operation.</param>
        /// <returns>The calculated embedded driver hash value.</returns>
        /// <exception cref="InvalidOperationException">
        /// Thrown when the object is not in a state that permits this operation.
        /// </exception>
        private static string CalculateEmbeddedDriverHash(string embeddedDriverGZipPath)
        {
            using var sourceStream = new FileStream(embeddedDriverGZipPath, FileMode.Open, FileAccess.Read, FileShare.Read);

            using var gzipStream = new GZipStream(sourceStream, CompressionMode.Decompress);
            using var sha3       = new SHA3_512();

            var hash = sha3.ComputeHash(gzipStream);

            if (hash.Length != HashByteLength)
            {
                throw new InvalidOperationException(
                    $"Expected {nameof(SHA3_512)} to produce {HashByteLength} bytes, " +
                    $"but it produced {hash.Length}.");
            }

            return StringUtilities.ToHexString(hash);
        }

        /// <summary>
        /// Creates generated source.
        /// </summary>
        /// <param name="hash">The hash used by the operation.</param>
        /// <returns>A new generated source instance.</returns>
        private static string CreateGeneratedSource(string hash)
        {
            var newLine = Environment.NewLine;

            return
                "// <auto-generated />" + newLine +
                "namespace BlackSharp.Driver.Integrity" + newLine +
                "{" + newLine +
                "    internal static partial class EmbeddedDriverIntegrity" + newLine +
                "    {" + newLine +
                "        static partial void SetExpectedDriverHash(ref string hash)" + newLine +
                "        {" + newLine +
                "            hash = \"" + hash + "\";" + newLine +
                "        }" + newLine +
                "    }" + newLine +
                "}" + newLine;
        }

        /// <summary>
        /// Writes generated source to the underlying device or platform.
        /// </summary>
        /// <param name="generatedSourcePath">The generated source path used by the operation.</param>
        /// <param name="generatedSource">The generated source used by the operation.</param>
        private static void WriteGeneratedSource(string generatedSourcePath, string generatedSource)
        {
            var directory = Path.GetDirectoryName(generatedSourcePath);

            if (!string.IsNullOrWhiteSpace(directory))
            {
                Directory.CreateDirectory(directory);
            }

            if (File.Exists(generatedSourcePath)
             && string.Equals(File.ReadAllText(generatedSourcePath), generatedSource, StringComparison.Ordinal))
            {
                return;
            }

            File.WriteAllText(
                generatedSourcePath,
                generatedSource,
                new UTF8Encoding(false));
        }

        #endregion
    }
}
