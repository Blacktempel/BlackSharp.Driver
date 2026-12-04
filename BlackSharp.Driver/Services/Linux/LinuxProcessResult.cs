// SPDX-License-Identifier: MPL-2.0

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Contains the captured result of a completed Linux process.
    /// </summary>
    internal sealed class LinuxProcessResult
    {
        #region Constructor

        /// <summary>
        /// Initializes a new instance of the <see cref="LinuxProcessResult"/> class.
        /// </summary>
        /// <param name="exitCode">The process exit code.</param>
        /// <param name="standardOutput">The captured standard output.</param>
        /// <param name="standardError">The captured standard error.</param>
        public LinuxProcessResult(int exitCode, string standardOutput, string standardError)
        {
            ExitCode       = exitCode;
            StandardOutput = standardOutput;
            StandardError  = standardError;
        }

        #endregion

        #region Properties

        /// <summary>
        /// Gets the process exit code.
        /// </summary>
        public int ExitCode { get; }

        /// <summary>
        /// Gets the captured standard output.
        /// </summary>
        public string StandardOutput { get; }

        /// <summary>
        /// Gets the captured standard error.
        /// </summary>
        public string StandardError { get; }

        /// <summary>
        /// Gets the combined standard output and standard error.
        /// </summary>
        public string CombinedOutput => string.IsNullOrWhiteSpace(StandardError)
            ? StandardOutput
            : StandardOutput + Environment.NewLine + StandardError;

        #endregion
    }
}
