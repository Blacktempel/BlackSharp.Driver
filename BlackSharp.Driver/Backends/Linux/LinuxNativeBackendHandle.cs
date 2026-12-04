// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Backends.Linux
{
    /// <summary>
    /// Owns a Linux native backend context together with its loaded library.
    /// </summary>
    internal sealed class LinuxNativeBackendHandle : SafeHandle
    {
        #region Constructor

        /// <summary>
        /// Takes ownership of a native context and its library reference.
        /// </summary>
        /// <param name="context">The nonzero context returned by native backend creation.</param>
        /// <param name="libraryHandle">The library reference to release after destroying the context, or zero.</param>
        /// <param name="destroy">The native function that destroys the context.</param>
        /// <exception cref="ArgumentException">
        /// <paramref name="context"/> is zero.
        /// </exception>
        /// <exception cref="ArgumentNullException">
        /// <paramref name="destroy"/> is null.
        /// </exception>
        internal LinuxNativeBackendHandle(IntPtr context, IntPtr libraryHandle, DestroyDelegate destroy)
            : base(IntPtr.Zero, true)
        {
            if (context == IntPtr.Zero)
            {
                throw new ArgumentException("A native backend context is required.", nameof(context));
            }

            _destroy       = destroy ?? throw new ArgumentNullException(nameof(destroy));
            _libraryHandle = libraryHandle;

            SetHandle(context);
        }

        #endregion

        #region Fields

        /// <summary>
        /// Retains the native context destructor until the owned context is released.
        /// </summary>
        private readonly DestroyDelegate _destroy;

        /// <summary>
        /// Stores the loaded library reference that contains the context destructor.
        /// </summary>
        private readonly IntPtr          _libraryHandle;

        #endregion

        #region Properties

        /// <inheritdoc/>
        public override bool IsInvalid => handle == IntPtr.Zero;

        #endregion

        #region Protected

        /// <summary>
        /// Destroys the native context, then releases its library reference.
        /// </summary>
        /// <returns>Whether the context destructor completed successfully.</returns>
        protected override bool ReleaseHandle()
        {
            try
            {
                _destroy(handle);

                return true;
            }
            catch
            {
                // Contain destructor exceptions during explicit disposal or critical finalization.
                return false;
            }
            finally
            {
                // The destructor's function pointer remains valid until its library reference is released here.
                LinuxNativeHardwareBackend.TryDlclose(_libraryHandle);
            }
        }

        #endregion

        #region Delegates

        /// <summary>
        /// Destroys one native backend context.
        /// </summary>
        /// <param name="context">The context returned by native backend creation.</param>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        internal delegate void DestroyDelegate(IntPtr context);

        #endregion
    }
}
