// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Core.Interop.Linux.Native;
using BlackSharp.Core.Security;
using System.ComponentModel;
using System.Diagnostics;
using PlatformOperatingSystem = BlackSharp.Core.Platform.OperatingSystem;

namespace BlackSharp.Driver.Services.Linux
{
    /// <summary>
    /// Provides the native operating-system services used by Linux DKMS installation and removal.
    /// </summary>
    internal sealed class LinuxDkmsEnvironment : ILinuxDkmsEnvironment
    {
        #region Public

        /// <inheritdoc/>
        public bool IsLinux()
        {
            return PlatformOperatingSystem.IsLinux();
        }

        /// <inheritdoc/>
        public bool IsElevated()
        {
            if (!IsLinux())
            {
                throw new PlatformNotSupportedException("The embedded DKMS driver can only be managed on Linux.");
            }

            try
            {
                return LibC.geteuid() == 0;
            }
            catch (DllNotFoundException)
            {
                return false;
            }
            catch (EntryPointNotFoundException)
            {
                return false;
            }
        }

        /// <inheritdoc/>
        public bool FileExists(string path)
        {
            return File.Exists(path);
        }

        /// <inheritdoc/>
        public bool DirectoryExists(string path)
        {
            return Directory.Exists(path);
        }

        /// <inheritdoc/>
        public bool AreInstalledSourcesTrusted()
        {
            if (!IsLinux())
            {
                return false;
            }

            try
            {
                const string sourceParent = "/usr/src";

                TrustedExecutablePath.EnsureTrustedDirectory(sourceParent);

                // A status query with -m can read the configuration of every registered version.
                foreach (var source in Directory.EnumerateFileSystemEntries(sourceParent, "blacksharp-hardware-*"))
                {
                    EnsureTrustedSourceTree(source);
                }

                return true;
            }
            catch (IOException)
            {
                return false;
            }
            catch (UnauthorizedAccessException)
            {
                return false;
            }
            catch (Win32Exception)
            {
                return false;
            }
            catch (PlatformNotSupportedException)
            {
                return false;
            }
        }

        /// <inheritdoc/>
        public string[] ReadAllLines(string path)
        {
            return File.ReadAllLines(path);
        }

        /// <inheritdoc/>
        public string ReadAllText(string path)
        {
            return File.ReadAllText(path);
        }

        /// <inheritdoc/>
        public async Task<LinuxProcessResult> RunProcessAsync(
            string fileName,
            IReadOnlyList<string> arguments,
            string workingDirectory,
            CancellationToken cancellationToken)
        {
            var startInfo = new ProcessStartInfo
            {
                FileName               = fileName,
                WorkingDirectory       = workingDirectory ?? string.Empty,
                UseShellExecute        = false,
                RedirectStandardOutput = true,
                RedirectStandardError  = true,
                CreateNoWindow         = true
            };

#if NET8_0_OR_GREATER
            foreach (var argument in arguments)
            {
                startInfo.ArgumentList.Add(argument);
            }
#else
            startInfo.Arguments = string.Join(" ", arguments.Select(LinuxDkmsDriverInstaller.QuoteArgument));
#endif

            using var process = new Process { StartInfo = startInfo, EnableRaisingEvents = true };

            if (!process.Start())
            {
                throw new InvalidOperationException("Could not start " + fileName + ".");
            }

            var standardOutput = process.StandardOutput.ReadToEndAsync();
            var standardError  = process.StandardError.ReadToEndAsync();
            var completion     = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);

            process.Exited += (_, _) => completion.TrySetResult(true);

            if (process.HasExited)
            {
                completion.TrySetResult(true);
            }

            using (cancellationToken.Register(() =>
            {
                try
                {
                    if (!process.HasExited)
                    {
                        process.Kill();
                    }
                }
                catch
                {
                    // Cancellation still propagates even if the process has already exited.
                }

                completion.TrySetCanceled();
            }))
            {
                await completion.Task.ConfigureAwait(false);

                await Task.WhenAll(standardOutput, standardError).ConfigureAwait(false);
            }

            cancellationToken.ThrowIfCancellationRequested();

            return new LinuxProcessResult(process.ExitCode, standardOutput.Result, standardError.Result);
        }

        #endregion

        #region Private

        /// <summary>
        /// Validates every source entry before DKMS can execute package configuration or build files.
        /// </summary>
        /// <param name="directory">The source directory to validate before enumerating its children.</param>
        /// <exception cref="UnauthorizedAccessException">The tree contains a mutable or linked entry.</exception>
        private static void EnsureTrustedSourceTree(string directory)
        {
            // Check each directory before enumerating it. Never recursively follow an untrusted link.
            TrustedExecutablePath.EnsureTrustedDirectory(directory);

            foreach (var entry in Directory.EnumerateFileSystemEntries(directory))
            {
                if ((File.GetAttributes(entry) & FileAttributes.Directory) != 0)
                {
                    EnsureTrustedSourceTree(entry);
                }
                else
                {
                    TrustedExecutablePath.EnsureTrusted(entry);
                }
            }
        }

        #endregion
    }
}
