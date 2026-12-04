// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Configuration;
using BlackSharp.Driver.Devices;
using BlackSharp.Driver.Resources;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.InteropServices;
using LibDl = BlackSharp.Core.Interop.Linux.Native.LibDl;
using SecureTemporaryDirectory = BlackSharp.Core.IO.SecureTemporaryDirectory;

namespace BlackSharp.Driver.Backends.Linux
{
    /// <summary>
    /// Executes Linux hardware requests through an owned native backend context.
    /// </summary>
    [ExcludeFromCodeCoverage]
    internal sealed class LinuxNativeHardwareBackend : NativeHardwareBackend
    {
        #region Constructor

        /// <summary>
        /// Initializes the backend with its native context or an initialization failure.
        /// </summary>
        /// <param name="options">The options controlling extracted-library cleanup.</param>
        /// <param name="extractedFilePath">The private extracted-library path, or an empty value after extraction failure.</param>
        /// <param name="nativeHandle">The owned native context, or null after initialization failure.</param>
        /// <param name="control">The native request entry point, or null after initialization failure.</param>
        /// <param name="availabilityError">The error reported when the native backend could not be initialized.</param>
        internal LinuxNativeHardwareBackend(
            DriverOptions options,
            string extractedFilePath,
            LinuxNativeBackendHandle nativeHandle,
            ControlDelegate control,
            int availabilityError = 0)
        {
            _options           = options;
            _nativeHandle      = nativeHandle;
            _control           = control;
            _availabilityError = availabilityError;
            ExtractedFilePath  = extractedFilePath;
        }

        #endregion

        #region Fields

        /// <summary>
        /// Requests immediate symbol resolution when loading the library.
        /// </summary>
        private const int RTLD_NOW   = 0x0002;

        /// <summary>
        /// Keeps loaded symbols local to the library.
        /// </summary>
        private const int RTLD_LOCAL = 0x0000;

        /// <summary>
        /// Identifies a failed native invocation or an unavailable backend.
        /// </summary>
        private const int ErrorInputOutput = 5;

        /// <summary>
        /// Identifies an invalid native function signature.
        /// </summary>
        private const int ErrorInvalidArgument = 22;

        /// <summary>
        /// Identifies a missing native entry point.
        /// </summary>
        private const int ErrorFunctionNotImplemented = 38;

        /// <summary>
        /// Identifies a library that the dynamic loader could not open.
        /// </summary>
        private const int ErrorInvalidLibrary = 80;

        /// <summary>
        /// Stores the error reported when the native backend could not be initialized.
        /// </summary>
        private readonly int                      _availabilityError;

        /// <summary>
        /// Contains the options controlling extracted-library cleanup.
        /// </summary>
        private readonly DriverOptions            _options;

        /// <summary>
        /// Owns the native context together with the loaded library.
        /// </summary>
        private readonly LinuxNativeBackendHandle _nativeHandle;

        /// <summary>
        /// Invokes the native request dispatcher for this context.
        /// </summary>
        private readonly ControlDelegate          _control;

        /// <summary>
        /// Records whether disposal has started.
        /// </summary>
        private int                               _disposed;

        #endregion

        #region Properties

        /// <inheritdoc/>
        public override bool IsAvailable => Volatile.Read(ref _disposed) == 0
                                         && _nativeHandle != null
                                         && !_nativeHandle.IsInvalid
                                         && !_nativeHandle.IsClosed
                                         && _control != null;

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
                errorCode = _availabilityError == 0 ? ErrorInputOutput : _availabilityError;

                return false;
            }

            bool referenceAdded = false;

            try
            {
                // Retain the context and its library until the native dispatcher has returned.
                _nativeHandle.DangerousAddRef(ref referenceAdded);

                var result = _control(
                    _nativeHandle.DangerousGetHandle(),
                    controlCode,
                    inputBuffer,
                    inputBufferSize,
                    outputBuffer,
                    outputBufferSize,
                    out bytesReturned,
                    out errorCode) != 0;

                return result;
            }
            catch
            {
                bytesReturned = 0;
                errorCode     = ErrorInputOutput;

                return false;
            }
            finally
            {
                if (referenceAdded)
                {
                    _nativeHandle.DangerousRelease();
                }
            }
        }

        /// <inheritdoc/>
        public override void Dispose()
        {
            if (Interlocked.Exchange(ref _disposed, 1) != 0)
            {
                return;
            }

            // Active requests retain the handle until their native calls complete.
            _nativeHandle?.Dispose();

            if (ShouldDeleteExtractedLibrary(_options))
            {
                DeletePrivateLibrary(ExtractedFilePath);
            }
        }

        #endregion

        #region Internal

        /// <summary>
        /// Extracts the native library, resolves its entry points and creates an owned backend context.
        /// </summary>
        /// <param name="options">The extraction, integrity-checking and cleanup options.</param>
        /// <returns>The initialized backend, or an unavailable backend containing the initialization error.</returns>
        /// <exception cref="ArgumentException">The configured library file name is invalid.</exception>
        /// <exception cref="InvalidOperationException">The extracted library fails an integrity check.</exception>
        internal static LinuxNativeHardwareBackend Open(DriverOptions options)
        {
            // Materialize and verify the bundled native shim before loading any exported function;
            // a failed extraction returns a backend that consistently reports I/O errors.
            var libraryPath = ExtractLibraryToPrivateDirectory(options);

            if (libraryPath == null)
            {
                return new LinuxNativeHardwareBackend(options, string.Empty, null, null, ErrorInputOutput);
            }

            var libraryHandle = TryDlopen(libraryPath);

            if (libraryHandle == IntPtr.Zero)
            {
                return new LinuxNativeHardwareBackend(options, libraryPath, null, null, ErrorInvalidLibrary);
            }

            LinuxNativeBackendHandle nativeHandle = null;
            LinuxNativeBackendHandle.DestroyDelegate destroy = null;

            IntPtr context = IntPtr.Zero;
            bool transferredOwnership = false;

            try
            {
                // The library must provide the complete context lifecycle before it can accept requests.
                var createAddress  = TryDlsym(libraryHandle, "blacksharp_backend_create");
                var controlAddress = TryDlsym(libraryHandle, "blacksharp_backend_control");
                var destroyAddress = TryDlsym(libraryHandle, "blacksharp_backend_destroy");

                if (createAddress == IntPtr.Zero || controlAddress == IntPtr.Zero || destroyAddress == IntPtr.Zero)
                {
                    return new LinuxNativeHardwareBackend(options, libraryPath, null, null, ErrorFunctionNotImplemented);
                }

                var create  = Marshal.GetDelegateForFunctionPointer<CreateDelegate>(createAddress);
                var control = Marshal.GetDelegateForFunctionPointer<ControlDelegate>(controlAddress);
                destroy     = Marshal.GetDelegateForFunctionPointer<LinuxNativeBackendHandle.DestroyDelegate>(destroyAddress);

                // Context creation allocates session state; the native backend opens its kernel device lazily.
                if (create(out context, out var error) == 0 || context == IntPtr.Zero)
                {
                    return new LinuxNativeHardwareBackend(options, libraryPath, null, null,
                        error == 0 ? ErrorInputOutput : error);
                }

                nativeHandle = new LinuxNativeBackendHandle(context, libraryHandle, destroy);

                var backend = new LinuxNativeHardwareBackend(options, libraryPath, nativeHandle, control);

                transferredOwnership = true;

                return backend;
            }
            catch
            {
                return new LinuxNativeHardwareBackend(options, libraryPath, null, null, ErrorInvalidArgument);
            }
            finally
            {
                if (!transferredOwnership)
                {
                    if (nativeHandle != null)
                    {
                        nativeHandle.Dispose();
                    }
                    else
                    {
                        try
                        {
                            if (context != IntPtr.Zero && destroy != null)
                            {
                                destroy(context);
                            }
                        }
                        catch
                        {
                            // Initialization cleanup must still release the library if context destruction fails.
                        }
                        finally
                        {
                            TryDlclose(libraryHandle);
                        }
                    }
                }
            }
        }

        /// <summary>
        /// Extracts the bundled library into a private directory and verifies its integrity.
        /// </summary>
        /// <param name="options">The library extraction options.</param>
        /// <returns>The private library path, or <see langword="null"/> when extraction failed.</returns>
        /// <exception cref="ArgumentException">The configured library name is empty, invalid or contains directory components.</exception>
        /// <exception cref="InvalidOperationException">The extracted library does not match the expected hash.</exception>
        internal static string ExtractLibraryToPrivateDirectory(DriverOptions options)
        {
            // A caller supplies only the file name. The private destination directory is always selected here.
            var fileName = GetLibraryFileName(options);

            if (string.IsNullOrWhiteSpace(fileName)
             || fileName == "."
             || fileName == ".."
             || fileName.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0
             || fileName.IndexOf('/') >= 0
             || fileName.IndexOf('\\') >= 0
             || Path.IsPathRooted(fileName))
            {
                throw new ArgumentException("A simple native library file name is required.", nameof(options));
            }

            var directory   = SecureTemporaryDirectory.Create("BlackSharp.Driver.Native-");
            var libraryPath = Path.Combine(directory, fileName);

            try
            {
                if (ResourceFileExtractor.ExtractResourceFileToFilePath(libraryPath, GetLibraryResourceFileName(options))
                 && ResourceFileExtractor.ResourceFileMatchesFilePath(libraryPath, GetLibraryResourceFileName(options)))
                {
                    var expectedHash = GetExpectedLibraryHash(options);

                    if (!string.IsNullOrWhiteSpace(expectedHash))
                    {
                        DriverDevice.ValidateExtractedFile(libraryPath, expectedHash, "ExpectedLinuxLibraryHash");
                    }

                    return libraryPath;
                }
            }
            catch
            {
                DeletePrivateLibrary(libraryPath);

                throw;
            }

            DeletePrivateLibrary(libraryPath);

            return null;
        }

        /// <summary>
        /// Releases a nonzero library handle through libdl or the libc loader fallback.
        /// </summary>
        /// <param name="handle">The loaded library handle, or zero when no library is owned.</param>
        internal static void TryDlclose(IntPtr handle)
        {
            if (handle == IntPtr.Zero)
            {
                return;
            }

            try
            {
                LibDl.dlclose(handle);
            }
            catch
            {
                try
                {
                    LibDl.dlcloseLibC(handle);
                }
                catch
                {
                    // The process will release the mapping when it exits.
                }
            }
        }

        #endregion

        #region Private

        /// <summary>
        /// Attempts to remove the private extracted library and its empty directory.
        /// </summary>
        /// <param name="libraryPath">The private library path, or an empty value when no file was extracted.</param>
        private static void DeletePrivateLibrary(string libraryPath)
        {
            if (string.IsNullOrWhiteSpace(libraryPath))
            {
                return;
            }

            DriverDevice.TryDeleteExtractedFile(libraryPath);

            try
            {
                Directory.Delete(Path.GetDirectoryName(libraryPath));
            }
            catch (IOException)
            {
                // A nonempty directory remains on disk because cleanup deletes only the extracted file.
            }
            catch (UnauthorizedAccessException)
            {
            }
        }

        /// <summary>
        /// Returns the configured expected library hash.
        /// </summary>
        /// <param name="options">The native-library options.</param>
        /// <returns>The configured hash, which may be empty.</returns>
        private static string GetExpectedLibraryHash(DriverOptions options)
        {
            return options.ExpectedLinuxLibraryHash;
        }

        /// <summary>
        /// Returns the configured extracted-library file name.
        /// </summary>
        /// <param name="options">The native-library options.</param>
        /// <returns>The configured library file name.</returns>
        private static string GetLibraryFileName(DriverOptions options)
        {
            return options.LinuxLibraryFileName;
        }

        /// <summary>
        /// Returns the configured embedded-library resource name.
        /// </summary>
        /// <param name="options">The native-library options.</param>
        /// <returns>The configured resource name.</returns>
        private static string GetLibraryResourceFileName(DriverOptions options)
        {
            return options.LinuxLibraryResourceFileName;
        }

        /// <summary>
        /// Reads the option controlling extracted-library deletion on disposal.
        /// </summary>
        /// <param name="options">The native-library cleanup options.</param>
        /// <returns>Whether disposal should delete the extracted library.</returns>
        private static bool ShouldDeleteExtractedLibrary(DriverOptions options)
        {
            return options.DeleteExtractedLinuxLibraryOnDispose;
        }

        /// <summary>
        /// Loads the native library through libdl or the libc loader fallback.
        /// </summary>
        /// <param name="libraryPath">The private library file to load.</param>
        /// <returns>The library handle, or zero when neither loader call succeeds.</returns>
        private static IntPtr TryDlopen(string libraryPath)
        {
            try
            {
                // Prefer libdl when present, then use libc's exported loader on distributions that
                // fold the dynamic-loader API into libc.
                return LibDl.dlopen(libraryPath, RTLD_NOW | RTLD_LOCAL);
            }
            catch (DllNotFoundException)
            {
                try
                {
                    return LibDl.dlopenLibC(libraryPath, RTLD_NOW | RTLD_LOCAL);
                }
                catch
                {
                    return IntPtr.Zero;
                }
            }
            catch (EntryPointNotFoundException)
            {
                try
                {
                    return LibDl.dlopenLibC(libraryPath, RTLD_NOW | RTLD_LOCAL);
                }
                catch
                {
                    return IntPtr.Zero;
                }
            }
            catch
            {
                return IntPtr.Zero;
            }
        }

        /// <summary>
        /// Resolves an exported symbol through libdl or the libc loader fallback.
        /// </summary>
        /// <param name="handle">The loaded library handle.</param>
        /// <param name="symbol">The exported symbol name.</param>
        /// <returns>The symbol address, or zero when resolution fails.</returns>
        private static IntPtr TryDlsym(IntPtr handle, string symbol)
        {
            try
            {
                return LibDl.dlsym(handle, symbol);
            }
            catch
            {
                // Some distributions expose the dynamic-loader functions only through libc rather than a separate
                // libdl soname, so retry through that import before treating the symbol as unavailable.
                try
                {
                    return LibDl.dlsymLibC(handle, symbol);
                }
                catch
                {
                    return IntPtr.Zero;
                }
            }
        }

        #endregion

        #region Delegates

        /// <summary>
        /// Allocates one native backend context.
        /// </summary>
        /// <param name="context">Receives the context pointer, or zero on failure.</param>
        /// <param name="error">Receives the native initialization error, or zero on success.</param>
        /// <returns>One on success, or zero on failure.</returns>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        private delegate int CreateDelegate(out IntPtr context, out int error);

        /// <summary>
        /// Executes a hardware request through a native backend context.
        /// </summary>
        /// <param name="context">The native context retained for this call.</param>
        /// <param name="controlCode">The requested hardware operation.</param>
        /// <param name="inputBuffer">The request packet.</param>
        /// <param name="inputBufferSize">The request packet length in bytes.</param>
        /// <param name="outputBuffer">The destination for the response packet.</param>
        /// <param name="outputBufferSize">The response capacity in bytes.</param>
        /// <param name="bytesReturned">Receives the response length reported by the native dispatcher.</param>
        /// <param name="error">Receives the native error code.</param>
        /// <returns>One on success, or zero on failure.</returns>
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        internal delegate int ControlDelegate(
            IntPtr context,
            uint controlCode,
            IntPtr inputBuffer,
            uint inputBufferSize,
            IntPtr outputBuffer,
            uint outputBufferSize,
            out uint bytesReturned,
            out int error);

        #endregion
    }
}
