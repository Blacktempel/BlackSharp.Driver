// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Security.Cryptography;
using BlackSharp.Core.Utilities;
using BlackSharp.Driver.API;
using BlackSharp.Driver.Backends;
using BlackSharp.Driver.Backends.Linux;
using BlackSharp.Driver.Backends.Windows;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Diagnostics.Windows;
using BlackSharp.Driver.Integrity;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Resources;
using System.Diagnostics.CodeAnalysis;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Devices
{
    /// <summary>
    /// Provides the driver device implementation used by the hardware monitoring system.
    /// </summary>
    public sealed partial class DriverDevice : IDisposable
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="DriverDevice"/> class.
        /// </summary>
        /// <param name="backend">The hardware access backend used to execute the operation.</param>
        /// <exception cref="ArgumentNullException"><paramref name="backend"/> is <see langword="null"/>.</exception>
        public DriverDevice(NativeHardwareBackend backend)
        {
            _backend = backend ?? throw new ArgumentNullException(nameof(backend));
        }

        #endregion

        #region Fields

        /// <summary>
        /// Provides the native hardware backend used by this device facade.
        /// </summary>
        private readonly NativeHardwareBackend _backend;

        /// <summary>
        /// Stores the disposed state associated with this instance.
        /// </summary>
        private bool                           _disposed;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the hardware access backend used by this instance.
        /// </summary>
        public INativeHardwareBackend Backend => _backend;

        /// <summary>
        /// Gets the most recent failed I/O control request in the current asynchronous flow.
        /// A subsequent successful I/O control request clears this value.
        /// </summary>
        public DriverIoctlFailure? LastIoctlFailure => _backend.LastIoctlFailure;

        /// <summary>
        /// Gets the extracted native file path.
        /// </summary>
        public string ExtractedNativeFilePath => _backend.ExtractedFilePath;

        /// <summary>
        /// Gets the extracted driver path.
        /// </summary>
        public string ExtractedDriverPath => _backend.ExtractedFilePath;

        /// <summary>
        /// Gets diagnostics captured around the most recent Windows driver open attempt.
        /// </summary>
        public static DriverOpenDiagnostic LastOpenDiagnostic => WindowsDriverDiagnosticStore.Last;

        /// <summary>
        /// Gets the native handle owned or referenced by this instance.
        /// </summary>
        internal NativeHardwareBackend Handle => _backend;

        #endregion

        #region Public

        /// <summary>
        /// Refreshes Windows event records for the most recent driver-open attempt.
        /// This can capture events that were written after the attempt completed.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to refresh.</param>
        public static void RefreshOpenDiagnosticEvents(DriverOpenDiagnostic diagnostic)
        {
            if (PlatformOperatingSystem.IsWindows() && ReferenceEquals(diagnostic, WindowsDriverDiagnosticStore.Last))
            {
                WindowsDriverDiagnosticCollector.RefreshEvents(diagnostic);
            }
        }

        /// <summary>
        /// Reads the driver version.
        /// </summary>

        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryGetVersion(

            out DriverVersion value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryGetVersion(_backend, out value, out failure);
        }

        /// <summary>
        /// Detects supported mainboard monitoring chips.
        /// </summary>

        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryDetectMainboardChips(

            out uint value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryDetectMainboardChips(_backend, out value, out failure);
        }

        /// <summary>
        /// Retrieves mainboard-chip identification results.
        /// </summary>

        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryGetMainboardChipIdentificationResults(

            out IReadOnlyList<MainboardChipInfo> value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryGetMainboardChipIdentificationResults(_backend, out value, out failure);
        }

        /// <summary>
        /// Registers a mainboard-chip transport.
        /// </summary>
        /// <param name="chip">The mainboard monitoring chip.</param>
        /// <param name="value">Receives the result when the operation succeeds.</param>
        /// <param name="failure">Receives the I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the operation succeeded.</returns>
        public bool TryRegisterMainboardChipTransport(
            MainboardChipInfo chip,
            out MainboardChipTransportRegistrationPacket value,
            out DriverIoctlFailure? failure)
        {
            ThrowIfDisposed();

            return DriverAPI.TryRegisterMainboardChipTransport(_backend, chip, out value, out failure);
        }

        /// <summary>
        /// Attempts to open and initialize a driver device.
        /// </summary>
        /// <param name="device">Receives the opened device on success.</param>
        /// <param name="failure">Receives the initialization I/O control failure, or <see langword="null"/> on success.</param>
        /// <param name="options">The options that control the operation.</param>
        /// <returns>Whether the driver was opened and initialized.</returns>
        /// <exception cref="PlatformNotSupportedException">Thrown when the operation cannot be completed.</exception>
        [ExcludeFromCodeCoverage]
        public static bool TryOpen(out DriverDevice device, out DriverIoctlFailure? failure, DriverOptions options = null)
        {
            device = null;
            failure = null;
#if DEBUG
            var  sw = System.Diagnostics.Stopwatch.StartNew();
            bool opened = false;
#endif

            try
            {
                // Open the platform device with the access and sharing flags required for control IOCTLs, then verify the handle before publication.
                options ??= new DriverOptions();

                DriverLog.ConfigureFilePath(options.LogFilePath);

                NativeHardwareBackend backend;

                if (PlatformOperatingSystem.IsWindows())
                {
                    if (!WindowsNativeHardwareBackend.TryOpen(options, out var windowsBackend, out failure))
                    {
                        return false;
                    }

                    backend = windowsBackend;
                }
                else if (PlatformOperatingSystem.IsLinux())
                {
                    backend = LinuxNativeHardwareBackend.Open(options);
                }
                else
                {
                    throw new PlatformNotSupportedException();
                }

                device = new DriverDevice(backend);

#if DEBUG
                opened = true;
#endif

                return true;
            }
#if DEBUG
            catch (Exception exception)
            {
                sw.Stop();
                Console.Error.WriteLine(
                    $"Driver could not be opened after {sw.ElapsedMilliseconds} ms: "
                  + $"{exception.GetType().Name}: {exception.Message}");

                throw;
            }
#endif
            finally
            {
#if DEBUG
                sw.Stop();

                if (opened)
                {
                    Console.WriteLine($"Driver opened in {sw.ElapsedMilliseconds} ms.");
                }
#endif
            }
        }

        /// <inheritdoc/>
        public void Dispose()
        {
            if (_disposed)
            {
                return;
            }

            _disposed = true;

            _backend.Dispose();
        }

        #endregion

        #region Internal

        /// <summary>
        /// Validates extracted driver.
        /// </summary>
        /// <param name="options">The options that control the operation.</param>
        /// <param name="driverPath">The driver path used by the operation.</param>
        internal static void ValidateExtractedDriver(DriverOptions options, string driverPath)
        {
            if (string.IsNullOrWhiteSpace(options.ExpectedDriverHash))
            {
                return;
            }

            ValidateExtractedFile(driverPath, options.ExpectedDriverHash, nameof(options.ExpectedDriverHash));
        }

        /// <summary>
        /// Validates extracted file.
        /// </summary>
        /// <param name="filePath">The file path used by the operation.</param>
        /// <param name="expectedFileHash">The expected file hash used by the operation.</param>
        /// <param name="parameterName">The parameter name used by the operation.</param>
        /// <exception cref="InvalidOperationException">
        /// Thrown when the object is not in a state that permits this operation.
        /// </exception>
        internal static void ValidateExtractedFile(string filePath, string expectedFileHash, string parameterName)
        {
            var expectedHash = NormalizeHash(expectedFileHash, parameterName);
            var actualHash   = ComputeHash(filePath);

            if (!StringComparer.OrdinalIgnoreCase.Equals(expectedHash, actualHash))
            {
                throw new InvalidOperationException(
                    $"Extracted native file hash mismatch. Expected {expectedHash}, got {actualHash}.");
            }
        }

        /// <summary>
        /// Reuses a matching file or extracts the embedded driver resource.
        /// </summary>
        /// <param name="options">The driver resource selection.</param>
        /// <param name="driverPath">The path of the driver file.</param>
        /// <exception cref="InvalidOperationException">
        /// No matching file could be reused or extracted.
        /// </exception>
        internal static void ExtractDriver(DriverOptions options, string driverPath)
        {
            if (ResourceFileExtractor.ResourceFileMatchesFilePath(driverPath, options.DriverResourceFileName))
            {
                TrySetHiddenAttribute(driverPath);

                return;
            }

            if (ResourceFileExtractor.ExtractResourceFileToFilePath(driverPath, options.DriverResourceFileName))
            {
                return;
            }

            if (ResourceFileExtractor.ResourceFileMatchesFilePath(driverPath, options.DriverResourceFileName))
            {
                TrySetHiddenAttribute(driverPath);

                return;
            }

            throw new InvalidOperationException(
                $"Could not extract embedded driver resource '{options.DriverResourceFileName}'.");
        }

        /// <summary>
        /// Attempts to delete extracted file.
        /// </summary>
        /// <param name="filePath">The file path used by the operation.</param>
        internal static void TryDeleteExtractedFile(string filePath)
        {
            try
            {
                if (!string.IsNullOrWhiteSpace(filePath) && File.Exists(filePath))
                {
                    File.SetAttributes(filePath, FileAttributes.Normal);
                    File.Delete(filePath);
                }
            }
            catch
            {
                // Best-effort cleanup only.
            }
        }

        /// <summary>
        /// Opens and validates the exact extracted driver file that will be passed to the service manager.
        /// </summary>
        /// <param name="options">The options that control the operation.</param>
        /// <param name="driverPath">The extracted driver path used by the operation.</param>
        /// <returns>A stream that keeps the driver file stable during startup.</returns>
        internal static FileStream OpenValidatedDriver(DriverOptions options, string driverPath)
        {
            EnsureDriverExtractionPathIsSafe(driverPath);

            var stream = new FileStream(
                driverPath,
                FileMode.Open,
                FileAccess.Read,
                FileShare.Read,
                4096,
                FileOptions.SequentialScan);

            try
            {
                string actualHash;

                using (var sha3 = new SHA3_512())
                {
                    actualHash = StringUtilities.ToHexString(sha3.ComputeHash(stream));
                }

                stream.Position = 0;

                using (var resourceStream = ResourceFileExtractor.GetResourceFileGZipStream(options.DriverResourceFileName))
                {
                    if (resourceStream == null)
                    {
                        throw new InvalidOperationException(
                            $"Embedded driver resource '{options.DriverResourceFileName}' was not found.");
                    }

                    using var sha3 = new SHA3_512();
                    var resourceHash = StringUtilities.ToHexString(sha3.ComputeHash(resourceStream));

                    if (!StringComparer.OrdinalIgnoreCase.Equals(resourceHash, actualHash))
                    {
                        throw new InvalidOperationException(
                            "The driver file does not match the embedded driver resource.");
                    }
                }

                if (!string.IsNullOrWhiteSpace(options.ExpectedDriverHash))
                {
                    var expectedHash = NormalizeHash(options.ExpectedDriverHash, nameof(options.ExpectedDriverHash));

                    if (!StringComparer.OrdinalIgnoreCase.Equals(expectedHash, actualHash))
                    {
                        throw new InvalidOperationException(
                            $"Extracted native file hash mismatch. Expected {expectedHash}, got {actualHash}.");
                    }
                }

                return stream;
            }
            catch
            {
                stream.Dispose();
                throw;
            }
        }

        /// <summary>
        /// Rejects a driver target reached through a file-system reparse point.
        /// </summary>
        /// <param name="filePath">The extracted driver path used by the operation.</param>
        internal static void EnsureDriverExtractionPathIsSafe(string filePath)
        {
            var fullPath = Path.GetFullPath(filePath);
            var fileInfo = new FileInfo(fullPath);

            if (fileInfo.Exists && (fileInfo.Attributes & FileAttributes.ReparsePoint) != 0)
            {
                throw new InvalidOperationException($"The driver path '{fullPath}' is a reparse point.");
            }

            for (var directory = fileInfo.Directory; directory != null; directory = directory.Parent)
            {
                if ((directory.Attributes & FileAttributes.ReparsePoint) != 0)
                {
                    throw new InvalidOperationException(
                        $"The driver path '{fullPath}' traverses reparse point '{directory.FullName}'.");
                }
            }
        }

        /// <summary>
        /// Computes hash.
        /// </summary>
        /// <param name="filePath">The file path used by the operation.</param>
        /// <returns>The computed hash value.</returns>
        internal static string ComputeHash(string filePath)
        {
            using (var sha3 = new SHA3_512())
            using (var stream = File.OpenRead(filePath))
            {
                return StringUtilities.ToHexString(sha3.ComputeHash(stream));
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Normalizes hash.
        /// </summary>
        /// <param name="hash">The hexadecimal hash to normalize.</param>
        /// <param name="parameterName">The parameter name used by the operation.</param>
        /// <returns>The normalized hash value.</returns>
        /// <exception cref="ArgumentException">Thrown when the operation cannot be completed.</exception>
        private static string NormalizeHash(string hash, string parameterName)
        {
            var normalizedHash =
                hash.Replace(" ", string.Empty).Replace(":", string.Empty).Replace("-", string.Empty);

            if (normalizedHash.Length != EmbeddedDriverIntegrity.HASH_HEX_LENGTH
             || normalizedHash.Any(character => !IsHexadecimalCharacter(character)))
            {
                throw new ArgumentException(
                    $"The expected native file hash must contain exactly " +
                    $"{EmbeddedDriverIntegrity.HASH_HEX_LENGTH} hexadecimal characters.",
                    parameterName);
            }

            return normalizedHash;
        }

        /// <summary>
        /// Determines whether hexadecimal character.
        /// </summary>
        /// <param name="character">The hexadecimal character to validate.</param>
        /// <returns>
        /// <see langword="true"/> when the requested condition is satisfied; otherwise, <see langword="false"/>.
        /// </returns>
        private static bool IsHexadecimalCharacter(char character)
        {
            return character >= '0' && character <= '9'
                || character >= 'A' && character <= 'F'
                || character >= 'a' && character <= 'f';
        }

        /// <summary>
        /// Attempts to set hidden attribute.
        /// </summary>
        /// <param name="filePath">The file path used by the operation.</param>
        private static void TrySetHiddenAttribute(string filePath)
        {
            try
            {
                File.SetAttributes(filePath, File.GetAttributes(filePath) | FileAttributes.Hidden);
            }
            catch
            {
                // Attribute cleanup is best-effort only.
            }
        }

        /// <summary>
        /// Processes throw if disposed for the driver device component.
        /// </summary>
        /// <exception cref="ObjectDisposedException">
        /// Thrown when the operation is attempted after the object has been disposed.
        /// </exception>
        private void ThrowIfDisposed()
        {
            if (_disposed)
            {
                throw new ObjectDisposedException(nameof(DriverDevice));
            }
        }

        #endregion
    }
}
