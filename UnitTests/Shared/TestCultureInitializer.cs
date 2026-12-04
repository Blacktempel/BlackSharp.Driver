// SPDX-License-Identifier: MPL-2.0

using System.Globalization;

namespace BlackSharp.Tests
{
    /// <summary>
    /// Establishes a deterministic culture for the complete unit-test assembly.
    /// </summary>
    [TestClass]
    public sealed class TestCultureInitializer
    {
        #region Public

        /// <summary>
        /// Sets the default and current test cultures to US English.
        /// </summary>
        /// <param name="testContext">The assembly initialization context supplied by MSTest.</param>
        [AssemblyInitialize]
        public static void Initialize(TestContext testContext)
        {
            var culture = CultureInfo.GetCultureInfo("en-US");

            CultureInfo.DefaultThreadCurrentCulture   = culture;
            CultureInfo.DefaultThreadCurrentUICulture = culture;
            CultureInfo.CurrentCulture                = culture;
            CultureInfo.CurrentUICulture              = culture;
        }

        #endregion
    }
}
