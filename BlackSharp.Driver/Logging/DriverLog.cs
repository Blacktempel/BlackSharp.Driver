// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Logging;
using BlackSharp.Driver.Models;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Logging
{
    /// <summary>
    /// Provides a logging entry point for diagnostics emitted by the driver assembly.
    /// </summary>
    public static class DriverLog
    {
        #region Fields

        /// <summary>
        /// Names the driver assembly's diagnostic file.
        /// </summary>
        public const string LogFileName = "driver.log";

        /// <summary>
        /// Names the separate file for failed native I/O control requests.
        /// </summary>
        public const string IoctlLogFileName = "driver-ioctl.log";

        /// <summary>
        /// Limits each I/O control log generation to five mebibytes.
        /// </summary>
        private const long IoctlMaximumFileSizeBytes = 5 * 1024 * 1024;

        /// <summary>
        /// Retains three older I/O control log generations.
        /// </summary>
        private const int IoctlRetainedFileCount = 3;

        /// <summary>
        /// Protects changes to the driver log destination.
        /// </summary>
        private static readonly object s_syncRoot = new();

        /// <summary>
        /// Stores the Core logger owned by the driver assembly.
        /// </summary>
        private static Logger s_logger = new(GetDefaultFilePath(), LogLevel.Error);

        /// <summary>
        /// Stores the rotating logger used for opted-in I/O control failure diagnostics.
        /// </summary>
        private static Logger s_ioctlLogger = CreateIoctlLogger(GetDefaultIoctlFilePath());

        /// <summary>
        /// Controls whether individual failed I/O control requests are written to the dedicated file.
        /// </summary>
        private static bool s_ioctlLoggingEnabled = false;

        #endregion

        #region Properties

        /// <summary>
        /// Gets the Core logger owned by the driver assembly.
        /// </summary>
        public static Logger Logger => Volatile.Read(ref s_logger);

        /// <summary>
        /// Gets the dedicated I/O control failure logger.
        /// </summary>
        public static Logger IoctlLogger => Volatile.Read(ref s_ioctlLogger);

        /// <summary>
        /// Gets or sets whether individual I/O control failures are logged. Disabled by default.
        /// </summary>
        public static bool IoctlLoggingEnabled
        {
            get => Volatile.Read(ref s_ioctlLoggingEnabled);
            set => Volatile.Write(ref s_ioctlLoggingEnabled, value);
        }

        /// <summary>
        /// Gets or sets the minimum severity, including after the driver is opened.
        /// </summary>
        public static LogLevel LogLevel
        {
            get => Logger.LogLevel;
            set => Logger.LogLevel = value;
        }

        #endregion

        #region Public

        /// <summary>
        /// Selects the driver diagnostic file; <see langword="null"/> restores the standalone default.
        /// </summary>
        /// <param name="filePath">The destination file, or <see langword="null"/> for the default.</param>
        public static void ConfigureFilePath(string filePath)
        {
            if (filePath != null && string.IsNullOrWhiteSpace(filePath))
            {
                throw new ArgumentException("A log file path must not be empty.", nameof(filePath));
            }

            var destination = filePath == null ? GetDefaultFilePath() : Path.GetFullPath(filePath);

            lock (s_syncRoot)
            {
                var comparison = PlatformOperatingSystem.IsWindows()
                    ? StringComparison.OrdinalIgnoreCase
                    : StringComparison.Ordinal;

                if (!string.Equals(s_logger.FilePath, destination, comparison))
                {
                    Volatile.Write(ref s_logger, new Logger(destination, s_logger.LogLevel));
                }

                var ioctlDestination = Path.Combine(Path.GetDirectoryName(destination), IoctlLogFileName);

                if (!string.Equals(s_ioctlLogger.FilePath, ioctlDestination, comparison))
                {
                    Volatile.Write(ref s_ioctlLogger, CreateIoctlLogger(ioctlDestination));
                }
            }
        }

        /// <summary>
        /// Records an individual I/O control failure only when dedicated logging is enabled.
        /// </summary>
        /// <param name="failure">The failed control request metadata.</param>
        public static void LogIoctlFailure(DriverIoctlFailure failure)
        {
            if (IoctlLoggingEnabled)
            {
                IoctlLogger.Log(LogLevel.Error, "IOCTL", failure.ToString());
            }
        }

        /// <summary>
        /// Processes trace for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Trace(string message)
        {
            LogCore(LogLevel.Trace, message, null);
        }

        /// <summary>
        /// Processes debug for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Debug(string message)
        {
            LogCore(LogLevel.Debug, message, null);
        }

        /// <summary>
        /// Processes info for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Info(string message)
        {
            LogCore(LogLevel.Info, message, null);
        }

        /// <summary>
        /// Processes warn for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Warn(string message)
        {
            LogCore(LogLevel.Warn, message, null);
        }

        /// <summary>
        /// Processes error for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Error(string message)
        {
            LogCore(LogLevel.Error, message, null);
        }

        /// <summary>
        /// Processes error for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        /// <param name="exception">The exception that describes the reported failure.</param>
        public static void Error(string message, Exception exception)
        {
            LogCore(LogLevel.Error, message, exception);
        }

        /// <summary>
        /// Processes fatal for the driver log component.
        /// </summary>
        /// <param name="message">The message used by the operation.</param>
        public static void Fatal(string message)
        {
            LogCore(LogLevel.Fatal, message, null);
        }

        /// <summary>
        /// Processes log for the driver log component.
        /// </summary>
        /// <param name="level">The level used by the operation.</param>
        /// <param name="message">The message used by the operation.</param>
        public static void Log(LogLevel level, string message)
        {
            LogCore(level, message, null);
        }

        /// <summary>
        /// Processes log for the driver log component.
        /// </summary>
        /// <param name="level">The level used by the operation.</param>
        /// <param name="message">The message used by the operation.</param>
        /// <param name="exception">The exception that describes the reported failure.</param>
        public static void Log(LogLevel level, string message, Exception exception)
        {
            LogCore(level, message, exception);
        }

        #endregion

        #region Private

        /// <summary>
        /// Resolves the standalone driver log destination.
        /// </summary>
        /// <returns>The default file path.</returns>
        private static string GetDefaultFilePath()
        {
            var directory = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);

            if (string.IsNullOrWhiteSpace(directory))
            {
                directory = AppContext.BaseDirectory;
            }

            return Path.Combine(directory, "BlackSharp", "Logs", LogFileName);
        }

        /// <summary>
        /// Resolves the standalone I/O control log destination.
        /// </summary>
        /// <returns>The default I/O control log file path.</returns>
        private static string GetDefaultIoctlFilePath()
        {
            return Path.Combine(Path.GetDirectoryName(GetDefaultFilePath()), IoctlLogFileName);
        }

        /// <summary>
        /// Creates an I/O control failure logger with file-size and retention settings.
        /// </summary>
        /// <param name="filePath">The destination file path.</param>
        /// <returns>The configured logger.</returns>
        private static Logger CreateIoctlLogger(string filePath)
        {
            return new Logger(filePath, LogLevel.Error, IoctlMaximumFileSizeBytes, IoctlRetainedFileCount);
        }

        /// <summary>
        /// Writes through the configured driver logger.
        /// </summary>
        /// <param name="level">The severity of the diagnostic.</param>
        /// <param name="message">The diagnostic message.</param>
        /// <param name="exception">The related exception, if any.</param>
        private static void LogCore(LogLevel level, string message, Exception exception)
        {
            Logger.Log(level, string.Empty, message, exception);
        }

        #endregion
    }
}
