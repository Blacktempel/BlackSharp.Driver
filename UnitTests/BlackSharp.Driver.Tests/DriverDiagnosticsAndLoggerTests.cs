// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Logging;
using BlackSharp.Driver.Diagnostics.Windows;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Logging;
using BlackSharp.Driver.Models;

namespace BlackSharp.Driver.Tests
{
    /// <summary>
    /// Verifies managed driver diagnostics and their logging integration.
    /// </summary>
    [TestClass]
    public sealed class DriverDiagnosticsAndLoggerTests
    {
        #region Public

        /// <summary>
        /// Verifies that the event query remains anchored to the failed attempt when exported later.
        /// </summary>
        [TestMethod]
        public void EventQueryUsesDriverOpenTimestamps()
        {
            // Arrange
            var startedUtc   = new DateTimeOffset(2026, 10, 18, 12, 0, 0, TimeSpan.Zero);
            var completedUtc = startedUtc.AddSeconds(3);

            // Act
            var query = WindowsDriverDiagnosticCollector.CreateEventQuery(startedUtc, completedUtc);

            // Assert
            StringAssert.Contains(query, "2026-10-18T11:59:58.0000000Z");
            StringAssert.Contains(query, "2026-10-18T12:01:03.0000000Z");
        }

        /// <summary>
        /// Verifies that publishing replaces the stored diagnostic and resetting clears it.
        /// </summary>
        [TestMethod]
        public void DiagnosticStorePublishesLatestDiagnosticAndClearsItOnReset()
        {
            // Arrange
            var original = WindowsDriverDiagnosticStore.Last;
            var first    = new DriverOpenDiagnostic();
            var second   = new DriverOpenDiagnostic();

            try
            {
                // Act
                WindowsDriverDiagnosticStore.Publish(first);
                var firstPublished = WindowsDriverDiagnosticStore.Last;

                WindowsDriverDiagnosticStore.Publish(second);
                var secondPublished = WindowsDriverDiagnosticStore.Last;

                WindowsDriverDiagnosticStore.Reset();
                var afterReset = WindowsDriverDiagnosticStore.Last;

                // Assert
                Assert.AreSame(first, firstPublished);
                Assert.AreSame(second, secondPublished);
                Assert.IsNull(afterReset);
            }
            finally
            {
                WindowsDriverDiagnosticStore.Publish(original);
            }
        }

        /// <summary>
        /// Verifies capture and retrieval of every diagnostic value using a simulated backend.
        /// </summary>
        [TestMethod]
        public void DiagnosticModelsPreserveCapturedValues()
        {
            var now = DateTimeOffset.UtcNow;

            var memory = new WindowsMemoryDiagnostic
            {
                TimestampUtc           = now,
                CommitTotalBytes       = 1,
                CommitLimitBytes       = 2,
                CommitPeakBytes        = 3,
                PhysicalAvailableBytes = 4,
                KernelPagedBytes       = 5,
                KernelNonpagedBytes    = 6,
            };

            var codeIntegrity = new WindowsCodeIntegrityDiagnostic
            {
                QueryStatus                 = 1,
                Options                     = 2,
                Enabled                     = true,
                TestSigningEnabled          = true,
                UmciEnabled                 = true,
                HvciKernelModeEnabled       = true,
                HvciKernelModeAuditEnabled  = true,
                HvciStrictModeEnabled       = true,
            };

            var security = new WindowsSecurityPolicyDiagnostic
            {
                SecureBootEnabled = true,
                SecureBootSource  = "test",
                WdacQueryStatus   = 3,
                WdacLockdownState = 4,
                WdacMode          = "audit",
            };

            var diagnostic = new DriverOpenDiagnostic
            {
                StartedUtc              = now,
                CompletedUtc            = now.AddSeconds(1),
                ServiceName             = "HAWK",
                DriverPath              = "HAWK.sys",
                ExpectedHash            = "expected",
                ActualHash              = "actual",
                Succeeded               = true,
                Error                   = "none",
                NativeErrorCode         = 1450,
                ServiceCurrentState     = 1,
                ServiceWin32ExitCode    = 1450,
                ServiceSpecificExitCode = 0,
                InitializationResult    = new DriverInitializationResult(),
                MemoryBefore            = memory,
                MemoryAfter             = memory,
                Signature               = new WindowsSignatureDiagnostic(),
                CodeIntegrity           = codeIntegrity,
                SecurityPolicy          = security,
                CodeIntegrityEvents     = new[] { "code" },
                SystemEvents            = new[] { "system" },
                CollectionErrors        = new[] { "collection" },
            };

            Assert.AreEqual(now, diagnostic.StartedUtc);
            Assert.AreEqual(now.AddSeconds(1), diagnostic.CompletedUtc);
            Assert.AreEqual("HAWK", diagnostic.ServiceName);
            Assert.AreEqual("HAWK.sys", diagnostic.DriverPath);
            Assert.AreEqual("expected", diagnostic.ExpectedHash);
            Assert.AreEqual("actual", diagnostic.ActualHash);

            Assert.IsTrue(diagnostic.Succeeded);

            Assert.AreEqual("none", diagnostic.Error);
            Assert.AreEqual(1450, diagnostic.NativeErrorCode);
            Assert.AreEqual(1u, diagnostic.ServiceCurrentState);
            Assert.AreEqual(1450u, diagnostic.ServiceWin32ExitCode);
            Assert.AreEqual(0u, diagnostic.ServiceSpecificExitCode);

            Assert.IsTrue(diagnostic.InitializationResult.HasValue);

            Assert.AreSame(memory, diagnostic.MemoryBefore);
            Assert.AreSame(memory, diagnostic.MemoryAfter);

            Assert.IsNotNull(diagnostic.Signature);

            Assert.AreSame(codeIntegrity, diagnostic.CodeIntegrity);
            Assert.AreSame(security, diagnostic.SecurityPolicy);

            Assert.AreEqual("code", diagnostic.CodeIntegrityEvents.Single());
            Assert.AreEqual("system", diagnostic.SystemEvents.Single());
            Assert.AreEqual("collection", diagnostic.CollectionErrors.Single());

            Assert.AreEqual(now, memory.TimestampUtc);
            Assert.AreEqual(1ul, memory.CommitTotalBytes);
            Assert.AreEqual(2ul, memory.CommitLimitBytes);
            Assert.AreEqual(3ul, memory.CommitPeakBytes);
            Assert.AreEqual(4ul, memory.PhysicalAvailableBytes);
            Assert.AreEqual(5ul, memory.KernelPagedBytes);
            Assert.AreEqual(6ul, memory.KernelNonpagedBytes);
            Assert.AreEqual(1, codeIntegrity.QueryStatus);
            Assert.AreEqual(2u, codeIntegrity.Options);

            Assert.IsTrue(codeIntegrity.Enabled);
            Assert.IsTrue(codeIntegrity.TestSigningEnabled);
            Assert.IsTrue(codeIntegrity.UmciEnabled);
            Assert.IsTrue(codeIntegrity.HvciKernelModeEnabled);
            Assert.IsTrue(codeIntegrity.HvciKernelModeAuditEnabled);
            Assert.IsTrue(codeIntegrity.HvciStrictModeEnabled);
            Assert.IsTrue(security.SecureBootEnabled);

            Assert.AreEqual("test", security.SecureBootSource);
            Assert.AreEqual(3, security.WdacQueryStatus);
            Assert.AreEqual(4u, security.WdacLockdownState);
            Assert.AreEqual("audit", security.WdacMode);
        }

        /// <summary>
        /// Verifies that driver diagnostics use the Core logger for persistence.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void CoreLoggerPersistsDriverLogOutput()
        {
            // Arrange
            var originalLevel = DriverLog.LogLevel;

            var filePath = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N") + ".log");

            try
            {
                // Act
                DriverLog.ConfigureFilePath(filePath);
                DriverLog.LogLevel = LogLevel.Trace;

                foreach (LogLevel level in Enum.GetValues(typeof(LogLevel)))
                {
                    DriverLog.Log(level, level.ToString());
                }

                DriverLog.Error("with exception", new InvalidOperationException("test"));

                // Assert
                Assert.IsTrue(File.Exists(filePath));

                StringAssert.Contains(File.ReadAllText(filePath), "with exception");
                StringAssert.Contains(File.ReadAllText(filePath), "Info:");
            }
            finally
            {
                DriverLog.ConfigureFilePath(null);
                DriverLog.LogLevel = originalLevel;

                if (File.Exists(filePath))
                {
                    File.Delete(filePath);
                }
            }
        }

        /// <summary>
        /// Verifies that changing the driver log destination keeps file entries separated.
        /// </summary>
        [TestMethod]
        [DoNotParallelize]
        public void DriverLogDestinationsKeepIndependentEntries()
        {
            // Arrange
            var originalLevel = DriverLog.LogLevel;

            var firstPath  = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N") + ".log");
            var secondPath = Path.Combine(Path.GetTempPath(), Guid.NewGuid().ToString("N") + ".log");

            try
            {
                // Act
                DriverLog.LogLevel = LogLevel.Info;
                DriverLog.ConfigureFilePath(firstPath);

                DriverLog.Info("First logger only");

                DriverLog.ConfigureFilePath(secondPath);
                DriverLog.Info("Second logger only");

                // Assert
                var firstContent  = File.ReadAllText(firstPath);
                var secondContent = File.ReadAllText(secondPath);

                StringAssert.Contains(firstContent, "First logger only");
                Assert.IsFalse(firstContent.Contains("Second logger only", StringComparison.Ordinal));

                StringAssert.Contains(secondContent, "Second logger only");
                Assert.IsFalse(secondContent.Contains("First logger only", StringComparison.Ordinal));
            }
            finally
            {
                DriverLog.ConfigureFilePath(null);
                DriverLog.LogLevel = originalLevel;

                File.Delete(firstPath);
                File.Delete(secondPath);
            }
        }

        #endregion
    }
}
