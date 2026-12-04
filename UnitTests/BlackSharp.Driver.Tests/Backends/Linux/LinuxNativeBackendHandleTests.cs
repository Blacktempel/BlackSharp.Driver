// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Backends.Linux;
using System.Runtime.CompilerServices;

namespace BlackSharp.Driver.Tests.Backends.Linux
{
    /// <summary>
    /// Verifies native context ownership with managed destructor callbacks.
    /// </summary>
    [TestClass]
    public sealed class LinuxNativeBackendHandleTests
    {
        #region Fields

        /// <summary>
        /// Limits waits for the test's dedicated disposal workers.
        /// </summary>
        private static readonly TimeSpan s_operationTimeout = TimeSpan.FromSeconds(10);

        #endregion

        #region Public

        /// <summary>
        /// Verifies that repeated disposal destroys the supplied context exactly once.
        /// </summary>
        [TestMethod]
        public void DisposeDestroysContextExactlyOnce()
        {
            // Arrange
            int destroyCount = 0;
            var context      = new IntPtr(17);
            var received     = IntPtr.Zero;

            using var handle = new LinuxNativeBackendHandle(context, IntPtr.Zero, value =>
            {
                received = value;

                Interlocked.Increment(ref destroyCount);
            });

            // Act
            var initiallyValid = !handle.IsInvalid;

            handle.Dispose();
            handle.Dispose();

            // Assert
            Assert.IsTrue(initiallyValid);
            Assert.IsTrue(handle.IsClosed);

            Assert.AreEqual(context, received);
            Assert.AreEqual(1, destroyCount);
        }

        /// <summary>
        /// Verifies that an outstanding SafeHandle reference postpones context destruction after disposal.
        /// </summary>
        [TestMethod]
        public void AddedReferenceKeepsContextAliveUntilReleased()
        {
            // Arrange
            int destroyCount = 0;

            using var handle = new LinuxNativeBackendHandle(new IntPtr(17), IntPtr.Zero, _ =>
            {
                Interlocked.Increment(ref destroyCount);
            });

            bool addedReference = false;

            try
            {
                // Act
                handle.DangerousAddRef(ref addedReference);
                handle.Dispose();

                // Assert
                Assert.IsTrue(addedReference);

                Assert.AreEqual(0, destroyCount);
            }
            finally
            {
                if (addedReference)
                {
                    handle.DangerousRelease();
                }
            }

            // Assert
            Assert.AreEqual(1, destroyCount);

            Assert.IsTrue(handle.IsClosed);
        }

        /// <summary>
        /// Verifies that a blocked native destructor runs once, even if another disposal completes first.
        /// </summary>
        [TestMethod]
        public void ConcurrentDisposalDestroysContextExactlyOnce()
        {
            // Arrange
            int destroyCount = 0;

            using var destroyEntered = new ManualResetEventSlim();
            using var releaseDestroy = new ManualResetEventSlim();

            using var handle = new LinuxNativeBackendHandle(new IntPtr(17), IntPtr.Zero, _ =>
            {
                Interlocked.Increment(ref destroyCount);

                destroyEntered.Set();

                // Retain the first destructor invocation until the test releases its worker in finally.
                releaseDestroy.Wait();
            });

            var second = Task.CompletedTask;

            // Act
            var first = Task.Factory.StartNew(
                handle.Dispose,
                CancellationToken.None,
                TaskCreationOptions.LongRunning,
                TaskScheduler.Default);

            try
            {
                // Assert
                Assert.IsTrue(destroyEntered.Wait(s_operationTimeout));

                // Act
                second = Task.Factory.StartNew(
                    handle.Dispose,
                    CancellationToken.None,
                    TaskCreationOptions.LongRunning,
                    TaskScheduler.Default);

                var secondCompleted = second.Wait(s_operationTimeout);

                // Assert
                Assert.IsTrue(secondCompleted);

                Assert.AreEqual(1, Volatile.Read(ref destroyCount));
            }
            finally
            {
                releaseDestroy.Set();

                first.GetAwaiter().GetResult();
                second.GetAwaiter().GetResult();
            }

            // Assert
            Assert.AreEqual(1, destroyCount);

            Assert.IsTrue(handle.IsClosed);
        }

        /// <summary>
        /// Verifies that destructor exceptions are contained and repeated disposal doesn't retry destruction.
        /// </summary>
        [TestMethod]
        public void DisposeContainsDestructorExceptions()
        {
            // Arrange
            int destroyCount = 0;

            using var handle = new LinuxNativeBackendHandle(new IntPtr(17), IntPtr.Zero, _ =>
            {
                Interlocked.Increment(ref destroyCount);

                throw new InvalidOperationException("Simulated native context destruction failure.");
            });

            // Act
            handle.Dispose();
            handle.Dispose();

            // Assert
            Assert.AreEqual(1, destroyCount);

            Assert.IsTrue(handle.IsClosed);
        }

        /// <summary>
        /// Verifies that critical finalization destroys an abandoned context even if its destructor throws.
        /// </summary>
        /// <param name="throwOnDestroy">Whether the destructor throws after recording its invocation.</param>
        [TestMethod]
        [DataRow(false)]
        [DataRow(true)]
        public void FinalizationDestroysAbandonedContext(bool throwOnDestroy)
        {
            // Arrange
            int destroyCount = 0;
            var received     = IntPtr.Zero;

            var reference = CreateAbandonedHandle(context =>
            {
                received = context;

                Interlocked.Increment(ref destroyCount);

                if (throwOnDestroy)
                {
                    throw new InvalidOperationException("Simulated native context destruction failure.");
                }
            });

            // Act
            GC.Collect();
            GC.WaitForPendingFinalizers();

            // Assert
            Assert.IsFalse(reference.IsAlive);

            Assert.AreEqual(new IntPtr(17), received);
            Assert.AreEqual(1, destroyCount);
        }

        /// <summary>
        /// Verifies rejection of a zero context or a missing destructor.
        /// </summary>
        [TestMethod]
        public void ConstructorRejectsInvalidOwnershipArguments()
        {
            // Arrange
            int destroyCount = 0;

            LinuxNativeBackendHandle.DestroyDelegate destroy = _ =>
            {
                Interlocked.Increment(ref destroyCount);
            };

            // Act and assert
            Assert.Throws<ArgumentException>(() =>
            {
                new LinuxNativeBackendHandle(IntPtr.Zero, IntPtr.Zero, destroy);
            });

            Assert.Throws<ArgumentNullException>(() =>
            {
                new LinuxNativeBackendHandle(new IntPtr(17), IntPtr.Zero, null);
            });

            Assert.AreEqual(0, destroyCount);
        }

        #endregion

        #region Private

        /// <summary>
        /// Creates a context owner and returns only a weak reference to it.
        /// </summary>
        /// <param name="destroy">The destructor invoked during critical finalization.</param>
        /// <returns>A weak reference to the undisposed context owner.</returns>
        /// <remarks>
        /// Inlining is disabled so the local handle reference ends when this helper returns.
        /// </remarks>
        [MethodImpl(MethodImplOptions.NoInlining)]
        private static WeakReference CreateAbandonedHandle(LinuxNativeBackendHandle.DestroyDelegate destroy)
        {
            var handle = new LinuxNativeBackendHandle(new IntPtr(17), IntPtr.Zero, destroy);

            return new WeakReference(handle);
        }

        #endregion
    }
}
