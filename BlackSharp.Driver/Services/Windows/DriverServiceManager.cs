// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Windows.Structures;
using BlackSharp.Driver.Interop.Platform.Windows.Structures;
using System.ComponentModel;
using System.Diagnostics;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.InteropServices;
using AdvApi32 = BlackSharp.Core.Interop.Windows.Native.AdvApi32;
using Win32ErrorCodes = BlackSharp.Core.Interop.Windows.Win32ErrorCodes;

namespace BlackSharp.Driver.Services.Windows
{
    /// <summary>
    /// Manages the Windows kernel driver service registration and state.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal static class DriverServiceManager
    {
        #region Fields

        /// <summary>
        /// Identifies the service state reported after a completed stop.
        /// </summary>
        private const uint ServiceStopped = 1;

        /// <summary>
        /// Identifies the service state during a stop.
        /// </summary>
        internal const uint ServiceStopPending = 3;

        /// <summary>
        /// Identifies a running service that can accept a stop request.
        /// </summary>
        internal const uint ServiceRunning = 4;

        /// <summary>
        /// Requests the current status from the service control manager.
        /// </summary>
        private const uint ServiceControlInterrogate = 4;

        /// <summary>
        /// Grants access to send an interrogation control to a service.
        /// </summary>
        private const uint ServiceInterrogateAccess = 0x0080;

        /// <summary>
        /// Indicates that a service rejects the requested control.
        /// </summary>
        private const int ServiceCannotAcceptControl = 1061;

        /// <summary>
        /// Identifies an invalid interrogation control response with usable service status output.
        /// </summary>
        private const int ServiceInvalidControl = 1052;

        /// <summary>
        /// Indicates that the SCM has scheduled the service for deletion.
        /// </summary>
        private const int ServiceMarkedForDelete = 1072;

        /// <summary>
        /// Identifies a successful SCM query that supplied invalid configuration data.
        /// </summary>
        private const int InvalidConfigurationData = 13;

        /// <summary>
        /// Specifies the maximum configuration buffer size supported by QueryServiceConfigW.
        /// </summary>
        private const int ServiceConfigurationBufferSize = 8192;

        /// <summary>
        /// Limits retries for a registration pending deletion.
        /// </summary>
        private const int RegistrationTimeoutMilliseconds = 2500;

        /// <summary>
        /// Spaces out attempts to register the driver service.
        /// </summary>
        private const int RegistrationPollIntervalMilliseconds = 50;

        /// <summary>
        /// Specifies the timeout in milliseconds for waiting for the driver to finish stopping.
        /// </summary>
        private const int StopTimeoutMilliseconds = 2500;

        /// <summary>
        /// Spaces out service status checks while the driver is stopping.
        /// </summary>
        private const int StopPollIntervalMilliseconds = 50;

        #endregion

        #region Internal

        /// <summary>
        /// Checks that the service is absent or is a stopped kernel driver.
        /// </summary>
        /// <param name="serviceName">The driver's service name.</param>
        /// <exception cref="Win32Exception">The service state cannot be verified or the service is not stopped.</exception>
        internal static void RequireStoppedOrAbsent(string serviceName)
        {
            var stopwatch = Stopwatch.StartNew();

            // Retry the status query while a previous service registration is pending deletion.
            while (true)
            {
                if (TryGetStatus(serviceName, out var status, out var error))
                {
                    RequireStoppedDriver(serviceName, status);

                    return;
                }

                if (error == Win32ErrorCodes.ServiceDoesNotExist)
                {
                    return;
                }

                if (error != ServiceMarkedForDelete || stopwatch.ElapsedMilliseconds >= RegistrationTimeoutMilliseconds)
                {
                    throw new Win32Exception(error, $"Could not verify the state of driver service '{serviceName}'.");
                }

                Thread.Sleep(RegistrationPollIntervalMilliseconds);
            }
        }

        /// <summary>
        /// Reads the configured binary path for a running kernel driver service.
        /// </summary>
        /// <param name="serviceName">The driver's service name.</param>
        /// <returns>The binary path string reported by the service control manager.</returns>
        /// <exception cref="Win32Exception">The service state or configuration cannot be verified.</exception>
        internal static string GetRunningKernelDriverImagePath(string serviceName)
        {
            var scm = AdvApi32.OpenSCManager(null, null, AdvApi32.SC_MANAGER_CONNECT);

            if (scm == IntPtr.Zero)
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(), "OpenSCManager failed during driver configuration query.");
            }

            try
            {
                var service = AdvApi32.OpenService(scm, serviceName,
                    AdvApi32.SERVICE_QUERY_CONFIG | AdvApi32.SERVICE_QUERY_STATUS | ServiceInterrogateAccess);

                if (service == IntPtr.Zero)
                {
                    throw new Win32Exception(Marshal.GetLastWin32Error(), $"Could not open driver service '{serviceName}' for query.");
                }

                try
                {
                    RequireRunningKernelDriver(serviceName, service);
                    var binaryPath = ReadConfiguredBinaryPath(serviceName, service);
                    RequireRunningKernelDriver(serviceName, service);

                    return binaryPath;
                }
                finally
                {
                    AdvApi32.CloseServiceHandle(service);
                }
            }
            finally
            {
                AdvApi32.CloseServiceHandle(scm);
            }
        }

        /// <summary>
        /// Stops an existing kernel driver service.
        /// </summary>
        /// <param name="serviceName">The driver's service name.</param>
        /// <exception cref="Win32Exception">The service type or stopped state cannot be confirmed.</exception>
        internal static void StopForReplacement(string serviceName)
        {
            var scm = AdvApi32.OpenSCManager(null, null, AdvApi32.SC_MANAGER_CONNECT);

            if (scm == IntPtr.Zero)
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(), "OpenSCManager failed during driver replacement.");
            }

            try
            {
                var service = AdvApi32.OpenService(scm, serviceName,
                    AdvApi32.SERVICE_QUERY_STATUS | AdvApi32.SERVICE_STOP | ServiceInterrogateAccess);

                if (service == IntPtr.Zero)
                {
                    var error = Marshal.GetLastWin32Error();

                    if (error == Win32ErrorCodes.ServiceDoesNotExist)
                    {
                        return;
                    }

                    throw new Win32Exception(error, $"Could not open driver service '{serviceName}' for replacement.");
                }

                try
                {
                    if (!TryGetStatus(service, out var status, out var error))
                    {
                        throw new Win32Exception(error, $"Could not verify the state of driver service '{serviceName}'.");
                    }

                    if (status.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER)
                    {
                        throw new Win32Exception(ServiceInvalidControl,
                            $"Service '{serviceName}' is not a kernel driver service.");
                    }

                    switch (status.CurrentState)
                    {
                        case ServiceStopped:
                        {
                            return;
                        }
                        case ServiceStopPending:
                        {
                            if (WaitForStoppedService(service, true, out error))
                            {
                                return;
                            }
                        } break;
                        case ServiceRunning:
                        {
                            if (TryStop(service, out error))
                            {
                                return;
                            }
                        } break;
                        default:
                        {
                            throw new Win32Exception(ServiceCannotAcceptControl,
                                $"Driver service '{serviceName}' cannot be stopped for replacement in state {status.CurrentState}.");
                        }
                    }

                    throw new Win32Exception(error, $"Could not stop driver service '{serviceName}' for replacement.");
                }
                finally
                {
                    AdvApi32.CloseServiceHandle(service);
                }
            }
            finally
            {
                AdvApi32.CloseServiceHandle(scm);
            }
        }

        /// <summary>
        /// Registers or updates a stopped kernel driver service. Starts that service.
        /// </summary>
        /// <param name="serviceName">The service's internal name.</param>
        /// <param name="displayName">The service's display name.</param>
        /// <param name="driverFullPath">The path to the driver binary.</param>
        /// <param name="createdService">Whether the last attempt created a service registration.</param>
        /// <exception cref="FileNotFoundException">The driver binary does not exist.</exception>
        /// <exception cref="Win32Exception">The SCM rejected the registration or start.</exception>
        internal static void InstallAndStart(string serviceName, string displayName, string driverFullPath, out bool createdService)
        {
            createdService = false;

            if (!File.Exists(driverFullPath))
            {
                throw new FileNotFoundException("Driver file was not found.", driverFullPath);
            }

            var stopwatch = Stopwatch.StartNew();

            // Retry registration when the SCM still holds a record marked for deletion.
            while (true)
            {
                try
                {
                    InstallAndStartOnce(serviceName, displayName, driverFullPath, out createdService);

                    return;
                }
                catch (Win32Exception exception) when (exception.NativeErrorCode == ServiceMarkedForDelete)
                {
                    createdService = false;

                    if (stopwatch.ElapsedMilliseconds >= RegistrationTimeoutMilliseconds)
                    {
                        throw new Win32Exception(ServiceMarkedForDelete,
                            $"Driver service '{serviceName}' is marked for deletion. The driver must stop and all service handles must close.");
                    }

                    Thread.Sleep(RegistrationPollIntervalMilliseconds);
                }
            }
        }

        /// <summary>
        /// Confirms that the service is stopped or absent. Optionally deletes the stopped registration.
        /// </summary>
        /// <param name="serviceName">The service's internal name.</param>
        /// <param name="deleteService">Whether to delete a stopped service registration.</param>
        /// <returns>Whether the service is stopped or absent and any requested deletion succeeded.</returns>
        internal static bool TryReleaseStoppedService(string serviceName, bool deleteService)
        {
            var scm = AdvApi32.OpenSCManager(null, null, AdvApi32.SC_MANAGER_CONNECT);
            if (scm == IntPtr.Zero)
            {
                return false;
            }

            try
            {
                var access = AdvApi32.SERVICE_QUERY_STATUS | ServiceInterrogateAccess;

                if (deleteService)
                {
                    access |= AdvApi32.SERVICE_DELETE;
                }

                var service = AdvApi32.OpenService(scm, serviceName, access);

                if (service == IntPtr.Zero)
                {
                    return Marshal.GetLastWin32Error() == Win32ErrorCodes.ServiceDoesNotExist;
                }

                try
                {
                    if (!IsStopped(service))
                    {
                        return false;
                    }

                    // Mark the stopped registration for deletion if requested.
                    return !deleteService
                        || AdvApi32.DeleteService(service)
                        || Marshal.GetLastWin32Error() == ServiceMarkedForDelete;
                }
                finally
                {
                    AdvApi32.CloseServiceHandle(service);
                }
            }
            finally
            {
                AdvApi32.CloseServiceHandle(scm);
            }
        }

        /// <summary>
        /// Queries the service control manager for the driver's service state.
        /// </summary>
        /// <param name="serviceName">The service's internal name.</param>
        /// <param name="status">Receives the status reported by Windows.</param>
        /// <param name="error">Receives the Win32 error for a failed SCM call.</param>
        /// <returns>Whether Windows supplied a service status.</returns>
        internal static bool TryGetStatus(string serviceName, out ServiceStatus status, out int error)
        {
            status = default;

            var scm = AdvApi32.OpenSCManager(null, null, AdvApi32.SC_MANAGER_CONNECT);
            if (scm == IntPtr.Zero)
            {
                error = Marshal.GetLastWin32Error();

                return false;
            }

            try
            {
                var service = AdvApi32.OpenService(scm, serviceName, AdvApi32.SERVICE_QUERY_STATUS | ServiceInterrogateAccess);
                if (service == IntPtr.Zero)
                {
                    error = Marshal.GetLastWin32Error();

                    return false;
                }

                try
                {
                    return TryGetStatus(service, out status, out error);
                }
                finally
                {
                    AdvApi32.CloseServiceHandle(service);
                }
            }
            finally
            {
                AdvApi32.CloseServiceHandle(scm);
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Requires the open service to report a running kernel driver state.
        /// </summary>
        /// <param name="serviceName">The driver's service name.</param>
        /// <param name="service">The open SCM service handle.</param>
        /// <exception cref="Win32Exception">The service cannot confirm that it is a running kernel driver.</exception>
        private static void RequireRunningKernelDriver(string serviceName, IntPtr service)
        {
            if (!TryGetStatus(service, out var status, out var error))
            {
                throw new Win32Exception(error, $"Could not verify the state of driver service '{serviceName}'.");
            }

            if (status.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER)
            {
                throw new Win32Exception(error != 0 ? error : ServiceInvalidControl,
                    $"Service '{serviceName}' is not a kernel driver service.");
            }

            if (status.CurrentState != ServiceRunning)
            {
                throw new Win32Exception(error != 0 ? error : Win32ErrorCodes.ServiceNotActive,
                    $"Driver service '{serviceName}' is not running.");
            }
        }

        /// <summary>
        /// Copies the configured binary path from the service configuration buffer.
        /// </summary>
        /// <param name="serviceName">The driver's service name.</param>
        /// <param name="service">The open SCM service handle.</param>
        /// <returns>The configured path as returned by the SCM.</returns>
        /// <exception cref="Win32Exception">The configuration query fails or the result is invalid.</exception>
        private static string ReadConfiguredBinaryPath(string serviceName, IntPtr service)
        {
            var buffer = Marshal.AllocHGlobal(ServiceConfigurationBufferSize);

            try
            {
                if (!AdvApi32.QueryServiceConfig(service, buffer, ServiceConfigurationBufferSize, out _))
                {
                    throw new Win32Exception(Marshal.GetLastWin32Error(), $"Could not query driver service '{serviceName}' configuration.");
                }

                var configuration = Marshal.PtrToStructure<ServiceConfigurationHeader>(buffer);
                var binaryPath    = Marshal.PtrToStringUni(configuration.BinaryPathName);

                if (configuration.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER || string.IsNullOrWhiteSpace(binaryPath))
                {
                    throw new Win32Exception(InvalidConfigurationData, $"Service '{serviceName}' has no usable kernel driver binary path.");
                }

                return binaryPath;
            }
            finally
            {
                Marshal.FreeHGlobal(buffer);
            }
        }

        /// <summary>
        /// Creates or reconfigures a stopped service. Starts it on the same SCM handle.
        /// </summary>
        /// <param name="serviceName">The service's internal name.</param>
        /// <param name="displayName">The service's display name.</param>
        /// <param name="driverFullPath">The path to the driver binary.</param>
        /// <param name="createdService">Whether a new service was registered.</param>
        /// <exception cref="Win32Exception">An SCM call failed.</exception>
        private static void InstallAndStartOnce(string serviceName, string displayName, string driverFullPath,
            out bool createdService)
        {
            createdService = false;

            var scm = AdvApi32.OpenSCManager(null, null, AdvApi32.SC_MANAGER_CREATE_SERVICE | AdvApi32.SC_MANAGER_CONNECT);

            if (scm == IntPtr.Zero)
            {
                throw new Win32Exception(Marshal.GetLastWin32Error(), "OpenSCManager failed");
            }

            try
            {
                var service = AdvApi32.OpenService(scm, serviceName,
                    AdvApi32.SERVICE_QUERY_STATUS
                  | AdvApi32.SERVICE_CHANGE_CONFIG
                  | AdvApi32.SERVICE_START
                  | ServiceInterrogateAccess);

                if (service != IntPtr.Zero)
                {
                    try
                    {
                        if (!TryGetStatus(service, out var status, out var error))
                        {
                            throw new Win32Exception(error, $"Could not verify the state of driver service '{serviceName}'.");
                        }

                        RequireStoppedDriver(serviceName, status);
                        UpdateExistingServiceConfig(service, displayName, driverFullPath);

                        Start(service, serviceName);
                    }
                    finally
                    {
                        AdvApi32.CloseServiceHandle(service);
                    }

                    return;
                }

                var lastError = Marshal.GetLastWin32Error();

                if (lastError != Win32ErrorCodes.ServiceDoesNotExist)
                {
                    throw new Win32Exception(lastError, "OpenService failed");
                }

                service = AdvApi32.CreateService(
                    scm,
                    serviceName,
                    displayName,
                    AdvApi32.SERVICE_START | AdvApi32.SERVICE_QUERY_STATUS,
                    AdvApi32.SERVICE_KERNEL_DRIVER,
                    AdvApi32.SERVICE_DEMAND_START,
                    AdvApi32.SERVICE_ERROR_NORMAL,
                    driverFullPath,
                    null,
                    IntPtr.Zero,
                    null,
                    null,
                    null);

                if (service == IntPtr.Zero)
                {
                    throw new Win32Exception(Marshal.GetLastWin32Error(), "CreateService failed");
                }

                createdService = true;

                try
                {
                    Start(service, serviceName);
                }
                finally
                {
                    AdvApi32.CloseServiceHandle(service);
                }
            }
            finally
            {
                AdvApi32.CloseServiceHandle(scm);
            }
        }

        /// <summary>
        /// Starts the driver service through the supplied SCM handle.
        /// </summary>
        /// <param name="service">The open SCM service handle.</param>
        /// <param name="serviceName">The service's internal name.</param>
        /// <exception cref="Win32Exception">The SCM did not start a new instance.</exception>
        private static void Start(IntPtr service, string serviceName)
        {
            if (!AdvApi32.StartService(service, 0, null))
            {
                var error = Marshal.GetLastWin32Error();

                throw new Win32Exception(error, error == Win32ErrorCodes.ServiceAlreadyRunning
                    ? $"Driver service '{serviceName}' is already running. The loaded image was not verified."
                    : $"StartService failed for driver service '{serviceName}'.");
            }
        }

        /// <summary>
        /// Requires the SCM status to describe a stopped kernel driver.
        /// </summary>
        /// <param name="serviceName">The service's internal name.</param>
        /// <param name="status">The status reported by the SCM.</param>
        /// <exception cref="Win32Exception">The service is active, changing state or not a kernel driver.</exception>
        private static void RequireStoppedDriver(string serviceName, ServiceStatus status)
        {
            if (status.CurrentState != ServiceStopped)
            {
                throw new Win32Exception(Win32ErrorCodes.ServiceAlreadyRunning,
                    $"Driver service '{serviceName}' is active or changing state. The loaded image was not verified.");
            }

            if (status.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER)
            {
                throw new Win32Exception(ServiceInvalidControl,
                    $"Service '{serviceName}' is not a kernel driver service.");
            }
        }

        /// <summary>
        /// Requests a stop and checks the resulting driver state.
        /// </summary>
        /// <param name="service">The open service handle.</param>
        /// <param name="error">Receives the Win32 error if the stop fails.</param>
        /// <returns>Whether the service is stopped.</returns>
        private static bool TryStop(IntPtr service, out int error)
        {
            var stopRequested = TryControlService(service, AdvApi32.SERVICE_CONTROL_STOP, out var status, out error);

            if (error == Win32ErrorCodes.ServiceNotActive || (stopRequested && status.CurrentState == ServiceStopped))
            {
                return true;
            }

            if (!stopRequested && error != ServiceCannotAcceptControl)
            {
                return false;
            }

            return WaitForStoppedService(service, stopRequested, out error);
        }

        /// <summary>
        /// Checks whether the service is stopped.
        /// </summary>
        /// <param name="service">The open service handle.</param>
        /// <returns>Whether the SCM reported a stopped or inactive service.</returns>
        private static bool IsStopped(IntPtr service)
        {
            return TryGetStatus(service, out var status, out var error)
                && (status.CurrentState == ServiceStopped || error == Win32ErrorCodes.ServiceNotActive);
        }

        /// <summary>
        /// Polls the service control manager for a completed driver stop.
        /// </summary>
        /// <param name="service">The open service handle.</param>
        /// <param name="stopRequested">Whether a stop was accepted or is pending.</param>
        /// <param name="error">Receives the Win32 error if the service does not stop.</param>
        /// <returns>Whether the SCM reported a stopped or inactive service.</returns>
        private static bool WaitForStoppedService(IntPtr service, bool stopRequested, out int error)
        {
            var stopwatch = Stopwatch.StartNew();

            // Read the service state on each poll. Request a stop if the service becomes ready for one.
            while (stopwatch.ElapsedMilliseconds < StopTimeoutMilliseconds)
            {
                if (!TryGetStatus(service, out var serviceStatus, out error))
                {
                    return false;
                }

                if (serviceStatus.CurrentState == ServiceStopped || error == Win32ErrorCodes.ServiceNotActive)
                {
                    return true;
                }

                if (serviceStatus.CurrentState == ServiceRunning && !stopRequested)
                {
                    if (serviceStatus.ServiceType != AdvApi32.SERVICE_KERNEL_DRIVER)
                    {
                        error = ServiceInvalidControl;

                        return false;
                    }

                    stopRequested = TryControlService(service, AdvApi32.SERVICE_CONTROL_STOP, out serviceStatus, out error);

                    if (error == Win32ErrorCodes.ServiceNotActive || (stopRequested && serviceStatus.CurrentState == ServiceStopped))
                    {
                        return true;
                    }

                    if (!stopRequested && error != ServiceCannotAcceptControl)
                    {
                        return false;
                    }
                }

                Thread.Sleep(StopPollIntervalMilliseconds);
            }

            error = Win32ErrorCodes.Timeout;

            return false;
        }

        /// <summary>
        /// Retrieves status through the service interrogation control.
        /// </summary>
        /// <param name="service">The open service handle.</param>
        /// <param name="status">Receives the status reported by Windows.</param>
        /// <param name="error">Receives the Win32 error when the interrogation fails.</param>
        /// <returns>Whether the control result allows the status to be read.</returns>
        private static bool TryGetStatus(IntPtr service, out ServiceStatus status, out int error)
        {
            var succeeded = TryControlService(service, ServiceControlInterrogate, out status, out error);

            // These control errors can also carry a service status.
            return succeeded
                || error == ServiceInvalidControl
                || error == ServiceCannotAcceptControl
                || error == Win32ErrorCodes.ServiceNotActive;
        }

        /// <summary>
        /// Calls the published Core interop import with a typed service status on the stack.
        /// </summary>
        /// <param name="service">The open service handle.</param>
        /// <param name="control">The control code to send.</param>
        /// <param name="status">The returned service status.</param>
        /// <param name="error">The Win32 error when the control fails.</param>
        /// <returns><see langword="true"/> when the control succeeds.</returns>
        private static unsafe bool TryControlService(IntPtr service, uint control, out ServiceStatus status, out int error)
        {
            var nativeStatus = default(ServiceStatus);
            var result       = AdvApi32.ControlService(service, control, (IntPtr)(&nativeStatus));

            error  = result ? 0 : Marshal.GetLastWin32Error();
            status = nativeStatus;

            return result;
        }

        /// <summary>
        /// Updates existing service config.
        /// </summary>
        /// <param name="service">The service used by the operation.</param>
        /// <param name="displayName">The display name used by the operation.</param>
        /// <param name="driverFullPath">The driver full path used by the operation.</param>
        /// <exception cref="Win32Exception">Thrown when the operation cannot be completed.</exception>
        private static void UpdateExistingServiceConfig(IntPtr service, string displayName, string driverFullPath)
        {
            if (AdvApi32.ChangeServiceConfig(
                service,
                AdvApi32.SERVICE_NO_CHANGE,
                AdvApi32.SERVICE_NO_CHANGE,
                AdvApi32.SERVICE_NO_CHANGE,
                driverFullPath,
                null,
                IntPtr.Zero,
                null,
                null,
                null,
                displayName))
            {
                return;
            }

            throw new Win32Exception(Marshal.GetLastWin32Error(), "ChangeServiceConfig failed");
        }

        #endregion
    }
}
