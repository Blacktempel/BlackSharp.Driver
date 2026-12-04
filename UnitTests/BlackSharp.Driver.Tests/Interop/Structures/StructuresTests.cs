// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Platform.Windows.Structures;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Models;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests.Interop.Structures
{
    /// <summary>
    /// Verifies native driver structure layouts.
    /// </summary>
    [TestClass]
    public class StructuresTests
    {
        #region Public

        /// <summary>
        /// Verifies the native structure sizes.
        /// </summary>
        [TestMethod]
        public void StructureSizes()
        {
            // Act and assert
            Assert.AreEqual(44, Marshal.SizeOf<SMBusTransferPacket                     >());
            Assert.AreEqual(40, Marshal.SizeOf<SMBusDescriptor                         >());
            Assert.AreEqual(56, Marshal.SizeOf<SMBusIdentificationResult               >());
            Assert.AreEqual(44, Marshal.SizeOf<MainboardChipInfo                       >());
            Assert.AreEqual(24, Marshal.SizeOf<MainboardChipRegisterAccessPacket       >());
            Assert.AreEqual(20, Marshal.SizeOf<MainboardChipConfigurationReadPacket    >());
            Assert.AreEqual(20, Marshal.SizeOf<MainboardChipConfigurationControlPacket >());
            Assert.AreEqual(60, Marshal.SizeOf<MainboardChipTransportRegistrationPacket>());
            Assert.AreEqual(20, Marshal.SizeOf<EmbeddedControllerCommandPacket         >());
            Assert.AreEqual(12, Marshal.SizeOf<DriverVersion                           >());
            Assert.AreEqual(24, Marshal.SizeOf<DriverInitializationResult              >());
            Assert.AreEqual(28, Marshal.SizeOf<ServiceStatus                           >());

            Assert.AreEqual( 4, Marshal.OffsetOf<ServiceStatus>(nameof(ServiceStatus.CurrentState)).ToInt32());
            Assert.AreEqual(24, Marshal.OffsetOf<ServiceStatus>(nameof(ServiceStatus.WaitHint    )).ToInt32());
        }

        #endregion
    }
}
