// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Structures;
using System.Runtime.InteropServices;

namespace BlackSharp.Driver.Tests.Interop.Structures
{
    /// <summary>
    /// Verifies the behavior of CPU interop layout.
    /// </summary>
    [TestClass]
    public sealed class CPUInteropLayoutTests
    {
        #region Public

        /// <summary>
        /// Verifies that packet sizes match native pack four layout.
        /// </summary>
        [TestMethod]
        public void PacketSizesMatchNativePackFourLayout()
        {
            // Act and assert
            Assert.AreEqual(4  , Marshal.SizeOf<CPULogicalProcessorTarget        >());
            Assert.AreEqual(36 , Marshal.SizeOf<CPUCpuidPacket                   >());
            Assert.AreEqual(28 , Marshal.SizeOf<CPUMsrPacket                     >());
            Assert.AreEqual(76 , Marshal.SizeOf<CPUClockMeasurementPacket        >());
            Assert.AreEqual(28 , Marshal.SizeOf<CPUIntelOcMailboxPacket          >());
            Assert.AreEqual(28 , Marshal.SizeOf<CPUIntelBiosMailboxPacket        >());
            Assert.AreEqual(28 , Marshal.SizeOf<CPUIntelSidebandPacket           >());
            Assert.AreEqual(24 , Marshal.SizeOf<CPUAmdSmnPacket                  >());
            Assert.AreEqual(68 , Marshal.SizeOf<CPUAmdSmuPacket                  >());
            Assert.AreEqual(104, Marshal.SizeOf<CPUAmdPmtReadPacket              >());
            Assert.AreEqual(52 , Marshal.SizeOf<CPUAmdPmtConfigurationPacket     >());
            Assert.AreEqual(16 , Marshal.SizeOf<CPUAmdFchPacket                  >());
            Assert.AreEqual(20 , Marshal.SizeOf<CPUAmdPciConfigPacket            >());
            Assert.AreEqual(20 , Marshal.SizeOf<CPUAmdLegacyThermtripPacket      >());
            Assert.AreEqual(12 , Marshal.SizeOf<CPUAmdLegacyCstateResidencyPacket>());
            Assert.AreEqual(24 , Marshal.SizeOf<CPUPcctReadPacket                >());
            Assert.AreEqual(36 , Marshal.SizeOf<CPUTpmiPlrPacket                 >());
            Assert.AreEqual(32 , Marshal.SizeOf<CPUIntelMchbarMailboxPacket      >());
            Assert.AreEqual(40 , Marshal.SizeOf<CPUIntelPciMailboxPacket         >());
            Assert.AreEqual(32 , Marshal.SizeOf<CPUIntelDmrMailboxPacket         >());
            Assert.AreEqual(40 , Marshal.SizeOf<NvidiaGpuThermalRegisterPacket   >());
            Assert.AreEqual(20 , Marshal.SizeOf<NvidiaGpuI2CReadPacket           >());
            Assert.AreEqual(216, Marshal.SizeOf<NvidiaGpuMemoryTemperaturePacket >());
            Assert.AreEqual(124, Marshal.SizeOf<AmdGpuMemoryTemperaturePacket    >());
            Assert.AreEqual(216, Marshal.SizeOf<NvidiaGpuMemoryTemperaturePacket >());
            Assert.AreEqual(124, Marshal.SizeOf<AmdGpuMemoryTemperaturePacket    >());
        }

        /// <summary>
        /// Verifies that AMD PMT configuration packet offsets match native layout.
        /// </summary>
        [TestMethod]
        public void AmdPMTConfigurationPacketOffsetsMatchNativeLayout()
        {
            // Act and assert
            Assert.AreEqual(12, Marshal.OffsetOf<CPUAmdPmtConfigurationPacket>(nameof(CPUAmdPmtConfigurationPacket.VendorID         )).ToInt32());
            Assert.AreEqual(16, Marshal.OffsetOf<CPUAmdPmtConfigurationPacket>(nameof(CPUAmdPmtConfigurationPacket.Bus              )).ToInt32());
            Assert.AreEqual(20, Marshal.OffsetOf<CPUAmdPmtConfigurationPacket>(nameof(CPUAmdPmtConfigurationPacket.MessageRegister  )).ToInt32());
            Assert.AreEqual(28, Marshal.OffsetOf<CPUAmdPmtConfigurationPacket>(nameof(CPUAmdPmtConfigurationPacket.ArgumentRegisters)).ToInt32());
            Assert.AreEqual(16, Marshal.OffsetOf<CPUAmdPciConfigPacket       >(nameof(CPUAmdPciConfigPacket.Value                   )).ToInt32());
        }

        /// <summary>
        /// Verifies that AMD PMT packet offsets match native layout.
        /// </summary>
        [TestMethod]
        public void AmdPMTPacketOffsetsMatchNativeLayout()
        {
            // Act and assert
            Assert.AreEqual(8  , Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.Bus              )).ToInt32());
            Assert.AreEqual(12 , Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.MessageRegister  )).ToInt32());
            Assert.AreEqual(20 , Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.ArgumentRegisters)).ToInt32());
            Assert.AreEqual(76 , Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.TableLength      )).ToInt32());
            Assert.AreEqual(88 , Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.PhysicalAddress  )).ToInt32());
            Assert.AreEqual(100, Marshal.OffsetOf<CPUAmdPmtReadPacket>(nameof(CPUAmdPmtReadPacket.BytesReturned    )).ToInt32());
        }

        /// <summary>
        /// Verifies that AMD PMT packet factory normalizes argument registers.
        /// </summary>
        [TestMethod]
        public void AmdPMTPacketFactoryNormalizesArgumentRegisters()
        {
            // Act
            var packet = CPUAmdPmtReadPacket.Create(
                0x00,
                0x18,
                0x00,
                0x03B10528,
                0x03B10564,
                new uint[] { 1, 2 },
                0,
                3,
                5,
                0,
                0,
                0,
                6,
                0);

            // Assert
            Assert.AreEqual((byte)0x00, packet.Bus                     );
            Assert.AreEqual((byte)0x18, packet.Device                  );
            Assert.AreEqual((byte)0x00, packet.Function                );
            Assert.AreEqual(6         , packet.ArgumentRegisters.Length);
            Assert.AreEqual(1u        , packet.ArgumentRegisters[0]    );
            Assert.AreEqual(2u        , packet.ArgumentRegisters[1]    );
            Assert.AreEqual(0u        , packet.ArgumentRegisters[5]    );
            Assert.AreEqual(0u        , packet.TableLength             );
            Assert.AreEqual(0u        , packet.RetryCount              );
        }

        #endregion
    }
}
