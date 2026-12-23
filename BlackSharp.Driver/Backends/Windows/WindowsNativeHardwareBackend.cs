// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Extensions;
using BlackSharp.Core.Interop.Windows.Enums;
using BlackSharp.Core.Interop.Windows.Native;
using BlackSharp.Core.Interop.Windows.Utilities;
using BlackSharp.Core.Security;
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
using System.Diagnostics;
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
        /// The Win32 error for an unrecognized device control request.
        /// </summary>
        private const int InvalidFunction = 1;

        /// <summary>
        /// The Win32 error returned by older HAWK versions for a request that requires an initialized session.
        /// </summary>
        private const int DeviceNotReady = 21;

        /// <summary>
        /// The Win32 error for an unsupported request.
        /// </summary>
        private const int NotSupported = 50;

        /// <summary>
        /// The Win32 error for a busy device.
        /// </summary>
        private const int DeviceBusy = 170;

        /// <summary>
        /// Stores the options state associated with this instance.
        /// </summary>
        private readonly DriverOptions  _options;

        /// <summary>
        /// Stores the handle state associated with this instance.
        /// </summary>
        private readonly SafeFileHandle _handle;

        /// <summary>
        /// Indicates whether disposal closes the handle and can clean up the service.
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

            var driverPath  = WindowsDriverExtraction.ResolvePath(options);
            var diagnostics = new WindowsDriverDiagnosticCollector(options, driverPath);

            SafeFileHandle handle = null;
            bool createdService   = false;
            bool startedService   = false;

            using var lifecycleLock = WindowsDriverLifecycleLock.Acquire();

            try
            {
                using var sharedImage = TryOpenSharedDriver(options, driverPath, out handle);

                if (sharedImage == null)
                {
                    WindowsDriverExtraction.PrepareDestination(driverPath);

                    if (!TryStopExistingDriver(options))
                    {
                        throw new Win32Exception(DeviceBusy, "The active HAWK driver could not be shared. Another client is still using it.");
                    }

                    RequireAbsentDevice(options.DevicePath);

                    WindowsDriverExtraction.Extract(options, driverPath);
                    TrustedExecutablePath.EnsureTrusted(driverPath);

                    using (DriverDevice.OpenValidatedDriver(options, driverPath))
                    {
                        StartDriverService(options, driverPath, diagnostics, out createdService);
                        startedService = true;
                    }

                    handle = OpenDriverHandle(options.DevicePath);
                }
                else
                {
                    diagnostics.CaptureDriverFile();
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

                if (sharedImage != null)
                {
                    DriverLog.Info("Initialized a separate session on the running HAWK driver.");
                }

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
        /// Opens a driver control handle for read and write requests.
        /// </summary>
        /// <param name="devicePath">The object-manager path of the control device.</param>
        /// <returns>The opened handle.</returns>
        /// <exception cref="Win32Exception">Windows could not open the control device.</exception>
        private static SafeFileHandle OpenDriverHandle(string devicePath)
        {
            var handle = SafeFileHandler.OpenSafeFileHandle(
                devicePath,
                DesiredAccess.GenericRead | DesiredAccess.GenericWrite,
                FileShareMode.Read | FileShareMode.Write,
                IntPtr.Zero,
                FileCreationDisposition.OpenExisting,
                0,
                IntPtr.Zero);

            if (handle.IsInvalid)
            {
                var error = Marshal.GetLastWin32Error();

                handle.Dispose();

                throw new Win32Exception(error, $"Could not open HAWK control device '{devicePath}'.");
            }

            return handle;
        }

        /// <summary>
        /// Opens a control handle on the running HAWK service. Pins the matching driver file for session initialization.
        /// </summary>
        /// <param name="options">The service, control device and embedded resource selection.</param>
        /// <param name="driverPath">The expected absolute driver path.</param>
        /// <param name="handle">Receives the new handle when the running service matches.</param>
        /// <returns>The verified file stream, or <see langword="null"/> if sharing is unavailable.</returns>
        private static FileStream TryOpenSharedDriver(DriverOptions options, string driverPath, out SafeFileHandle handle)
        {
            handle = null;

            if (!DriverServiceManager.TryGetStatus(options.ServiceName, out var status, out _)
             || status.CurrentState != DriverServiceManager.ServiceRunning
             || status.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER)
            {
                return null;
            }

            SafeFileHandle candidate = null;
            FileStream image         = null;

            try
            {
                candidate = OpenDriverHandle(options.DevicePath);

                var registeredPath = DriverServiceManager.GetRunningKernelDriverImagePath(options.ServiceName);

                if (!WindowsDriverExtraction.MatchesRegisteredImagePath(registeredPath, driverPath))
                {
                    DriverLog.Info($"The running HAWK service uses a different image path: '{registeredPath}'.");
                    return null;
                }

                TrustedExecutablePath.EnsureTrusted(driverPath);
                image = DriverDevice.OpenValidatedDriver(options, driverPath);

                using var probe = Borrow(candidate);

                if (!DriverAPI.TryGetVersion(probe, out var runningVersion, out var failure))
                {
                    throw CreateDriverControlException("Could not read the running HAWK driver's version.", failure);
                }

                var fileVersion = FileVersionInfo.GetVersionInfo(driverPath);

                if (string.IsNullOrEmpty(fileVersion.FileVersion)
                 || runningVersion.Major != fileVersion.FileMajorPart
                 || runningVersion.Minor != fileVersion.FileMinorPart
                 || runningVersion.Patch != fileVersion.FileBuildPart)
                {
                    DriverLog.Info("The running HAWK driver's version does not match the verified driver file.");
                    return null;
                }

                handle = candidate;
                return image;
            }
            catch (Exception exception) when (exception is Win32Exception
                or IOException or UnauthorizedAccessException or InvalidOperationException or ArgumentException)
            {
                DriverLog.Info($"The running HAWK driver could not be verified for sharing: {exception.Message}");
                return null;
            }
            finally
            {
                if (handle == null)
                {
                    candidate?.Dispose();
                    image?.Dispose();
                }
            }
        }

        /// <summary>
        /// Requests a stop for an unused HAWK service.
        /// </summary>
        /// <param name="options">The service and control device to check.</param>
        /// <returns>Whether the service is stopped or absent. A busy driver returns false.</returns>
        /// <exception cref="Win32Exception">The service rejects the stop or its status cannot be verified.</exception>
        private static bool TryStopExistingDriver(DriverOptions options)
        {
            try
            {
                if (DriverServiceManager.TryGetStatus(options.ServiceName, out var status, out _))
                {
                    if (status.CurrentState == DriverServiceManager.ServiceRunning
                     && status.ServiceType == AdvApi32.SERVICE_KERNEL_DRIVER)
                    {
                        PrepareExistingDriverForStop(options.DevicePath);
                        DriverServiceManager.StopForReplacement(options.ServiceName);
                    }
                    else if (status.CurrentState == DriverServiceManager.ServiceStopPending)
                    {
                        DriverServiceManager.StopForReplacement(options.ServiceName);
                    }
                }

                DriverServiceManager.RequireStoppedOrAbsent(options.ServiceName);
                return true;
            }
            catch (Win32Exception exception) when (exception.NativeErrorCode == DeviceBusy)
            {
                return false;
            }
        }

        /// <summary>
        /// Requests idle admission control on an existing HAWK endpoint.
        /// Legacy endpoints leave the stop decision to the SCM.
        /// </summary>
        /// <param name="devicePath">The object-manager path of the HAWK control device.</param>
        /// <exception cref="Win32Exception">The endpoint cannot be identified or rejects stop preparation.</exception>
        /// <exception cref="InvalidOperationException">The endpoint returns an invalid protocol response.</exception>
        private static void PrepareExistingDriverForStop(string devicePath)
        {
            using var handle = OpenDriverHandle(devicePath);
            using var backend = Borrow(handle);

            if (!DriverAPI.TryGetVersion(backend, out _, out var versionFailure))
            {
                throw CreateDriverControlException($"Could not identify the active driver at '{devicePath}'.", versionFailure);
            }

            if (DriverAPI.TryPrepareForStop(backend, out var failure))
            {
                return;
            }

            if (failure is { NativeErrorCode: InvalidFunction or DeviceNotReady or NotSupported, IsInvalidResponse: false })
            {
                DriverLog.Info("The active HAWK driver does not support stop preparation. Requesting a normal SCM stop.");
                return;
            }

            throw CreateDriverControlException(
                $"The active HAWK driver at '{devicePath}' did not permit a stop. A hardware client may still be connected.", failure);
        }

        /// <summary>
        /// Converts a driver control failure to an exception used by startup diagnostics.
        /// </summary>
        /// <param name="message">The operation that failed.</param>
        /// <param name="failure">The control failure reported by the backend.</param>
        /// <returns>The failure with its native error code or protocol details.</returns>
        private static Exception CreateDriverControlException(string message, DriverIoctlFailure? failure)
        {
            return failure is { NativeErrorCode: > 0 } nativeFailure
                 ? new Win32Exception(nativeFailure.NativeErrorCode, $"{message} {nativeFailure}")
                 : new InvalidOperationException($"{message} {failure}");
        }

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

            if (mayStop && options.StopServiceOnDispose)
            {
                if (!TryStopExistingDriver(options))
                {
                    return;
                }

                RequireAbsentDevice(options.DevicePath);
            }

            if (!DriverServiceManager.TryReleaseStoppedService(options.ServiceName, options.DeleteServiceOnDispose))
            {
                DriverLog.Warn($"SCM cleanup did not complete for driver service '{options.ServiceName}'.");

                return;
            }

            if (options.DeleteExtractedDriverOnDispose && File.Exists(driverPath))
            {
                TrustedExecutablePath.EnsureTrusted(driverPath);
                DriverDevice.TryDeleteExtractedFile(driverPath);
            }
        }

        #endregion
    }
}
