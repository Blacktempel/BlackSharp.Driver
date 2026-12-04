// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Extensions;
using BlackSharp.Core.Interop.Windows.Enums;
using BlackSharp.Core.Interop.Windows.Native;
using BlackSharp.Core.Interop.Windows.Utilities;
using BlackSharp.Driver.API;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Diagnostics.Windows;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;
using BlackSharp.Driver.Services.Windows;
using BlackSharp.Driver.Synchronization.Windows;
using Microsoft.Win32.SafeHandles;
using System.ComponentModel;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.InteropServices;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.Backends.Windows
{
    /// <summary>
    /// Provides the Windows native hardware backend implementation used by the hardware monitoring system.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal sealed class WindowsNativeHardwareBackend : NativeHardwareBackend
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="WindowsNativeHardwareBackend"/> class.
        /// </summary>
        /// <param name="options">The options that control the operation.</param>
        /// <param name="handle">The native handle used by the operation.</param>
        /// <param name="extractedDriverPath">The extracted driver path used by the operation.</param>
        /// <param name="ownsLifecycle">
        /// A value indicating whether the instance owns the underlying resource lifecycle.
        /// </param>
        private WindowsNativeHardwareBackend(
            DriverOptions options,
            SafeFileHandle handle,
            string extractedDriverPath,
            bool ownsLifecycle)
        {
            _options           = options;
            _handle            = handle;
            _ownsLifecycle     = ownsLifecycle;
            ExtractedFilePath  = extractedDriverPath;
        }

        #endregion

        #region Fields

        /// <summary>
        /// The Win32 error for a missing object path component.
        /// </summary>
        private const int PathNotFound = 3;

        /// <summary>
        /// Stores the options state associated with this instance.
        /// </summary>
        private readonly DriverOptions  _options;

        /// <summary>
        /// Stores the handle state associated with this instance.
        /// </summary>
        private readonly SafeFileHandle _handle;

        /// <summary>
        /// Stores the owns lifecycle state associated with this instance.
        /// </summary>
        private readonly bool           _ownsLifecycle;

        /// <summary>
        /// Stores the disposed state associated with this instance.
        /// </summary>
        private bool                    _disposed;

        #endregion

        #region Properties

        /// <inheritdoc/>
        public override bool IsAvailable => !_disposed && !_handle.IsInvalid && !_handle.IsClosed;

        /// <inheritdoc/>
        public override string ExtractedFilePath { get; }

        #endregion

        #region Public

        /// <inheritdoc/>
        public override bool TryControl(
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int errorCode)
        {
            bytesReturned = 0;
            errorCode     = 0;

            if (!IsAvailable)
            {
                errorCode = Win32ErrorCodes.NoSuchDevice;

                return false;
            }

            // DeviceIoControl reports protocol success independently from the number of returned bytes. Callers
            // that require a complete structure therefore validate bytesReturned after this transport call.
            var result = Kernel32.DeviceIoControl(
                _handle,
                controlCode,
                inputBuffer,
                inputBufferSize,
                outputBuffer,
                outputBufferSize,
                out bytesReturned,
                IntPtr.Zero);

            errorCode = result ? 0 : Marshal.GetLastWin32Error();

            return result;
        }

        /// <inheritdoc/>
        public override void Dispose()
        {
            if (_disposed)
            {
                return;
            }

            _disposed = true;

            // Borrowed handles belong to the embedding application, including its service and extracted file.
            if (!_ownsLifecycle)
            {
                return;
            }

            _handle.Dispose();

            try
            {
                using var lifecycleLock = WindowsDriverLifecycleLock.Acquire();

                CleanupDriverService(_options, ExtractedFilePath);
            }
            catch (Exception exception)
            {
                DriverLog.Error("Windows driver cleanup failed.", exception);
            }
        }

        #endregion

        #region Internal

        /// <summary>
        /// Attempts to open and initialize the Windows native hardware backend.
        /// </summary>
        /// <param name="options">The options that control the operation.</param>
        /// <param name="backend">Receives the initialized backend on success.</param>
        /// <param name="failure">Receives the initialization I/O control failure, or <see langword="null"/> on success.</param>
        /// <returns>Whether the driver was initialized.</returns>
        /// <exception cref="Win32Exception">Thrown when the operation cannot be completed.</exception>
        internal static bool TryOpen(DriverOptions options, out WindowsNativeHardwareBackend backend, out DriverIoctlFailure? failure)
        {
            backend = null;
            failure = null;

            WindowsDriverDiagnosticStore.Reset();

            var driverPath  = Path.GetFullPath(options.DriverFileName);
            var diagnostics = new WindowsDriverDiagnosticCollector(options, driverPath);

            SafeFileHandle handle = null;
            bool createdService   = false;
            bool startedService   = false;

            using var lifecycleLock = WindowsDriverLifecycleLock.Acquire();

            try
            {
                // Reject an active service or endpoint.
                DriverServiceManager.RequireStoppedOrAbsent(options.ServiceName);
                RequireAbsentDevice(options.DevicePath);

                DriverDevice.EnsureDriverExtractionPathIsSafe(driverPath);
                DriverDevice.ExtractDriver(options, driverPath);

                using (DriverDevice.OpenValidatedDriver(options, driverPath))
                {
                    StartDriverService(options, driverPath, diagnostics, out createdService);
                    startedService = true;
                }

                // Open the kernel device name. Initialize the new handle in a separate request.
                handle = SafeFileHandler.OpenSafeFileHandle(
                    options.DevicePath,
                    DesiredAccess.GenericRead | DesiredAccess.GenericWrite,
                    FileShareMode.Read | FileShareMode.Write,
                    IntPtr.Zero,
                    FileCreationDisposition.OpenExisting,
                    0,
                    IntPtr.Zero);

                if (handle.IsInvalid)
                {
                    var error = Marshal.GetLastWin32Error();

                    throw new Win32Exception(
                        error,
                        $"{nameof(SafeFileHandler.OpenSafeFileHandle)} failed for {options.DevicePath}");
                }

                backend = new WindowsNativeHardwareBackend(options, handle, driverPath, true);

                if (!DriverAPI.TryInitialize(backend, out var initializationResult, out failure))
                {
                    diagnostics.SetInitializationResult(initializationResult);
                    diagnostics.Complete(false, failure?.ToString() ?? "Driver initialization failed.");

                    CleanupFailedOpen(options, handle, driverPath, createdService, startedService);

                    backend = null;
                    return false;
                }

                diagnostics.SetInitializationResult(initializationResult);
                diagnostics.Complete(true, string.Empty);

                return true;
            }
            catch (Exception ex)
            {
                if (ex is Win32Exception win32Exception)
                {
                    diagnostics.SetNativeErrorCode(win32Exception.NativeErrorCode);

                    if (DriverServiceManager.TryGetStatus(options.ServiceName, out var serviceStatus, out var statusError))
                    {
                        diagnostics.SetServiceStatus(serviceStatus);
                    }
                    else
                    {
                        diagnostics.SetServiceStatusQueryError(statusError);
                    }
                }

                diagnostics.Complete(false, ex.FullExceptionString());

                CleanupFailedOpen(options, handle, driverPath, createdService, startedService);

                backend = null;
                failure = null;

                throw;
            }
        }

        /// <summary>
        /// Processes borrow for the Windows native hardware backend component.
        /// </summary>
        /// <param name="handle">The native handle used by the operation.</param>
        /// <returns>The value produced by borrow.</returns>
        /// <exception cref="ArgumentNullException">
        /// Thrown when <paramref name="handle"/> is <see langword="null"/>.
        /// </exception>
        internal static WindowsNativeHardwareBackend Borrow(SafeFileHandle handle)
        {
            if (handle == null)
            {
                throw new ArgumentNullException(nameof(handle));
            }

            return new WindowsNativeHardwareBackend(null, handle, string.Empty, false);
        }

        #endregion

        #region Private

        /// <summary>
        /// Confirms that the Windows control device is absent.
        /// </summary>
        /// <param name="devicePath">The object-manager path of the control device.</param>
        /// <exception cref="Win32Exception">The device exists or Windows could not confirm its absence.</exception>
        private static void RequireAbsentDevice(string devicePath)
        {
            using var probe = SafeFileHandler.OpenSafeFileHandle(
                devicePath,
                DesiredAccess.None,
                FileShareMode.All,
                IntPtr.Zero,
                FileCreationDisposition.OpenExisting,
                0,
                IntPtr.Zero);

            if (!probe.IsInvalid)
            {
                throw new Win32Exception(Win32ErrorCodes.ServiceAlreadyRunning,
                    $"A driver already owns '{devicePath}'. The loaded image was not verified.");
            }

            var error = Marshal.GetLastWin32Error();

            if (error != Win32ErrorCodes.FileNotFound && error != PathNotFound)
            {
                throw new Win32Exception(error, $"Could not verify that '{devicePath}' is absent.");
            }
        }

        /// <summary>
        /// Captures the extracted file's diagnostics. Registers and starts the driver service.
        /// </summary>
        /// <param name="options">The driver service settings.</param>
        /// <param name="driverPath">The path to the validated driver binary.</param>
        /// <param name="diagnostics">The diagnostic collector for this open attempt.</param>
        /// <param name="createdService">Whether the last attempt created a service registration.</param>
        /// <exception cref="FileNotFoundException">The driver binary does not exist.</exception>
        /// <exception cref="Win32Exception">The SCM rejected the registration or start.</exception>
        private static void StartDriverService(DriverOptions options, string driverPath,
            WindowsDriverDiagnosticCollector diagnostics, out bool createdService)
        {
            diagnostics.CaptureDriverFile();

            DriverServiceManager.InstallAndStart(options.ServiceName, options.DisplayName, driverPath, out createdService);
        }

        /// <summary>
        /// Closes the device handle. Cleans up a service created or started by this attempt.
        /// </summary>
        /// <param name="options">The driver cleanup settings.</param>
        /// <param name="handle">The device handle, if it was opened.</param>
        /// <param name="driverPath">The path to the extracted driver binary.</param>
        /// <param name="createdService">Whether the attempt created the service registration.</param>
        /// <param name="startedService">Whether the attempt started the service.</param>
        private static void CleanupFailedOpen(DriverOptions options, SafeFileHandle handle, string driverPath,
            bool createdService, bool startedService)
        {
            try
            {
                handle?.Dispose();
            }
            catch
            {
            }

            if (!createdService && !startedService)
            {
                return;
            }

            try
            {
                CleanupDriverService(options, driverPath, startedService);
            }
            catch (Exception exception)
            {
                DriverLog.Error("Windows driver cleanup failed.", exception);
            }
        }

        /// <summary>
        /// Applies the configured SCM cleanup. Attempts to remove the extracted file for a stopped or absent service.
        /// </summary>
        /// <param name="options">The driver cleanup settings.</param>
        /// <param name="driverPath">The path to the extracted driver binary.</param>
        /// <param name="mayStop">Whether this attempt may request a service stop.</param>
        private static void CleanupDriverService(DriverOptions options, string driverPath, bool mayStop = true)
        {
            if (!options.StopServiceOnDispose && !options.DeleteServiceOnDispose && !options.DeleteExtractedDriverOnDispose)
            {
                return;
            }

            if (!DriverServiceManager.TryRelease(options.ServiceName, mayStop && options.StopServiceOnDispose, options.DeleteServiceOnDispose))
            {
                DriverLog.Warn($"SCM cleanup did not complete for driver service '{options.ServiceName}'.");

                return;
            }

            if (options.DeleteExtractedDriverOnDispose)
            {
                DriverDevice.TryDeleteExtractedFile(driverPath);
            }
        }

        #endregion
    }
}
