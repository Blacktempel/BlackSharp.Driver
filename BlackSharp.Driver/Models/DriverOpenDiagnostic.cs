// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Structures;

namespace BlackSharp.Driver.Models
{
    /// <summary>
    /// Represents diagnostics captured around the most recent Windows driver open attempt.
    /// </summary>
    public sealed class DriverOpenDiagnostic
    {
        #region Properties

        /// <summary>
        /// Gets the UTC timestamp at which the open attempt started.
        /// </summary>
        public DateTimeOffset StartedUtc { get; internal set; }

        /// <summary>
        /// Gets the UTC timestamp at which diagnostic capture completed.
        /// </summary>
        public DateTimeOffset CompletedUtc { get; internal set; }

        /// <summary>
        /// Gets the driver service name used by the attempt.
        /// </summary>
        public string ServiceName { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the absolute path of the driver file used by the attempt.
        /// </summary>
        public string DriverPath { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the expected SHA3-512 driver hash.
        /// </summary>
        public string ExpectedHash { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the actual SHA3-512 hash of the extracted driver file.
        /// </summary>
        public string ActualHash { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets a value indicating whether the driver open attempt succeeded.
        /// </summary>
        public bool Succeeded { get; internal set; }

        /// <summary>
        /// Gets the complete exception text retained for a failed open attempt.
        /// </summary>
        public string Error { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the native error code associated with the failed open attempt, when available.
        /// </summary>
        public int? NativeErrorCode { get; internal set; }

        /// <summary>
        /// Gets the service state reported by the service control manager after a failed start.
        /// </summary>
        public uint? ServiceCurrentState { get; internal set; }

        /// <summary>
        /// Gets the service's exit code reported after a failed start.
        /// </summary>
        public uint? ServiceWin32ExitCode { get; internal set; }

        /// <summary>
        /// Gets the service-specific exit code reported after a failed start.
        /// </summary>
        public uint? ServiceSpecificExitCode { get; internal set; }

        /// <summary>
        /// Gets the error code when querying the service state failed.
        /// </summary>
        public int? ServiceStatusQueryErrorCode { get; internal set; }

        /// <summary>
        /// Gets the structured HAWK initialization result when the initialization IOCTL was reached.
        /// </summary>
        public DriverInitializationResult? InitializationResult { get; internal set; }

        /// <summary>
        /// Gets the system memory snapshot captured before service startup.
        /// </summary>
        public WindowsMemoryDiagnostic MemoryBefore { get; internal set; }

        /// <summary>
        /// Gets the system memory snapshot captured immediately after the open attempt.
        /// </summary>
        public WindowsMemoryDiagnostic MemoryAfter { get; internal set; }

        /// <summary>
        /// Gets the Authenticode and signer diagnostic.
        /// </summary>
        public WindowsSignatureDiagnostic Signature { get; internal set; }

        /// <summary>
        /// Gets the native Windows code-integrity diagnostic.
        /// </summary>
        public WindowsCodeIntegrityDiagnostic CodeIntegrity { get; internal set; }

        /// <summary>
        /// Gets the native Windows security-policy diagnostic.
        /// </summary>
        public WindowsSecurityPolicyDiagnostic SecurityPolicy { get; internal set; }

        /// <summary>
        /// Gets matching Code Integrity event XML records.
        /// </summary>
        public IReadOnlyList<string> CodeIntegrityEvents { get; internal set; } = Array.Empty<string>();

        /// <summary>
        /// Gets matching HAWK System event XML records.
        /// </summary>
        public IReadOnlyList<string> SystemEvents { get; internal set; } = Array.Empty<string>();

        /// <summary>
        /// Gets non-fatal errors encountered while collecting diagnostics.
        /// </summary>
        public IReadOnlyList<string> CollectionErrors { get; internal set; } = Array.Empty<string>();

        #endregion
    }

    /// <summary>
    /// Represents a native Windows memory and kernel-pool snapshot.
    /// </summary>
    public sealed class WindowsMemoryDiagnostic
    {
        #region Properties

        /// <summary>
        /// Gets the UTC timestamp associated with the snapshot.
        /// </summary>
        public DateTimeOffset TimestampUtc { get; internal set; }

        /// <summary>
        /// Gets the current committed virtual memory in bytes.
        /// </summary>
        public ulong CommitTotalBytes { get; internal set; }

        /// <summary>
        /// Gets the commit limit in bytes.
        /// </summary>
        public ulong CommitLimitBytes { get; internal set; }

        /// <summary>
        /// Gets the peak committed virtual memory in bytes.
        /// </summary>
        public ulong CommitPeakBytes { get; internal set; }

        /// <summary>
        /// Gets the available physical memory in bytes.
        /// </summary>
        public ulong PhysicalAvailableBytes { get; internal set; }

        /// <summary>
        /// Gets the total paged-pool usage in bytes.
        /// </summary>
        public ulong KernelPagedBytes { get; internal set; }

        /// <summary>
        /// Gets the total nonpaged-pool usage in bytes.
        /// </summary>
        public ulong KernelNonpagedBytes { get; internal set; }

        #endregion
    }

    /// <summary>
    /// Represents Authenticode, signer, and certificate-chain diagnostics for the extracted driver.
    /// </summary>
    public sealed class WindowsSignatureDiagnostic
    {
        #region Properties

        /// <summary>
        /// Gets a value indicating whether WinVerifyTrust completed.
        /// </summary>
        public bool WinVerifyTrustCompleted { get; internal set; }

        /// <summary>
        /// Gets the WinVerifyTrust result code.
        /// </summary>
        public int WinVerifyTrustStatus { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether WinVerifyTrust accepted the file.
        /// </summary>
        public bool IsTrusted { get; internal set; }

        /// <summary>
        /// Gets the leaf signer subject.
        /// </summary>
        public string SignerSubject { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the leaf signer issuer.
        /// </summary>
        public string SignerIssuer { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the leaf signer thumbprint.
        /// </summary>
        public string SignerThumbprint { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the leaf signer validity start in UTC.
        /// </summary>
        public DateTime? SignerNotBeforeUtc { get; internal set; }

        /// <summary>
        /// Gets the leaf signer validity end in UTC.
        /// </summary>
        public DateTime? SignerNotAfterUtc { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether the managed certificate-chain build succeeded.
        /// </summary>
        public bool ChainBuildSucceeded { get; internal set; }

        /// <summary>
        /// Gets the managed certificate-chain status descriptions.
        /// </summary>
        public IReadOnlyList<string> ChainStatus { get; internal set; } = Array.Empty<string>();

        /// <summary>
        /// Gets the managed certificate-chain elements ordered from leaf to root.
        /// </summary>
        public IReadOnlyList<string> ChainElements { get; internal set; } = Array.Empty<string>();

        #endregion
    }

    /// <summary>
    /// Represents native SystemCodeIntegrityInformation returned by Windows.
    /// </summary>
    public sealed class WindowsCodeIntegrityDiagnostic
    {
        #region Properties

        /// <summary>
        /// Gets the native query status.
        /// </summary>
        public int QueryStatus { get; internal set; }

        /// <summary>
        /// Gets the raw code-integrity option flags.
        /// </summary>
        public uint Options { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether kernel code integrity is enabled.
        /// </summary>
        public bool Enabled { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether test signing is enabled.
        /// </summary>
        public bool TestSigningEnabled { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether user-mode code integrity is enabled.
        /// </summary>
        public bool UmciEnabled { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether HVCI kernel-mode code integrity is enabled.
        /// </summary>
        public bool HvciKernelModeEnabled { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether HVCI kernel-mode code integrity is in audit mode.
        /// </summary>
        public bool HvciKernelModeAuditEnabled { get; internal set; }

        /// <summary>
        /// Gets a value indicating whether HVCI strict mode is enabled.
        /// </summary>
        public bool HvciStrictModeEnabled { get; internal set; }

        #endregion
    }

    /// <summary>
    /// Represents native Secure Boot and Windows Lockdown Policy diagnostics.
    /// </summary>
    public sealed class WindowsSecurityPolicyDiagnostic
    {
        #region Properties

        /// <summary>
        /// Gets the Secure Boot state, or <see langword="null"/> when it could not be determined.
        /// </summary>
        public bool? SecureBootEnabled { get; internal set; }

        /// <summary>
        /// Gets the source used to determine Secure Boot state.
        /// </summary>
        public string SecureBootSource { get; internal set; } = string.Empty;

        /// <summary>
        /// Gets the HRESULT returned by WldpGetLockdownPolicy.
        /// </summary>
        public int WdacQueryStatus { get; internal set; }

        /// <summary>
        /// Gets the raw Windows Lockdown Policy flags.
        /// </summary>
        public uint WdacLockdownState { get; internal set; }

        /// <summary>
        /// Gets the interpreted Windows Lockdown Policy mode.
        /// </summary>
        public string WdacMode { get; internal set; } = string.Empty;

        #endregion
    }
}
