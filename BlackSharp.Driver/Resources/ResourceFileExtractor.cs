// SPDX-License-Identifier: MPL-2.0

using System.IO.Compression;

namespace BlackSharp.Driver.Resources
{
    /// <summary>
    /// Locates compressed resources in the driver assembly.
    /// </summary>
    internal static class ResourceFileExtractor
    {
        #region Fields

        /// <summary>
        /// Resolves driver resources from this assembly using its resource namespace.
        /// </summary>
        private static readonly Core.IO.ResourceFileExtractor s_extractor =
            new(typeof(ResourceFileExtractor).Assembly, "BlackSharp.Driver.Resources.");

        #endregion

        #region Public

        /// <summary>
        /// Extracts a named driver resource to a file.
        /// </summary>
        internal static bool ExtractResourceFileToFilePath(string filePath, string resourceFile) =>
            s_extractor.ExtractResourceFileToFilePath(filePath, resourceFile);

        /// <summary>
        /// Checks whether a file matches a named driver resource.
        /// </summary>
        internal static bool ResourceFileMatchesFilePath(string filePath, string resourceFile) =>
            s_extractor.ResourceFileMatchesFilePath(filePath, resourceFile);

        /// <summary>
        /// Opens a named compressed driver resource.
        /// </summary>
        internal static GZipStream GetResourceFileGZipStream(string resourceFile) =>
            s_extractor.GetResourceFileGZipStream(resourceFile);

        #endregion
    }
}
