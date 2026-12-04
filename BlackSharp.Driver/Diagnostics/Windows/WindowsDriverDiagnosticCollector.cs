// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Extensions;
using BlackSharp.Core.Interop.Windows.Native;
using BlackSharp.Core.Interop.Windows.Structures;
using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Interop.Platform.Windows.Structures;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.InteropServices;
using System.Security.Cryptography.X509Certificates;

namespace BlackSharp.Driver.Diagnostics.Windows
{
    /// <summary>
    /// Captures native Windows diagnostics around one driver open attempt.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal sealed class WindowsDriverDiagnosticCollector
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="WindowsDriverDiagnosticCollector"/> class.
        /// </summary>
        /// <param name="options">The options that control the driver open attempt.</param>
        /// <param name="driverPath">The absolute path of the extracted driver.</param>
        internal WindowsDriverDiagnosticCollector(DriverOptions options, string driverPath)
        {
            _diagnostic = new DriverOpenDiagnostic
            {
                StartedUtc   = DateTimeOffset.UtcNow,
                ServiceName  = options.ServiceName,
                DriverPath   = driverPath,
                ExpectedHash = options.ExpectedDriverHash ?? string.Empty,
            };

            Capture(DiagnosticStep.MemoryBefore);
            Capture(DiagnosticStep.CodeIntegrity);

            _diagnostic.SecurityPolicy = new WindowsSecurityPolicyDiagnostic();

            Capture(DiagnosticStep.SecureBoot);
            Capture(DiagnosticStep.WDAC);
        }

        #endregion

        #region Fields

        /// <summary>
        /// Defines the maximum number of relevant event records retained per channel.
        /// </summary>
        private const int MaximumRelevantEvents = 32;

        /// <summary>
        /// Defines the maximum number of records scanned per channel within one attempt's time range.
        /// </summary>
        private const int MaximumScannedEvents  = 2048;

        /// <summary>
        /// Includes events committed shortly after the driver start returned.
        /// </summary>
        private static readonly TimeSpan EventCompletionGracePeriod = TimeSpan.FromMinutes(1);

        /// <summary>
        /// Stores non-fatal collection errors encountered by this instance.
        /// </summary>
        private readonly List<string>          _collectionErrors = new();

        /// <summary>
        /// Stores the diagnostic assembled by this instance.
        /// </summary>
        private readonly DriverOpenDiagnostic _diagnostic;

        #endregion

        #region Internal

        /// <summary>
        /// Captures hash and Authenticode information for the extracted file.
        /// </summary>
        internal void CaptureDriverFile()
        {
            Capture(DiagnosticStep.DriverHash);

            _diagnostic.Signature = new WindowsSignatureDiagnostic();

            Capture(DiagnosticStep.WinVerifyTrust);
            Capture(DiagnosticStep.Signer);
        }

        /// <summary>
        /// Retains the structured HAWK initialization result.
        /// </summary>
        /// <param name="result">The result returned by the initialization IOCTL.</param>
        internal void SetInitializationResult(DriverInitializationResult result)
        {
            _diagnostic.InitializationResult = result;
        }

        /// <summary>
        /// Stores the native Win32 error code reported by the driver operation.
        /// </summary>
        /// <param name="errorCode">The native Win32 error code.</param>
        internal void SetNativeErrorCode(int errorCode)
        {
            _diagnostic.NativeErrorCode = errorCode;
        }

        /// <summary>
        /// Retains the SCM status captured immediately after a failed service start.
        /// </summary>
        /// <param name="status">The status supplied by Windows.</param>
        internal void SetServiceStatus(ServiceStatus status)
        {
            _diagnostic.ServiceCurrentState        = status.CurrentState;
            _diagnostic.ServiceWin32ExitCode       = status.Win32ExitCode;
            _diagnostic.ServiceSpecificExitCode    = status.ServiceSpecificExitCode;
        }

        /// <summary>
        /// Stores the native error returned by the service status query.
        /// </summary>
        /// <param name="errorCode">The native Win32 error code.</param>
        internal void SetServiceStatusQueryError(int errorCode)
        {
            _diagnostic.ServiceStatusQueryErrorCode = errorCode;
        }

        /// <summary>
        /// Completes and publishes the diagnostic.
        /// </summary>
        /// <param name="succeeded">Whether the open attempt succeeded.</param>
        /// <param name="error">The complete exception text for a failed attempt.</param>
        internal void Complete(bool succeeded, string error)
        {
            _diagnostic.Succeeded    = succeeded;
            _diagnostic.Error        = error ?? string.Empty;
            _diagnostic.CompletedUtc = DateTimeOffset.UtcNow;

            Capture(DiagnosticStep.MemoryAfter);

            _diagnostic.CollectionErrors = _collectionErrors.ToArray();

            RefreshEvents(_diagnostic);

            WindowsDriverDiagnosticStore.Publish(_diagnostic);
        }

        /// <summary>
        /// Refreshes events from the original driver-open interval, including records committed after the initial capture.
        /// </summary>
        /// <param name="diagnostic">The completed driver-open diagnostic.</param>
        internal static void RefreshEvents(DriverOpenDiagnostic diagnostic)
        {
            if (diagnostic == null || diagnostic.CompletedUtc < diagnostic.StartedUtc)
            {
                return;
            }

            lock (diagnostic)
            {
                var errors = diagnostic.CollectionErrors
                    .Where(value => !value.StartsWith("CodeIntegrityEvents:", StringComparison.Ordinal)
                                 && !value.StartsWith("SystemEvents:", StringComparison.Ordinal))
                    .ToList();

                try
                {
                    diagnostic.CodeIntegrityEvents = QueryEvents(
                        "Microsoft-Windows-CodeIntegrity/Operational",
                        diagnostic.StartedUtc,
                        diagnostic.CompletedUtc,
                        diagnostic.DriverPath,
                        Path.GetFileName(diagnostic.DriverPath),
                        diagnostic.ServiceName);
                }
                catch (Exception ex)
                {
                    errors.Add("CodeIntegrityEvents: " + ex.FullExceptionString());
                }

                try
                {
                    diagnostic.SystemEvents = QueryEvents(
                        "System",
                        diagnostic.StartedUtc,
                        diagnostic.CompletedUtc,
                        diagnostic.ServiceName,
                        Path.GetFileName(diagnostic.DriverPath));
                }
                catch (Exception ex)
                {
                    errors.Add("SystemEvents: " + ex.FullExceptionString());
                }

                diagnostic.CollectionErrors = errors.ToArray();
            }
        }

        /// <summary>
        /// Creates an event query with timestamps around the driver-open attempt.
        /// </summary>
        /// <param name="startedUtc">The start of the driver-open attempt.</param>
        /// <param name="completedUtc">The end of the driver-open attempt.</param>
        /// <returns>The Windows Event Log XPath query with start and end timestamp filters.</returns>
        internal static string CreateEventQuery(DateTimeOffset startedUtc, DateTimeOffset completedUtc)
        {
            var start = startedUtc.AddSeconds(-2).UtcDateTime.ToString("yyyy-MM-ddTHH:mm:ss.fffffffZ", System.Globalization.CultureInfo.InvariantCulture);
            var end   = completedUtc.Add(EventCompletionGracePeriod).UtcDateTime.ToString("yyyy-MM-ddTHH:mm:ss.fffffffZ", System.Globalization.CultureInfo.InvariantCulture);

            return "*[System[TimeCreated[@SystemTime >= '" + start + "' and @SystemTime <= '" + end + "']]]";
        }

        #endregion

        #region Private

        /// <summary>
        /// Runs one diagnostic step and records collection failures.
        /// </summary>
        /// <param name="step">The diagnostic to collect.</param>
        private void Capture(DiagnosticStep step)
        {
            try
            {
                switch (step)
                {
                    case DiagnosticStep.MemoryBefore:
                        _diagnostic.MemoryBefore = CaptureMemory();
                        break;
                    case DiagnosticStep.MemoryAfter:
                        _diagnostic.MemoryAfter = CaptureMemory();
                        break;
                    case DiagnosticStep.CodeIntegrity:
                        _diagnostic.CodeIntegrity = CaptureCodeIntegrity();
                        break;
                    case DiagnosticStep.SecureBoot:
                        CaptureSecureBoot(_diagnostic.SecurityPolicy);
                        break;
                    case DiagnosticStep.WDAC:
                        CaptureWdac(_diagnostic.SecurityPolicy);
                        break;
                    case DiagnosticStep.DriverHash:
                        _diagnostic.ActualHash = DriverDevice.ComputeHash(_diagnostic.DriverPath);
                        break;
                    case DiagnosticStep.WinVerifyTrust:
                        CaptureWinTrust(_diagnostic.Signature, _diagnostic.DriverPath);
                        break;
                    case DiagnosticStep.Signer:
                        CaptureSigner(_diagnostic.Signature, _diagnostic.DriverPath);
                        break;
                }
            }
            catch (Exception ex)
            {
                var name = step is DiagnosticStep.WinVerifyTrust or DiagnosticStep.Signer
                    ? "DriverSignature." + step
                    : step.ToString();

                _collectionErrors.Add(name + ": " + ex.FullExceptionString());
            }
        }

        /// <summary>
        /// Captures one system memory and kernel-pool snapshot.
        /// </summary>
        /// <returns>The captured memory diagnostic.</returns>
        private static WindowsMemoryDiagnostic CaptureMemory()
        {
            var information = new PerformanceInformation
            {
                Size = (uint)Marshal.SizeOf<PerformanceInformation>(),
            };

            if (!PsApi.GetPerformanceInfo(ref information, information.Size))
            {
                throw new System.ComponentModel.Win32Exception(
                    Marshal.GetLastWin32Error(),
                    nameof(PsApi.GetPerformanceInfo) + " failed.");
            }

            var pageSize = information.PageSize.ToUInt64();

            return new WindowsMemoryDiagnostic
            {
                TimestampUtc           = DateTimeOffset.UtcNow,
                CommitTotalBytes       = MultiplyPages(information.CommitTotal, pageSize),
                CommitLimitBytes       = MultiplyPages(information.CommitLimit, pageSize),
                CommitPeakBytes        = MultiplyPages(information.CommitPeak, pageSize),
                PhysicalAvailableBytes = MultiplyPages(information.PhysicalAvailable, pageSize),
                KernelPagedBytes       = MultiplyPages(information.KernelPaged, pageSize),
                KernelNonpagedBytes    = MultiplyPages(information.KernelNonpaged, pageSize),
            };
        }

        /// <summary>
        /// Captures SystemCodeIntegrityInformation through NtQuerySystemInformation.
        /// </summary>
        /// <returns>The captured code-integrity diagnostic.</returns>
        private static WindowsCodeIntegrityDiagnostic CaptureCodeIntegrity()
        {
            var information = new SystemCodeIntegrityInformation
            {
                Length = (uint)Marshal.SizeOf<SystemCodeIntegrityInformation>(),
            };

            var status = NTDLL.NtQuerySystemInformation(
                SystemCodeIntegrityInformationClass,
                ref information,
                information.Length,
                out _);

            var options = information.Options;

            return new WindowsCodeIntegrityDiagnostic
            {
                QueryStatus                = status,
                Options                    = options,
                Enabled                    = HasFlag(options, CodeIntegrityOptionEnabled),
                TestSigningEnabled         = HasFlag(options, CodeIntegrityOptionTestSign),
                UmciEnabled                = HasFlag(options, CodeIntegrityOptionUmciEnabled),
                HvciKernelModeEnabled      = HasFlag(options, CodeIntegrityOptionHvciKmciEnabled),
                HvciKernelModeAuditEnabled = HasFlag(options, CodeIntegrityOptionHvciKmciAuditModeEnabled),
                HvciStrictModeEnabled      = HasFlag(options, CodeIntegrityOptionHvciKmciStrictModeEnabled),
            };
        }

        /// <summary>
        /// Captures Secure Boot state through the native registry API.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to populate.</param>
        private static void CaptureSecureBoot(WindowsSecurityPolicyDiagnostic diagnostic)
        {
            uint secureBootValue     = 0u;
            uint secureBootValueSize = (uint)sizeof(uint);

            diagnostic.SecureBootSource =
                @"HKLM\SYSTEM\CurrentControlSet\Control\SecureBoot\State\UEFISecureBootEnabled";

            var registryStatus = AdvApi32.RegGetValue(
                HKeyLocalMachine,
                @"SYSTEM\CurrentControlSet\Control\SecureBoot\State",
                "UEFISecureBootEnabled",
                RegistryValueTypeDword,
                out _,
                out secureBootValue,
                ref secureBootValueSize);

            if (registryStatus == 0)
            {
                diagnostic.SecureBootEnabled = secureBootValue != 0;
            }
            else if (registryStatus != ErrorFileNotFound)
            {
                throw new System.ComponentModel.Win32Exception(
                    registryStatus,
                    nameof(AdvApi32.RegGetValue) + " failed for UEFISecureBootEnabled.");
            }
        }

        /// <summary>
        /// Captures global Windows Lockdown Policy state through WLDP.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to populate.</param>
        private static void CaptureWdac(WindowsSecurityPolicyDiagnostic diagnostic)
        {
            var hostInformation = new WldpHostInformation
            {
                Revision = WldpHostInformationRevision,
                HostID   = WldpHostIDGlobal,
            };

            var queryStatus = Wldp.WldpGetLockdownPolicy(ref hostInformation, out var lockdownState, 0);

            diagnostic.WdacQueryStatus   = queryStatus;
            diagnostic.WdacLockdownState = lockdownState;
            diagnostic.WdacMode          = InterpretWdacMode(queryStatus, lockdownState);
        }

        /// <summary>
        /// Captures Authenticode verification state.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to populate.</param>
        /// <param name="filePath">The file path used by the operation.</param>
        private static void CaptureWinTrust(WindowsSignatureDiagnostic diagnostic, string filePath)
        {
            var trustStatus = VerifyWinTrust(filePath);

            diagnostic.WinVerifyTrustCompleted = true;
            diagnostic.WinVerifyTrustStatus    = trustStatus;
            diagnostic.IsTrusted               = trustStatus == 0;
        }

        /// <summary>
        /// Captures the embedded Authenticode signer and managed certificate chain.
        /// </summary>
        /// <param name="diagnostic">The diagnostic to populate.</param>
        /// <param name="filePath">The file path used by the operation.</param>
        private static void CaptureSigner(WindowsSignatureDiagnostic diagnostic, string filePath)
        {
#pragma warning disable SYSLIB0026, SYSLIB0057 // Required for Authenticode signer extraction on all target frameworks.
            using (var certificate = X509Certificate.CreateFromSignedFile(filePath))
#pragma warning restore SYSLIB0026, SYSLIB0057

            using (var signer = new X509Certificate2(certificate))
            using (var chain = new X509Chain())
            {
                chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;

                var chainBuildSucceeded = chain.Build(signer);
                var chainStatus = chain.ChainStatus
                    .Select(status => status.Status + ": " + (status.StatusInformation ?? string.Empty).Trim())
                    .ToArray();
                var chainElements = chain.ChainElements
                    .Cast<X509ChainElement>()
                    .Select(element =>
                        "Subject=" + element.Certificate.Subject
                      + "; Issuer=" + element.Certificate.Issuer
                      + "; Thumbprint=" + NormalizeThumbprint(element.Certificate.Thumbprint))
                    .ToArray();

                diagnostic.SignerSubject       = signer.Subject;
                diagnostic.SignerIssuer        = signer.Issuer;
                diagnostic.SignerThumbprint    = NormalizeThumbprint(signer.Thumbprint);
                diagnostic.SignerNotBeforeUtc  = signer.NotBefore.ToUniversalTime();
                diagnostic.SignerNotAfterUtc   = signer.NotAfter.ToUniversalTime();
                diagnostic.ChainBuildSucceeded = chainBuildSucceeded;
                diagnostic.ChainStatus         = chainStatus;
                diagnostic.ChainElements       = chainElements;
            }
        }

        /// <summary>
        /// Verifies the Authenticode signature using the Windows trust provider.
        /// </summary>
        /// <param name="filePath">The file path used by the operation.</param>
        /// <returns>The WinVerifyTrust status code.</returns>
        private static int VerifyWinTrust(string filePath)
        {
            var fileInfo = new WinTrustFileInfo
            {
                Size     = (uint)Marshal.SizeOf<WinTrustFileInfo>(),
                FilePath = filePath,
            };

            var fileInfoPointer = Marshal.AllocHGlobal(Marshal.SizeOf<WinTrustFileInfo>());

            try
            {
                Marshal.StructureToPtr(fileInfo, fileInfoPointer, false);

                var trustData = new WinTrustData
                {
                    Size             = (uint)Marshal.SizeOf<WinTrustData>(),
                    UiChoice         = WinTrustUiNone,
                    RevocationChecks = WinTrustRevokeWholeChain,
                    UnionChoice      = WinTrustChoiceFile,
                    File             = fileInfoPointer,
                    StateAction      = WinTrustStateActionVerify,
                };

                var action = s_winTrustActionGenericVerifyV2;
                var result = WinTrust.WinVerifyTrust(IntPtr.Zero, ref action, ref trustData);

                trustData.StateAction = WinTrustStateActionClose;

                _ = WinTrust.WinVerifyTrust(IntPtr.Zero, ref action, ref trustData);

                return unchecked((int)result);
            }
            finally
            {
                Marshal.DestroyStructure<WinTrustFileInfo>(fileInfoPointer);
                Marshal.FreeHGlobal(fileInfoPointer);
            }
        }

        /// <summary>
        /// Queries event XML from one Windows event-log channel for an absolute attempt interval.
        /// </summary>
        /// <param name="channel">The channel used by the operation.</param>
        /// <param name="startedUtc">The start of the driver-open attempt.</param>
        /// <param name="completedUtc">The end of the driver-open attempt.</param>
        /// <param name="matchValues">Values used to identify relevant records.</param>
        /// <returns>The matching event XML records.</returns>
        private static IReadOnlyList<string> QueryEvents(
            string channel,
            DateTimeOffset startedUtc,
            DateTimeOffset completedUtc,
            params string[] matchValues)
        {
            var query = CreateEventQuery(startedUtc, completedUtc);

            var queryHandle = WevtApi.EvtQuery(
                IntPtr.Zero,
                channel,
                query,
                EvtQueryChannelPath | EvtQueryForwardDirection);

            if (queryHandle == IntPtr.Zero)
            {
                throw new System.ComponentModel.Win32Exception(
                    Marshal.GetLastWin32Error(),
                    nameof(WevtApi.EvtQuery) + " failed for " + channel + ".");
            }

            try
            {
                var result  = new List<string>();
                var handles = new IntPtr[16];
                int scanned = 0;

                while (result.Count < MaximumRelevantEvents && scanned < MaximumScannedEvents)
                {
                    if (!WevtApi.EvtNext(queryHandle, handles.Length, handles, 0, 0, out var returned))
                    {
                        var error = Marshal.GetLastWin32Error();

                        if (error == ErrorNoMoreItems)
                        {
                            break;
                        }

                        throw new System.ComponentModel.Win32Exception(error, nameof(WevtApi.EvtNext) + " failed.");
                    }

                    for (int index = 0; index < returned; ++index)
                    {
                        var eventHandle = handles[index];

                        try
                        {
                            if (scanned < MaximumScannedEvents && result.Count < MaximumRelevantEvents)
                            {
                                ++scanned;

                                var xml = RenderEventXml(eventHandle);

                                if (matchValues.Any(value =>
                                    !string.IsNullOrWhiteSpace(value)
                                 && xml.IndexOf(value, StringComparison.OrdinalIgnoreCase) >= 0))
                                {
                                    result.Add(xml);
                                }
                            }
                        }
                        finally
                        {
                            WevtApi.EvtClose(eventHandle);
                            handles[index] = IntPtr.Zero;
                        }
                    }
                }

                return result;
            }
            finally
            {
                WevtApi.EvtClose(queryHandle);
            }
        }

        /// <summary>
        /// Renders one event record as XML.
        /// </summary>
        /// <param name="eventHandle">The event handle used by the operation.</param>
        /// <returns>The rendered event XML.</returns>
        private static string RenderEventXml(IntPtr eventHandle)
        {
            if (!WevtApi.EvtRender(IntPtr.Zero, eventHandle, EvtRenderEventXml, 0, IntPtr.Zero, out var required, out _)
             && Marshal.GetLastWin32Error() != ErrorInsufficientBuffer)
            {
                throw new System.ComponentModel.Win32Exception(
                    Marshal.GetLastWin32Error(),
                    nameof(WevtApi.EvtRender) + " size query failed.");
            }

            var buffer = Marshal.AllocHGlobal(required);

            try
            {
                if (!WevtApi.EvtRender(IntPtr.Zero, eventHandle, EvtRenderEventXml, required, buffer, out _, out _))
                {
                    throw new System.ComponentModel.Win32Exception(
                        Marshal.GetLastWin32Error(),
                        nameof(WevtApi.EvtRender) + " failed.");
                }

                return Marshal.PtrToStringUni(buffer) ?? string.Empty;
            }
            finally
            {
                Marshal.FreeHGlobal(buffer);
            }
        }

        /// <summary>
        /// Interprets Windows Lockdown Policy flags as a stable report value.
        /// </summary>
        /// <param name="queryStatus">The HRESULT returned by the query.</param>
        /// <param name="state">The raw lockdown state.</param>
        /// <returns>The interpreted mode.</returns>
        private static string InterpretWdacMode(int queryStatus, uint state)
        {
            if (queryStatus < 0)
            {
                return "QueryFailed";
            }

            if ((state & WldpLockdownDefinedFlag) == 0)
            {
                return "Undefined";
            }

            if ((state & WldpLockdownConfigCiAuditFlag) != 0
             || (state & WldpLockdownAuditFlag) != 0)
            {
                return "Audit";
            }

            if ((state & WldpLockdownConfigCiFlag) != 0
             || (state & WldpLockdownUmciEnforceFlag) != 0)
            {
                return "Enforce";
            }

            return "Off";
        }

        /// <summary>
        /// Determines whether a native bit flag is set.
        /// </summary>
        private static bool HasFlag(uint value, uint flag)
        {
            return (value & flag) == flag;
        }

        /// <summary>
        /// Converts a native page count into bytes.
        /// </summary>
        private static ulong MultiplyPages(UIntPtr pages, ulong pageSize)
        {
            return checked(pages.ToUInt64() * pageSize);
        }

        /// <summary>
        /// Normalizes a certificate thumbprint for stable comparison and reporting.
        /// </summary>
        private static string NormalizeThumbprint(string thumbprint)
        {
            return string.IsNullOrWhiteSpace(thumbprint)
                 ? string.Empty
                 : thumbprint.Replace(" ", string.Empty)
                    .Replace(":", string.Empty)
                    .ToUpperInvariant();
        }

        private const int ErrorFileNotFound       = 2;
        private const int ErrorInsufficientBuffer = 122;
        private const int ErrorNoMoreItems        = 259;

        private static readonly IntPtr HKeyLocalMachine = new(unchecked((int)0x80000002));

        private const uint RegistryValueTypeDword = 0x00000010;

        private const int EvtQueryChannelPath      = 0x1;
        private const int EvtQueryForwardDirection = 0x100;
        private const int EvtRenderEventXml        = 1;

        private const int SystemCodeIntegrityInformationClass = 103;

        private const uint CodeIntegrityOptionEnabled                      = 0x0001;
        private const uint CodeIntegrityOptionTestSign                     = 0x0002;
        private const uint CodeIntegrityOptionUmciEnabled                  = 0x0004;
        private const uint CodeIntegrityOptionHvciKmciEnabled              = 0x0400;
        private const uint CodeIntegrityOptionHvciKmciAuditModeEnabled     = 0x0800;
        private const uint CodeIntegrityOptionHvciKmciStrictModeEnabled    = 0x1000;

        private const uint WldpHostInformationRevision = 1;
        private const uint WldpHostIDGlobal             = 1;
        private const uint WldpLockdownDefinedFlag      = 0x80000000;
        private const uint WldpLockdownConfigCiFlag     = 0x00000001;
        private const uint WldpLockdownConfigCiAuditFlag = 0x00000002;
        private const uint WldpLockdownUmciEnforceFlag  = 0x00000004;
        private const uint WldpLockdownAuditFlag        = 0x00000008;

        private const uint WinTrustChoiceFile        = 1;
        private const uint WinTrustRevokeWholeChain  = 1;
        private const uint WinTrustStateActionClose  = 2;
        private const uint WinTrustStateActionVerify = 1;
        private const uint WinTrustUiNone            = 2;

        private static readonly Guid s_winTrustActionGenericVerifyV2 =
            new("00AAC56B-CD44-11d0-8CC2-00C04FC295EE");

        #endregion

        #region Nested Types

        /// <summary>
        /// Identifies the individual stages of driver diagnostics.
        /// </summary>
        private enum DiagnosticStep
        {
            /// <summary>
            /// Captures memory usage at the start of the open attempt.
            /// </summary>
            MemoryBefore,

            /// <summary>
            /// Captures memory usage at completion.
            /// </summary>
            MemoryAfter,

            /// <summary>
            /// Reads Windows code integrity options.
            /// </summary>
            CodeIntegrity,

            /// <summary>
            /// Reads the Secure Boot registry value.
            /// </summary>
            SecureBoot,

            /// <summary>
            /// Queries the Windows Lockdown Policy.
            /// </summary>
            WDAC,

            /// <summary>
            /// Computes the hash of the extracted driver.
            /// </summary>
            DriverHash,

            /// <summary>
            /// Verifies the driver's Authenticode signature.
            /// </summary>
            WinVerifyTrust,

            /// <summary>
            /// Reads the driver's signer and certificate chain.
            /// </summary>
            Signer,
        }

        #endregion
    }
}
