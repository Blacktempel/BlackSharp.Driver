// SPDX-License-Identifier: MPL-2.0

using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Interop.Platform.Windows.Structures
{
    /// <summary>
    /// Contains the status returned by the Windows service control manager.
    /// </summary>
    [StructLayout(LayoutKind.Sequential)]
    internal struct ServiceStatus
    {
        #region Fields

        /// <summary>
        /// Identifies the type of service.
        /// </summary>
        public uint ServiceType;

        /// <summary>
        /// Identifies the current service state.
        /// </summary>
        public uint CurrentState;

        /// <summary>
        /// Contains the control codes accepted by the service.
        /// </summary>
        public uint ControlsAccepted;

        /// <summary>
        /// Contains the Win32 error reported when the service stops.
        /// </summary>
        public uint Win32ExitCode;

        /// <summary>
        /// Contains the service-specific error reported when the service stops.
        /// </summary>
        public uint ServiceSpecificExitCode;

        /// <summary>
        /// Tracks progress while the service changes state.
        /// </summary>
        public uint CheckPoint;

        /// <summary>
        /// Estimates the time needed to complete a pending state change.
        /// </summary>
        public uint WaitHint;

        #endregion
    }
}
