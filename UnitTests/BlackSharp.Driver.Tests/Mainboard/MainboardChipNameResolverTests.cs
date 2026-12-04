// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;
using BlackSharp.Driver.Mainboard;

namespace BlackSharp.Driver.Tests.Mainboard
{
    /// <summary>
    /// Verifies the behavior of mainboard chip name resolver.
    /// </summary>
    [TestClass]
    public class MainboardChipNameResolverTests
    {
        #region Public

        /// <summary>
        /// Verifies that resolve maps known vendor families and corrected vendors.
        /// </summary>
        /// <param name="inputVendor">The input vendor used by the operation.</param>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <param name="rawRevision">The raw revision used by the operation.</param>
        /// <param name="expectedVendor">The expected vendor used by the operation.</param>
        /// <param name="expectedChip">The expected chip used by the operation.</param>
        /// <param name="expectedVendorName">The expected vendor name used by the operation.</param>
        /// <param name="expectedChipName">The expected chip name used by the operation.</param>
        [TestMethod]
        [DataRow(MainboardChipVendor.Ite                       , 0x86200300u, 0u     , MainboardChipVendor.Ite                       , MainboardChipModel.IteIT8620E                , "ITE"                   , "IT8620E-BX"              )]
        [DataRow(MainboardChipVendor.National                  , 0x85100000u, 0u     , MainboardChipVendor.Ite                       , MainboardChipModel.IteIT8510E                , "ITE"                   , "IT8510E"                 )]
        [DataRow(MainboardChipVendor.National                  , 0xEC000000u, 0u     , MainboardChipVendor.National                  , MainboardChipModel.NationalPC87591E          , "National Semiconductor", "PC87591E"                )]
        [DataRow(MainboardChipVendor.Smsc                      , 0x7C000000u, 0u     , MainboardChipVendor.Smsc                      , MainboardChipModel.SmscSch3112               , "SMSC"                  , "SCH3112"                 )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0x07080000u, 0u     , MainboardChipVendor.Ite                       , MainboardChipModel.IteIT8708F                , "ITE"                   , "IT8708F"                 )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0x03410000u, 0u     , MainboardChipVendor.Fintek                    , MainboardChipModel.FintekF71806FGF71872      , "Fintek"                , "F71806F/FG / F71872"     )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0x3C000000u, 0u     , MainboardChipVendor.Via                       , MainboardChipModel.ViaVT1211                 , "VIA"                   , "VT1211"                  )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0x59000000u, 0u     , MainboardChipVendor.AsusEmbeddedController    , MainboardChipModel.AsusAS99127F              , "ASUS"                  , "AS99127F"                )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0xC5000000u, 0x9000u, MainboardChipVendor.NuvotonWinbond            , MainboardChipModel.NuvotonNCT7904D           , "Nuvoton/Winbond"       , "NCT7904D"                )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0xD42A0000u, 0u     , MainboardChipVendor.NuvotonWinbond            , MainboardChipModel.NuvotonNCT6796DR          , "Nuvoton/Winbond"       , "NCT6796D-R"              )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0xD4410000u, 0u     , MainboardChipVendor.NuvotonWinbond            , MainboardChipModel.NuvotonNCT6686A           , "Nuvoton/Winbond"       , "NCT6686A"                )]
        [DataRow(MainboardChipVendor.NuvotonWinbond            , 0xD8060000u, 0u     , MainboardChipVendor.NuvotonWinbond            , MainboardChipModel.NuvotonNCT6701D           , "Nuvoton/Winbond"       , "NCT6701D"                )]
        [DataRow(MainboardChipVendor.DellBiosEmbeddedController, 0u         , 0u     , MainboardChipVendor.DellBiosEmbeddedController, MainboardChipModel.DellBiosEmbeddedController, "Dell"                  , "BIOS Embedded Controller")]
        [DataRow(MainboardChipVendor.Aspeed                    , 0x26000000u, 0u     , MainboardChipVendor.Aspeed                    , MainboardChipModel.AspeedAST26xx             , "ASPEED"                , "AST26xx"                 )]
        [DataRow(MainboardChipVendor.AcpiEmbeddedController    , 0u         , 0u     , MainboardChipVendor.AcpiEmbeddedController    , MainboardChipModel.AcpiEmbeddedController    , "ACPI"                  , "ACPI Embedded Controller")]
        public void Resolve_MapsKnownVendorFamiliesAndCorrectedVendors(
            MainboardChipVendor inputVendor,
            uint rawChipID,
            uint rawRevision,
            MainboardChipVendor expectedVendor,
            MainboardChipModel expectedChip,
            string expectedVendorName,
            string expectedChipName)
        {
            // Act
            var identity = MainboardChipNameResolver.Resolve(
                new MainboardChipInfo
                {
                    Vendor      = inputVendor,
                    RawChipID   = rawChipID,
                    RawRevision = rawRevision,
                });

            // Assert
            Assert.AreEqual(expectedVendor    , identity.Vendor    );
            Assert.AreEqual(expectedChip      , identity.Chip      );
            Assert.AreEqual(expectedVendorName, identity.VendorName);
            Assert.AreEqual(expectedChipName  , identity.ChipName  );
        }

        /// <summary>
        /// Verifies that resolve formats unknown chip with raw identifier.
        /// </summary>
        [TestMethod]
        public void Resolve_FormatsUnknownChipWithRawIdentifier()
        {
            // Act
            var identity = MainboardChipNameResolver.Resolve(
                new MainboardChipInfo
                {
                    Vendor    = MainboardChipVendor.Aspeed,
                    RawChipID = 0x25000000,
                });

            // Assert
            Assert.AreEqual(MainboardChipVendor.Aspeed         , identity.Vendor    );
            Assert.AreEqual(MainboardChipModel.Unknown         , identity.Chip      );
            Assert.AreEqual("ASPEED"                           , identity.VendorName);
            Assert.AreEqual("Unknown mainboard chip 0x25000000", identity.ChipName  );

            Assert.IsNull(MainboardChipNameResolver.GetChipName(MainboardChipModel.Unknown, 0));
        }

        /// <summary>
        /// Verifies that NCT6687D device ID with D 592 revision.
        /// </summary>
        [TestMethod]
        public void Resolve_Nct6687DDeviceIDWithD592Revision()
        {
            // Arrange
            var info = new MainboardChipInfo
            {
                Vendor      = MainboardChipVendor.NuvotonWinbond,
                RawChipID   = 0xD5920401,
                RawRevision = 0x80000401,
            };

            // Act
            var identity = MainboardChipNameResolver.Resolve(info);

            // Assert
            Assert.AreEqual(MainboardChipModel.NuvotonNCT6687D, identity.Chip    );
            Assert.AreEqual("NCT6687D"                        , identity.ChipName);
        }

        /// <summary>
        /// Verifies that NCT6687D device ID.
        /// </summary>
        [TestMethod]
        public void Resolve_Nct6687DDeviceID()
        {
            // Arrange
            var info = new MainboardChipInfo
            {
                Vendor      = MainboardChipVendor.NuvotonWinbond,
                RawChipID   = 0xD5000001,
                RawRevision = 0x80000001,
            };

            // Act
            var identity = MainboardChipNameResolver.Resolve(info);

            // Assert
            Assert.AreEqual(MainboardChipModel.NuvotonNCT6687D, identity.Chip    );
            Assert.AreEqual("NCT6687D"                        , identity.ChipName);
        }

        /// <summary>
        /// Verifies that NCT5887D device ID.
        /// </summary>
        [TestMethod]
        public void Resolve_Nct5887DDeviceID()
        {
            // Arrange
            var info = new MainboardChipInfo
            {
                Vendor      = MainboardChipVendor.NuvotonWinbond,
                RawChipID   = 0xD5050001,
                RawRevision = 0x80000001,
            };

            // Act
            var identity = MainboardChipNameResolver.Resolve(info);

            // Assert
            Assert.AreEqual(MainboardChipModel.NuvotonNCT5887D, identity.Chip    );
            Assert.AreEqual("NCT5887D"                        , identity.ChipName);
        }

        /// <summary>
        /// Verifies that every encoded chip family and every declared model can be resolved safely.
        /// </summary>
        [TestMethod]
        public void ResolverAcceptsEntirePublishedIdentifierSpace()
        {
            // Every resolver branch is selected from the upper 16 bits supplied by the native driver.

            // Act and assert
            for (uint chipID = 0; chipID <= ushort.MaxValue; ++chipID)
            {
                var rawChipID = chipID << 16;

                Assert.IsNotNull(MainboardChipNameResolver.Resolve(new MainboardChipInfo
                {
                    Vendor    = MainboardChipVendor.Ite,
                    RawChipID = rawChipID,
                }));
                Assert.IsNotNull(MainboardChipNameResolver.Resolve(new MainboardChipInfo
                {
                    Vendor    = MainboardChipVendor.National,
                    RawChipID = rawChipID,
                }));
                Assert.IsNotNull(MainboardChipNameResolver.Resolve(new MainboardChipInfo
                {
                    Vendor    = MainboardChipVendor.Smsc,
                    RawChipID = rawChipID,
                }));
                Assert.IsNotNull(MainboardChipNameResolver.Resolve(new MainboardChipInfo
                {
                    Vendor      = MainboardChipVendor.NuvotonWinbond,
                    RawChipID   = rawChipID,
                    RawRevision = chipID % 2 == 0 ? 0u : 0x80000000u,
                }));
            }

            foreach (var vendor in (MainboardChipVendor[])Enum.GetValues(typeof(MainboardChipVendor)))
            {
                Assert.IsNotNull(MainboardChipNameResolver.Resolve(new MainboardChipInfo
                {
                    Vendor    = vendor,
                    RawChipID = 0,
                }));
            }

            foreach (var model in (MainboardChipModel[])Enum.GetValues(typeof(MainboardChipModel)))
            {
                _ = MainboardChipNameResolver.GetChipName(model, 0);
                _ = MainboardChipNameResolver.GetChipName(model, 0x86200F00);
            }
        }

        #endregion
    }
}
