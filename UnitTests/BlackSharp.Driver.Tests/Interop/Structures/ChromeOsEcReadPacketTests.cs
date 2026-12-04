// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests.Interop.Structures
{
    /// <summary>
    /// Verifies the managed layout of the read-only ChromeOS EC I/O control packet.
    /// </summary>
    [TestClass]
    public sealed class ChromeOsEcReadPacketTests
    {
        #region Public

        /// <summary>Verifies the fixed native layout and operation selectors.</summary>
        [TestMethod]
        public void RequestsMatchNativePacketLayout()
        {
            // Arrange
            const uint SensorIndex = 23;

            // Act
            var memoryMap = ChromeOsEcReadPacket.CreateSensorMemoryMap();
            var name      = ChromeOsEcReadPacket.CreateTemperatureSensorName(SensorIndex);

            // Assert
            Assert.AreEqual(48 , Marshal.SizeOf<ChromeOsEcReadPacket>());
            Assert.AreEqual(16 , Marshal.OffsetOf<ChromeOsEcReadPacket>(nameof(ChromeOsEcReadPacket.Data)).ToInt32());
            Assert.AreEqual(48u, memoryMap.Size     );
            Assert.AreEqual( 0u, memoryMap.Operation);
            Assert.AreEqual( 1u, name.Operation  );
            Assert.AreEqual(23u, name.SensorIndex);
            Assert.AreEqual(32 , name.Data.Length);
        }

        /// <summary>Verifies that name requests cannot address an invalid temperature slot.</summary>
        [TestMethod]
        public void NameRequestRejectsInvalidSensorIndex()
        {
            // Arrange
            const uint InvalidSensorIndex = 24;

            // Act
            Action createRequest = () => ChromeOsEcReadPacket.CreateTemperatureSensorName(InvalidSensorIndex);

            // Assert
            Assert.ThrowsExactly<ArgumentOutOfRangeException>(createRequest);
        }

        #endregion
    }
}
