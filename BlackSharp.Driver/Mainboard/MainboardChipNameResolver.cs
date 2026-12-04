// SPDX-License-Identifier: MPL-2.0

using BlackSharp.Driver.Interop.Enums;
using BlackSharp.Driver.Interop.Structures;

namespace BlackSharp.Driver.Mainboard
{
    /// <summary>
    /// Resolves mainboard chip name metadata from the available identifiers.
    /// </summary>
    public static class MainboardChipNameResolver
    {
        #region Fields

        /// <summary>
        /// Defines the revision flag that selects the Nuvoton NCT5887D compatibility path.
        /// </summary>
        private const uint NuvotonRevisionFlagNct5887D = 0x80000000;

        /// <summary>
        /// Stores the known ITE revision names entries used by this component.
        /// </summary>
        private static readonly Dictionary<ushort, string[]> s_iteRevisionNames = new Dictionary<ushort, string[]>
        {
            { 0x8603, new[] { "IT8603E-00", "IT8603E-01", "IT8603E-02", "IT8603E-03", "IT8603E-04", "IT8603E-05", "IT8603E-06", "IT8603E-07", "IT8603E-08", "IT8603E-09", "IT8603E-0A", "IT8603E-0B", "IT8603E-0C", "IT8603E-0D", "IT8603E-0E", "IT8603E-0F" } },
            { 0x8606, new[] { "IT8606E-00", "IT8606E-01", "IT8606E-02", "IT8606E-03", "IT8606E-04", "IT8606E-05", "IT8606E-06", "IT8606E-07", "IT8606E-08", "IT8606E-09", "IT8606E-0A", "IT8606E-0B", "IT8606E-0C", "IT8606E-0D", "IT8606E-0E", "IT8606E-0F" } },
            { 0x8607, new[] { "IT8607E-00", "IT8607E-01", "IT8607E-02", "IT8607E-03", "IT8607E-04", "IT8607E-05", "IT8607E-06", "IT8607E-07", "IT8607E-08", "IT8607E-09", "IT8607E-0A", "IT8607E-0B", "IT8607E-0C", "IT8607E-0D", "IT8607E-0E", "IT8607E-0F" } },
            { 0x8613, new[] { "IT8613E-00", "IT8613E-01", "IT8613E-02", "IT8613E-03", "IT8613E-04", "IT8613E-05", "IT8613E-06", "IT8613E-07", "IT8613E-08", "IT8613E-09", "IT8613E-0A", "IT8613E-0B", "IT8613E-0C", "IT8613E-0D", "IT8613E-0E", "IT8613E-0F" } },
            { 0x8617, new[] { "IT8617F-00", "IT8617F-01", "IT8617F-02", "IT8617F-03", "IT8617F-04", "IT8617F-05", "IT8617F-06", "IT8617F-07", "IT8617F-08", "IT8617F-09", "IT8617F-0A", "IT8617F-0B", "IT8617F-0C", "IT8617F-0D", "IT8617F-0E", "IT8617F-0F" } },
            { 0x8620, new[] { "IT8620E-00", "IT8620E-01", "IT8620E-AX", "IT8620E-BX", "IT8620E-CX", "IT8620E-05", "IT8620E-06", "IT8620E-07", "IT8620E-08", "IT8620E-09", "IT8620E-0A", "IT8620E-0B", "IT8620E-0C", "IT8620E-0D", "IT8620E-0E", "IT8620E-0F" } },
            { 0x8622, new[] { "IT8622E-00", "IT8622E-01", "IT8622E-02", "IT8622E-03", "IT8622E-04", "IT8622E-05", "IT8622E-06", "IT8622E-07", "IT8622E-08", "IT8622E-09", "IT8622E-0A", "IT8622E-0B", "IT8622E-0C", "IT8622E-0D", "IT8622E-0E", "IT8622E-0F" } },
            { 0x8623, new[] { "IT8623E-00", "IT8623E-01", "IT8623E-02", "IT8623E-03", "IT8623E-04", "IT8623E-05", "IT8623E-06", "IT8623E-07", "IT8623E-08", "IT8623E-09", "IT8623E-0A", "IT8623E-0B", "IT8623E-0C", "IT8623E-0D", "IT8623E-0E", "IT8623E-0F" } },
            { 0x8625, new[] { "IT8625E-00", "IT8625E-01", "IT8625E-02", "IT8625E-03", "IT8625E-04", "IT8625E-05", "IT8625E-06", "IT8625E-07", "IT8625E-08", "IT8625E-09", "IT8625E-0A", "IT8625E-0B", "IT8625E-0C", "IT8625E-0D", "IT8625E-0E", "IT8625E-0F" } },
            { 0x8628, new[] { "IT8628E-00", "IT8628E-01", "IT8628E-02", "IT8628E-03", "IT8628E-04", "IT8628E-05", "IT8628E-06", "IT8628E-07", "IT8628E-08", "IT8628E-09", "IT8628E-0A", "IT8628E-0B", "IT8628E-0C", "IT8628E-0D", "IT8628E-0E", "IT8628E-0F" } },
            { 0x8638, new[] { "IT8638E-00", "IT8638E-01", "IT8638E-02", "IT8638E-03", "IT8638E-04", "IT8638E-05", "IT8638E-06", "IT8638E-07", "IT8638E-08", "IT8638E-09", "IT8638E-0A", "IT8638E-0B", "IT8638E-0C", "IT8638E-0D", "IT8638E-0E", "IT8638E-0F" } },
            { 0x8655, new[] { "IT8655E-AX", "IT8655E-BX", "IT8655E-CX", "IT8655E-DX", "IT8655E-EX", "IT8655E-FX", "IT8655E-GX", "IT8655E-07", "IT8655E-08", "IT8655E-09", "IT8655E-0A", "IT8655E-0B", "IT8655E-0C", "IT8655E-0D", "IT8655E-0E", "IT8655E-0F" } },
            { 0x8661, new[] { "IT8661E-AX", "IT8661E-BX", "IT8661E-CX", "IT8661E-DX", "IT8661E-EX", "IT8661E-05", "IT8661E-06", "IT8661E-07", "IT8661E-08", "IT8661E-09", "IT8661E-0A", "IT8661E-0B", "IT8661E-0C", "IT8661E-0D", "IT8661E-0E", "IT8661E-0F" } },
            { 0x8665, new[] { "IT8665E-AX", "IT8665E-BX", "IT8665E-CX", "IT8665E-DX", "IT8665E-EX", "IT8665E-05", "IT8665E-06", "IT8665E-07", "IT8665E-08", "IT8665E-09", "IT8665E-0A", "IT8665E-0B", "IT8665E-0C", "IT8665E-0D", "IT8665E-0E", "IT8665E-0F" } },
            { 0x8686, new[] { "IT8686E-AX", "IT8686E-BX", "IT8686E-CX", "IT8686E-03", "IT8686E-04", "IT8686E-05", "IT8686E-06", "IT8686E-07", "IT8686E-08", "IT8686E-09", "IT8686E-0A", "IT8686E-0B", "IT8686E-0C", "IT8686E-0D", "IT8686E-0E", "IT8686E-0F" } },
            { 0x8688, new[] { "IT8688E-AX", "IT8688E-BX", "IT8688E-CX", "IT8688E-03", "IT8688E-04", "IT8688E-05", "IT8688E-06", "IT8688E-07", "IT8688E-08", "IT8688E-09", "IT8688E-0A", "IT8688E-0B", "IT8688E-0C", "IT8688E-0D", "IT8688E-0E", "IT8688E-0F" } },
            { 0x8689, new[] { "IT8689E-AX", "IT8689E-BX", "IT8689E-CX", "IT8689E-03", "IT8689E-04", "IT8689E-05", "IT8689E-06", "IT8689E-07", "IT8689E-08", "IT8689E-09", "IT8689E-0A", "IT8689E-0B", "IT8689E-0C", "IT8689E-0D", "IT8689E-0E", "IT8689E-0F" } },
            { 0x8696, new[] { "IT8696E-AX", "IT8696E-BX", "IT8696E-CX", "IT8696E-03", "IT8696E-04", "IT8696E-05", "IT8696E-06", "IT8696E-07", "IT8696E-08", "IT8696E-09", "IT8696E-0A", "IT8696E-0B", "IT8696E-0C", "IT8696E-0D", "IT8696E-0E", "IT8696E-0F" } },
            { 0x8698, new[] { "IT8698E-AX", "IT8698E-BX", "IT8698E-CX", "IT8698E-03", "IT8698E-04", "IT8698E-05", "IT8698E-06", "IT8698E-07", "IT8698E-08", "IT8698E-09", "IT8698E-0A", "IT8698E-0B", "IT8698E-0C", "IT8698E-0D", "IT8698E-0E", "IT8698E-0F" } },
            { 0x8712, new[] { "IT8712F-00", "IT8712F-01", "IT8712F-02", "IT8712F-03", "IT8712F-D" , "IT8712F-G" , "IT8712F-H" , "IT8712F-I" , "IT8712F-K" , "IT8712F-09", "IT8712F-0A", "IT8712F-0B", "IT8712F-0C", "IT8712F-0D", "IT8712F-0E", "IT8712F-0F" } },
            { 0x8716, new[] { "IT8716F-C" , "IT8716F-D" , "IT8716F-E" , "IT8716F-F" , "IT8716F-04", "IT8716F-05", "IT8716F-06", "IT8716F-07", "IT8716F-08", "IT8716F-09", "IT8716F-0A", "IT8716F-0B", "IT8716F-0C", "IT8716F-0D", "IT8716F-0E", "IT8716F-0F" } },
            { 0x8718, new[] { "IT8718F-B" , "IT8718F-C" , "IT8718F-D" , "IT8718F-F" , "IT8718F-G" , "IT8718F-H" , "IT8718F-I" , "IT8718F-07", "IT8718F-08", "IT8718F-09", "IT8718F-0A", "IT8718F-0B", "IT8718F-0C", "IT8718F-0D", "IT8718F-0E", "IT8718F-0F" } },
            { 0x8720, new[] { "IT8720F-AX", "IT8720F-BX", "IT8720F-CX", "IT8720F-DX", "IT8720F-EX", "IT8720F-FX", "IT8720F-HX", "IT8720F-IX", "IT8720F-JX", "IT8720F-09", "IT8720F-0A", "IT8720F-0B", "IT8720F-0C", "IT8720F-0D", "IT8720F-0E", "IT8720F-0F" } },
            { 0x8721, new[] { "IT8721F-AX", "IT8721F-BX", "IT8721F-CX", "IT8721F-DX", "IT8721F-04", "IT8721F-05", "IT8721F-06", "IT8721F-07", "IT8721F-08", "IT8721F-09", "IT8721F-0A", "IT8721F-0B", "IT8721F-0C", "IT8721F-0D", "IT8721F-0E", "IT8721F-0F" } },
            { 0x8728, new[] { "IT8728F-AX", "IT8728F-EX", "IT8728F-02", "IT8728F-03", "IT8728F-04", "IT8728F-05", "IT8728F-06", "IT8728F-07", "IT8728F-08", "IT8728F-09", "IT8728F-0A", "IT8728F-0B", "IT8728F-0C", "IT8728F-0D", "IT8728F-0E", "IT8728F-0F" } },
            { 0x8731, new[] { "IT8731F-00", "IT8731F-01", "IT8731F-02", "IT8731F-03", "IT8731F-04", "IT8731F-05", "IT8731F-06", "IT8731F-07", "IT8731F-08", "IT8731F-09", "IT8731F-0A", "IT8731F-0B", "IT8731F-0C", "IT8731F-0D", "IT8731F-0E", "IT8731F-0F" } },
            { 0x8732, new[] { "IT8732F-AX", "IT8732F-BX", "IT8732F-CX", "IT8732F-03", "IT8732F-04", "IT8732F-05", "IT8732F-06", "IT8732F-07", "IT8732F-08", "IT8732F-09", "IT8732F-0A", "IT8732F-0B", "IT8732F-0C", "IT8732F-0D", "IT8732F-0E", "IT8732F-0F" } },
            { 0x8733, new[] { "IT8733F-AX", "IT8733F-BX", "IT8733F-CX", "IT8733F-03", "IT8733F-04", "IT8733F-05", "IT8733F-06", "IT8733F-07", "IT8733F-08", "IT8733F-09", "IT8733F-0A", "IT8733F-0B", "IT8733F-0C", "IT8733F-0D", "IT8733F-0E", "IT8733F-0F" } },
            { 0x8738, new[] { "IT8738F-AX", "IT8738F-BX", "IT8738F-CX", "IT8738F-03", "IT8738F-04", "IT8738F-05", "IT8738F-06", "IT8738F-07", "IT8738F-08", "IT8738F-09", "IT8738F-0A", "IT8738F-0B", "IT8738F-0C", "IT8738F-0D", "IT8738F-0E", "IT8738F-0F" } },
            { 0x8739, new[] { "IT8739F-AX", "IT8739F-BX", "IT8739F-CX", "IT8739F-03", "IT8739F-04", "IT8739F-05", "IT8739F-06", "IT8739F-07", "IT8739F-08", "IT8739F-09", "IT8739F-0A", "IT8739F-0B", "IT8739F-0C", "IT8739F-0D", "IT8739F-0E", "IT8739F-0F" } },
            { 0x8771, new[] { "IT8771F-AX", "IT8771F-BX", "IT8771F-CX", "IT8771F-03", "IT8771F-04", "IT8771F-05", "IT8771F-06", "IT8771F-07", "IT8771F-08", "IT8771F-09", "IT8771F-0A", "IT8771F-0B", "IT8771F-0C", "IT8771F-0D", "IT8771F-0E", "IT8771F-0F" } },
            { 0x8772, new[] { "IT8772F-AX", "IT8772F-BX", "IT8772F-CX", "IT8772F-DX", "IT8772F-04", "IT8772F-05", "IT8772F-06", "IT8772F-07", "IT8772F-08", "IT8772F-09", "IT8772F-0A", "IT8772F-0B", "IT8772F-0C", "IT8772F-0D", "IT8772F-0E", "IT8772F-0F" } },
            { 0x8790, new[] { "IT8790E-AX", "IT8790E-BX", "IT8790E-CX", "IT8790E-DX", "IT8790E-04", "IT8790E-05", "IT8790E-06", "IT8790E-07", "IT8790E-08", "IT8790E-09", "IT8790E-0A", "IT8790E-0B", "IT8790E-0C", "IT8790E-0D", "IT8790E-0E", "IT8790E-0F" } },
            { 0x8792, new[] { "IT8792E-00", "IT8792E-01", "IT8792E-02", "IT8792E-03", "IT8792E-04", "IT8792E-05", "IT8792E-06", "IT8792E-07", "IT8792E-08", "IT8792E-09", "IT8792E-0A", "IT8792E-0B", "IT8792E-0C", "IT8792E-0D", "IT8792E-0E", "IT8792E-0F" } },
            { 0x8799, new[] { "IT8799F-AX", "IT8799F-BX", "IT8799F-CX", "IT8799F-DX", "IT8799F-04", "IT8799F-05", "IT8799F-06", "IT8799F-07", "IT8799F-08", "IT8799F-09", "IT8799F-0A", "IT8799F-0B", "IT8799F-0C", "IT8799F-0D", "IT8799F-0E", "IT8799F-0F" } },
        };

        /// <summary>
        /// Stores the known chip names entries used by this component.
        /// </summary>
        private static readonly Dictionary<MainboardChipModel, string> s_chipNames = new()
        {
            { MainboardChipModel.IteIT5121, "IT5121" },
            { MainboardChipModel.IteIT5570, "IT5570" },
            { MainboardChipModel.IteIT5571, "IT5571" },
            { MainboardChipModel.IteIT5770, "IT5770" },
            { MainboardChipModel.IteIT8228E, "IT8228E" },
            { MainboardChipModel.IteIT8390E, "IT8390E" },
            { MainboardChipModel.IteIT8500, "IT8500" },
            { MainboardChipModel.IteIT8502E, "IT8502E/F/G" },
            { MainboardChipModel.IteIT8510E, "IT8510E" },
            { MainboardChipModel.IteIT8512E, "IT8512E" },
            { MainboardChipModel.IteIT8518E, "IT8518E" },
            { MainboardChipModel.IteIT8519E, "IT8519E" },
            { MainboardChipModel.IteIT8528E, "IT8528E" },
            { MainboardChipModel.IteIT8580E, "IT8580E" },
            { MainboardChipModel.IteIT8587E, "IT8587E" },
            { MainboardChipModel.IteIT8603F, "IT8603E" },
            { MainboardChipModel.IteIT8606E, "IT8606E" },
            { MainboardChipModel.IteIT8607E, "IT8607E" },
            { MainboardChipModel.IteIT8613E, "IT8613E" },
            { MainboardChipModel.IteIT8617F, "IT8617F" },
            { MainboardChipModel.IteIT8620E, "IT8620E" },
            { MainboardChipModel.IteIT8622E, "IT8622E" },
            { MainboardChipModel.IteIT8623E, "IT8623E" },
            { MainboardChipModel.IteIT8625E, "IT8625E" },
            { MainboardChipModel.IteIT8626E, "IT8626E" },
            { MainboardChipModel.IteIT8628E, "IT8628E" },
            { MainboardChipModel.IteIT8631E, "IT8631E" },
            { MainboardChipModel.IteIT8632E, "IT8632E" },
            { MainboardChipModel.IteIT8637E, "IT8637E" },
            { MainboardChipModel.IteIT8638F, "IT8638E" },
            { MainboardChipModel.IteIT8655E, "IT8655E" },
            { MainboardChipModel.IteIT8661E, "IT8661E" },
            { MainboardChipModel.IteIT8665E, "IT8665E" },
            { MainboardChipModel.IteIT8686E, "IT8686E" },
            { MainboardChipModel.IteIT8688E, "IT8688E" },
            { MainboardChipModel.IteIT8689E, "IT8689E" },
            { MainboardChipModel.IteIT87952EIT87953E, "IT87952E/IT87953E" },
            { MainboardChipModel.IteIT8696E, "IT8696E" },
            { MainboardChipModel.IteIT8698E, "IT8698E" },
            { MainboardChipModel.IteIT8702F, "IT8702F" },
            { MainboardChipModel.IteIT8705, "IT8705" },
            { MainboardChipModel.IteIT8706R, "IT8706R" },
            { MainboardChipModel.IteIT8708F, "IT8708F" },
            { MainboardChipModel.IteIT8710F, "IT8710F" },
            { MainboardChipModel.IteIT8711F, "IT8711F" },
            { MainboardChipModel.IteIT8712F, "IT8712F" },
            { MainboardChipModel.IteIT8716F, "IT8716F" },
            { MainboardChipModel.IteIT8718F, "IT8718F" },
            { MainboardChipModel.IteIT8720F, "IT8720F" },
            { MainboardChipModel.IteIT8721F, "IT8721F" },
            { MainboardChipModel.IteIT8722F, "IT8722F" },
            { MainboardChipModel.IteIT8726F, "IT8726F" },
            { MainboardChipModel.IteIT8728F, "IT8728F" },
            { MainboardChipModel.IteIT8731F, "IT8731F" },
            { MainboardChipModel.IteIT8732F, "IT8732F" },
            { MainboardChipModel.IteIT8733F, "IT8733F" },
            { MainboardChipModel.IteIT8736, "IT8736" },
            { MainboardChipModel.IteIT8738F, "IT8738F" },
            { MainboardChipModel.IteIT8739F, "IT8739F" },
            { MainboardChipModel.IteIT8761E, "IT8761E" },
            { MainboardChipModel.IteIT8771F, "IT8771F" },
            { MainboardChipModel.IteIT8772F, "IT8772F" },
            { MainboardChipModel.IteIT8781F, "IT8781F" },
            { MainboardChipModel.IteIT8782F, "IT8782F" },
            { MainboardChipModel.IteIT8783F, "IT8783F" },
            { MainboardChipModel.IteIT8785F, "IT8785F" },
            { MainboardChipModel.IteIT8786F, "IT8786F" },
            { MainboardChipModel.IteIT8790E, "IT8790E" },
            { MainboardChipModel.IteIT8791E, "IT8791E" },
            { MainboardChipModel.IteIT8792E, "IT8792E" },
            { MainboardChipModel.IteIT8795E, "IT8792E/IT8795E/IT87952E" },
            { MainboardChipModel.IteIT8799F, "IT8799" },
            { MainboardChipModel.IteIT8882FN, "IT8882FN" },
            { MainboardChipModel.IteIT8883FN, "IT8883FN-I" },
            { MainboardChipModel.IteIT8987, "IT8987" },
            { MainboardChipModel.IteIT8991, "IT8991" },
            { MainboardChipModel.NationalNPCD379, "NPCD379" },
            { MainboardChipModel.NationalPC87308, "PC87308" },
            { MainboardChipModel.NationalPC87307, "PC87307" },
            { MainboardChipModel.NationalPC97307, "PC97307" },
            { MainboardChipModel.NationalPC87317, "PC87317" },
            { MainboardChipModel.NationalPC87309, "PC87309" },
            { MainboardChipModel.NationalPC87360, "PC87360" },
            { MainboardChipModel.NationalPC87351, "PC87351" },
            { MainboardChipModel.NationalPC87364, "PC87364" },
            { MainboardChipModel.NationalPC87365, "PC87365" },
            { MainboardChipModel.NationalPC87363, "PC87363" },
            { MainboardChipModel.NationalPC87366, "PC87366" },
            { MainboardChipModel.NationalPC87392, "PC8739x" },
            { MainboardChipModel.NationalPC87591, "PC87591x" },
            { MainboardChipModel.NationalPC87591E, "PC87591E" },
            { MainboardChipModel.NationalPC87591S, "PC87591S" },
            { MainboardChipModel.NationalPC87591L, "PC87591L" },
            { MainboardChipModel.NationalPC87417, "PC8741x" },
            { MainboardChipModel.NationalPC87372, "PC87372" },
            { MainboardChipModel.NationalPC87427, "PC87427" },
            { MainboardChipModel.NationalPC87373, "PC87373" },
            { MainboardChipModel.NationalPC87382, "PC87382" },
            { MainboardChipModel.SmscFdc37c667, "FDC37C667" },
            { MainboardChipModel.SmscFdc37c93x, "FDC37C93x" },
            { MainboardChipModel.SmscFdc37c93xFr, "FDC37C93xFR" },
            { MainboardChipModel.SmscFdc37c957Fr, "FDC37C957FR" },
            { MainboardChipModel.SmscFdc37n958Fr, "FDC37N958FR" },
            { MainboardChipModel.SmscFdc37n971, "FDC37N971" },
            { MainboardChipModel.SmscFdc37n972, "FDC37N972" },
            { MainboardChipModel.SmscLpc47n252, "LPC47N252" },
            { MainboardChipModel.SmscLpc47m172, "LPC47M172" },
            { MainboardChipModel.SmscLpc47n350, "LPC47N350" },
            { MainboardChipModel.SmscEmc2101, "EMC2101" },
            { MainboardChipModel.SmscEmc2101R, "EMC2101-R" },
            { MainboardChipModel.SmscEmc2113, "EMC2113" },
            { MainboardChipModel.SmscFdc37c93xApm, "FDC37C93xAPM" },
            { MainboardChipModel.SmscEce5021, "ECE5021" },
            { MainboardChipModel.SmscEmc2305, "EMC2305" },
            { MainboardChipModel.SmscEmc2303, "EMC2303" },
            { MainboardChipModel.SmscEmc2302, "EMC2302" },
            { MainboardChipModel.SmscEmc2301, "EMC2301" },
            { MainboardChipModel.SmscFdc37c672, "FDC37C672" },
            { MainboardChipModel.SmscFdc37m707Fdc37m807, "FDC37M707/FDC37M807" },
            { MainboardChipModel.SmscFdc37b77x, "FDC37B77x" },
            { MainboardChipModel.SmscFdc37b78x, "FDC37B78x" },
            { MainboardChipModel.SmscFdc37c602, "FDC37C602" },
            { MainboardChipModel.SmscFdc37m60x, "FDC37M60x" },
            { MainboardChipModel.SmscFdc37c68x, "FDC37C68x" },
            { MainboardChipModel.SmscFdc37b72x, "FDC37B72x" },
            { MainboardChipModel.SmscFdc37m81x, "FDC37M81x" },
            { MainboardChipModel.SmscLpc47b27x, "LPC47B27x" },
            { MainboardChipModel.SmscLpc47b37x, "LPC47B37x" },
            { MainboardChipModel.SmscLpc47u33x, "LPC47U33x" },
            { MainboardChipModel.SmscLpc47b34x, "LPC47B34x" },
            { MainboardChipModel.SmscLpc47s42x, "LPC47S42x" },
            { MainboardChipModel.SmscLpc47u32x, "LPC47U32x" },
            { MainboardChipModel.SmscLpc47m112, "LPC47M10x/LPC47M112" },
            { MainboardChipModel.SmscLpc47n227, "LPC47N227" },
            { MainboardChipModel.SmscSio10n268, "SIO10N268" },
            { MainboardChipModel.SmscLpc47m120, "LPC47M120" },
            { MainboardChipModel.SmscLpc47b357, "LPC47B357" },
            { MainboardChipModel.SmscLpc47m14x, "LPC47M140" },
            { MainboardChipModel.SmscLpc47m192, "LPC47M192/LPC47M997" },
            { MainboardChipModel.SmscLpc47s45x, "LPC47S45x" },
            { MainboardChipModel.SmscEmc6d102, "EMC6D102" },
            { MainboardChipModel.SmscEmc2700p, "EMC2700P" },
            { MainboardChipModel.SmscEmc6d103, "EMC6D103S" },
            { MainboardChipModel.SmscLpc47m292, "LPC47M292" },
            { MainboardChipModel.SmscLpc47b397, "LPC47B397" },
            { MainboardChipModel.SmscLpc47m182, "LPC47M182" },
            { MainboardChipModel.SmscLpc47m584, "LPC47M584" },
            { MainboardChipModel.SmscA8000, "A8000" },
            { MainboardChipModel.SmscSch5017, "SCH5017" },
            { MainboardChipModel.SmscSch5504, "SCH5504" },
            { MainboardChipModel.SmscLpc47n217, "LPC47N217" },
            { MainboardChipModel.SmscSch3112, "SCH3112" },
            { MainboardChipModel.SmscSch3114, "SCH3114" },
            { MainboardChipModel.SmscSch3116, "SCH3116" },
            { MainboardChipModel.SmscSch5307, "SCH5307-NS" },
            { MainboardChipModel.SmscSch5514, "SCH5514" },
            { MainboardChipModel.SmscSch5317, "SCH5317" },
            { MainboardChipModel.SmscSch5027D, "SCH5027D" },
            { MainboardChipModel.SmscSch5327, "SCH5327" },
            { MainboardChipModel.SmscSch4307, "SCH4307" },
            { MainboardChipModel.SmscSch5545, "SCH5545" },
            { MainboardChipModel.SmscSch5627, "SCH5627" },
            { MainboardChipModel.SmscSch5636, "SCH5636" },
            { MainboardChipModel.WinbondW83781D, "W83781D" },
            { MainboardChipModel.WinbondW83781D1100, "W83781D 1100" },
            { MainboardChipModel.WinbondW83627HF2100, "W83627HF 2100" },
            { MainboardChipModel.WinbondW83782D, "W83782D" },
            { MainboardChipModel.WinbondW83783S, "W83783S" },
            { MainboardChipModel.WinbondW83627HF, "W83627HF" },
            { MainboardChipModel.WinbondW83977EF, "W83977EF" },
            { MainboardChipModel.WinbondW83L517D, "W83L517D" },
            { MainboardChipModel.WinbondW83697HF, "W83697HF" },
            { MainboardChipModel.WinbondW83697UF, "W83697UF" },
            { MainboardChipModel.WinbondW83697SF, "W83697SF" },
            { MainboardChipModel.WinbondW83637HF, "W83637HF" },
            { MainboardChipModel.WinbondW83L518D, "W83L518D" },
            { MainboardChipModel.WinbondW83L519D, "W83L519D" },
            { MainboardChipModel.WinbondW83791SD, "W83791SD" },
            { MainboardChipModel.WinbondW83791SG, "W83791SG" },
            { MainboardChipModel.WinbondW83795G, "W83795G" },
            { MainboardChipModel.WinbondW83792D, "W83792D" },
            { MainboardChipModel.WinbondW83793G, "W83793G" },
            { MainboardChipModel.WinbondW83637HF8000, "W83637HF 8000" },
            { MainboardChipModel.WinbondW83627THF, "W83627THF" },
            { MainboardChipModel.WinbondW83687THF, "W83687THF" },
            { MainboardChipModel.WinbondW83627EHF, "W83627EHF" },
            { MainboardChipModel.WinbondW83627EHG, "W83627EHG" },
            { MainboardChipModel.WinbondW967FAF, "W967F/AF" },
            { MainboardChipModel.WinbondW83977AFGA, "W83977AFG-A" },
            { MainboardChipModel.WinbondW83977TF, "W83977TF" },
            { MainboardChipModel.WinbondW83977ATF, "W83977ATF" },
            { MainboardChipModel.WinbondW83627DHG, "W83627DHG" },
            { MainboardChipModel.WinbondW83627UHG, "W83627UHG" },
            { MainboardChipModel.WinbondW83667HGA, "W83667HG-A" },
            { MainboardChipModel.WinbondW83627DHGP, "W83627DHG-P" },
            { MainboardChipModel.WinbondW83667HGB, "W83667HG-B" },
            { MainboardChipModel.WinbondW83676, "W83676" },
            { MainboardChipModel.WinbondW83667HGI, "W83667HG-I" },
            { MainboardChipModel.WinbondW83667HGIA, "W83667HG-IA" },
            { MainboardChipModel.WinbondW83667HGIB, "W83667HG-IB" },
            { MainboardChipModel.NuvotonNCT6681D, "NCT6681D/NCT6682D" },
            { MainboardChipModel.NuvotonNCT6683DT, "NCT6683D-T" },
            { MainboardChipModel.NuvotonNCT6685D, "NCT6685D" },
            { MainboardChipModel.NuvotonNCT6686D, "NCT6686D" },
            { MainboardChipModel.NuvotonNCT6776F, "NCT6776F" },
            { MainboardChipModel.NuvotonNCT6106D, "NCT6106D" },
            { MainboardChipModel.NuvotonNCT6779D, "NCT6779D" },
            { MainboardChipModel.NuvotonNCT6791D, "NCT6791D" },
            { MainboardChipModel.NuvotonNCT6792D, "NCT6792D" },
            { MainboardChipModel.NuvotonNCT6792DA, "NCT6792D-A" },
            { MainboardChipModel.NuvotonNCT67xx, "NCT67xx" },
            { MainboardChipModel.NuvotonNCT6793D, "NCT6793D/NCT5563D" },
            { MainboardChipModel.NuvotonNCT6116D, "NCT6116" },
            { MainboardChipModel.NuvotonNCT6122D6126D, "NCT6122D/6126D" },
            { MainboardChipModel.NuvotonNCT6126D, "NCT6126D" },
            { MainboardChipModel.NuvotonNCT5525D, "NCT5525D" },
            { MainboardChipModel.NuvotonNCT6795D, "NCT6795D" },
            { MainboardChipModel.NuvotonNCT6796D, "NCT6796D" },
            { MainboardChipModel.NuvotonNCT6796DR, "NCT6796D-R" },
            { MainboardChipModel.NuvotonNCT6686A, "NCT6686A" },
            { MainboardChipModel.NuvotonNCT6797D, "NCT6797D" },
            { MainboardChipModel.NuvotonNCT6798D, "NCT6798D" },
            { MainboardChipModel.NuvotonNCT6687D, "NCT6687D" },
            { MainboardChipModel.NuvotonNCT6687DR, "NCT6687D-R" },
            { MainboardChipModel.NuvotonNCT5887D, "NCT5887D" },
            { MainboardChipModel.NuvotonNCT6799D, "NCT6799D" },
            { MainboardChipModel.NuvotonNCT6796DS, "NCT6796D-S" },
            { MainboardChipModel.NuvotonNCT5584D, "NCT5584D" },
            { MainboardChipModel.NuvotonNCT5585D, "NCT5585D" },
            { MainboardChipModel.NuvotonNCT6701D, "NCT6701D" },
            { MainboardChipModel.NuvotonNCT7511YNCT7802Y, "NCT7511Y/NCT7802Y" },
            { MainboardChipModel.NuvotonNCT7904D, "NCT7904D" },
            { MainboardChipModel.FintekF71806FGF71872, "F71806F/FG / F71872" },
            { MainboardChipModel.FintekF71805FFG, "F71805F/FG" },
            { MainboardChipModel.FintekF71809U, "F71809U" },
            { MainboardChipModel.FintekF71862F, "F71862F" },
            { MainboardChipModel.FintekF71858, "F71858" },
            { MainboardChipModel.FintekF71882F71883, "F71882/883" },
            { MainboardChipModel.FintekF8000, "F8000" },
            { MainboardChipModel.FintekF71862FGF71863FG, "F71862FG / F71863FG" },
            { MainboardChipModel.FintekF81865F, "F81865" },
            { MainboardChipModel.FintekF71889F, "F71889F" },
            { MainboardChipModel.FintekF71869, "F71869" },
            { MainboardChipModel.FintekF71808E, "F71808E" },
            { MainboardChipModel.FintekF71889ED, "F71889ED" },
            { MainboardChipModel.FintekF71808A, "F71808A" },
            { MainboardChipModel.FintekF71879AF71889A, "F71879A/F71889A" },
            { MainboardChipModel.FintekF71869AF71811, "F71869A/F71811" },
            { MainboardChipModel.FintekF71869AF71868AF71870A, "F71869A/F71868A/F71870A" },
            { MainboardChipModel.FintekF81866, "F81866" },
            { MainboardChipModel.FintekF71868A, "F71868A" },
            { MainboardChipModel.FintekF71878ADF71868AD, "F71878AD/F71868AD" },
            { MainboardChipModel.FintekF71877, "F71877" },
            { MainboardChipModel.FintekF71811F71812, "F71811/F71812" },
            { MainboardChipModel.FintekF81804U, "F81804U" },
            { MainboardChipModel.FintekNpcd379Hakfx, "NPCD379HAKFX" },
            { MainboardChipModel.ViaVT1211, "VT1211" },
            { MainboardChipModel.AsusAS99127F, "AS99127F" },
            { MainboardChipModel.AsusAS99127, "AS99127" },
            { MainboardChipModel.DellBiosEmbeddedController, "BIOS Embedded Controller" },
            { MainboardChipModel.AspeedAST26xx, "AST26xx" },
            { MainboardChipModel.AcpiEmbeddedController, "ACPI Embedded Controller" },
        };

        /// <summary>
        /// Stores the known ITE chip models entries used by this component.
        /// </summary>
        private static readonly Dictionary<ushort, MainboardChipModel> s_iteChipModels = new()
        {
            { 0x5121, MainboardChipModel.IteIT5121 },
            { 0x5570, MainboardChipModel.IteIT5570 },
            { 0x5571, MainboardChipModel.IteIT5571 },
            { 0x5770, MainboardChipModel.IteIT5770 },
            { 0x8228, MainboardChipModel.IteIT8228E },
            { 0x8390, MainboardChipModel.IteIT8390E },
            { 0x8502, MainboardChipModel.IteIT8502E },
            { 0x8510, MainboardChipModel.IteIT8510E },
            { 0x8512, MainboardChipModel.IteIT8512E },
            { 0x8518, MainboardChipModel.IteIT8518E },
            { 0x8519, MainboardChipModel.IteIT8519E },
            { 0x8528, MainboardChipModel.IteIT8528E },
            { 0x8580, MainboardChipModel.IteIT8580E },
            { 0x8587, MainboardChipModel.IteIT8587E },
            { 0x8603, MainboardChipModel.IteIT8603F },
            { 0x8606, MainboardChipModel.IteIT8606E },
            { 0x8607, MainboardChipModel.IteIT8607E },
            { 0x8613, MainboardChipModel.IteIT8613E },
            { 0x8617, MainboardChipModel.IteIT8617F },
            { 0x8620, MainboardChipModel.IteIT8620E },
            { 0x8622, MainboardChipModel.IteIT8622E },
            { 0x8623, MainboardChipModel.IteIT8623E },
            { 0x8625, MainboardChipModel.IteIT8625E },
            { 0x8626, MainboardChipModel.IteIT8626E },
            { 0x8628, MainboardChipModel.IteIT8628E },
            { 0x8631, MainboardChipModel.IteIT8631E },
            { 0x8632, MainboardChipModel.IteIT8632E },
            { 0x8637, MainboardChipModel.IteIT8637E },
            { 0x8638, MainboardChipModel.IteIT8638F },
            { 0x8655, MainboardChipModel.IteIT8655E },
            { 0x8661, MainboardChipModel.IteIT8661E },
            { 0x8665, MainboardChipModel.IteIT8665E },
            { 0x8686, MainboardChipModel.IteIT8686E },
            { 0x8688, MainboardChipModel.IteIT8688E },
            { 0x8689, MainboardChipModel.IteIT8689E },
            { 0x8695, MainboardChipModel.IteIT87952EIT87953E },
            { 0x8696, MainboardChipModel.IteIT8696E },
            { 0x8698, MainboardChipModel.IteIT8698E },
            { 0x8702, MainboardChipModel.IteIT8702F },
            { 0x8705, MainboardChipModel.IteIT8705 },
            { 0x8706, MainboardChipModel.IteIT8706R },
            { 0x8708, MainboardChipModel.IteIT8708F },
            { 0x8710, MainboardChipModel.IteIT8710F },
            { 0x8711, MainboardChipModel.IteIT8711F },
            { 0x8712, MainboardChipModel.IteIT8712F },
            { 0x8716, MainboardChipModel.IteIT8716F },
            { 0x8718, MainboardChipModel.IteIT8718F },
            { 0x8720, MainboardChipModel.IteIT8720F },
            { 0x8721, MainboardChipModel.IteIT8721F },
            { 0x8722, MainboardChipModel.IteIT8722F },
            { 0x8726, MainboardChipModel.IteIT8726F },
            { 0x8728, MainboardChipModel.IteIT8728F },
            { 0x8731, MainboardChipModel.IteIT8731F },
            { 0x8732, MainboardChipModel.IteIT8732F },
            { 0x8733, MainboardChipModel.IteIT8733F },
            { 0x8736, MainboardChipModel.IteIT8736 },
            { 0x8738, MainboardChipModel.IteIT8738F },
            { 0x8739, MainboardChipModel.IteIT8739F },
            { 0x8761, MainboardChipModel.IteIT8761E },
            { 0x8771, MainboardChipModel.IteIT8771F },
            { 0x8772, MainboardChipModel.IteIT8772F },
            { 0x8781, MainboardChipModel.IteIT8781F },
            { 0x8782, MainboardChipModel.IteIT8782F },
            { 0x8783, MainboardChipModel.IteIT8783F },
            { 0x8785, MainboardChipModel.IteIT8785F },
            { 0x8786, MainboardChipModel.IteIT8786F },
            { 0x8790, MainboardChipModel.IteIT8790E },
            { 0x8791, MainboardChipModel.IteIT8791E },
            { 0x8792, MainboardChipModel.IteIT8792E },
            { 0x8795, MainboardChipModel.IteIT8795E },
            { 0x8799, MainboardChipModel.IteIT8799F },
            { 0x8882, MainboardChipModel.IteIT8882FN },
            { 0x8883, MainboardChipModel.IteIT8883FN },
            { 0x8987, MainboardChipModel.IteIT8987 },
            { 0x8991, MainboardChipModel.IteIT8991 },
        };

        #endregion

        #region Public

        /// <summary>
        /// Processes resolve for the mainboard chip name component.
        /// </summary>
        /// <param name="info">The info used by the operation.</param>
        /// <returns>The value produced by resolve.</returns>
        public static MainboardChipIdentity Resolve(MainboardChipInfo info)
        {
            var vendor     = info.Vendor;
            var vendorName = GetVendorName(vendor);
            var chip       = ResolveChipModel(info, ref vendor, ref vendorName);
            var chipName   = GetChipName(chip, info.RawChipID);

            if (chip == MainboardChipModel.Unknown)
            {
                chipName = $"Unknown mainboard chip 0x{info.RawChipID:X8}";
            }

            vendorName ??= GetVendorName(vendor);

            return new MainboardChipIdentity(vendor, chip, vendorName, chipName);
        }

        /// <summary>
        /// Retrieves chip name.
        /// </summary>
        /// <param name="chip">The detected hardware chip model.</param>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The requested chip name.</returns>
        public static string GetChipName(MainboardChipModel chip, uint rawChipID)
        {
            if (chip == MainboardChipModel.Unknown)
            {
                return null;
            }

            var chipID   = ChipID(rawChipID);
            var revision = RevisionNibble(rawChipID);

            // Several ITE IDs keep the same model enum across silicon revisions but use distinct marketed names.
            // Prefer that revision table before falling back to the model-wide display name.
            if (s_iteRevisionNames.TryGetValue(chipID, out var names) && revision >= 0 && revision < names.Length)
            {
                return names[revision];
            }

            return s_chipNames.TryGetValue(chip, out var name) ? name : null;
        }

        #endregion

        #region Private

        /// <summary>
        /// Resolves chip model.
        /// </summary>
        /// <param name="info">The info used by the operation.</param>
        /// <param name="vendor">The detected hardware vendor.</param>
        /// <param name="vendorName">The display name of the hardware vendor.</param>
        /// <returns>The resolved chip model value.</returns>
        private static MainboardChipModel ResolveChipModel(MainboardChipInfo info, ref MainboardChipVendor vendor, ref string vendorName)
        {
            // Keep chip-family and revision branches explicit so ambiguous hardware identifiers retain a deterministic fallback.
            switch (vendor)
            {
                case MainboardChipVendor.Ite:
                {
                    vendorName = "ITE";

                    return ResolveIteChipModel(info.RawChipID);
                }
                case MainboardChipVendor.National:
                    return ResolveNationalChipModel(info.RawChipID, ref vendor, ref vendorName);
                case MainboardChipVendor.Smsc:
                {
                    vendorName = "SMSC";

                    return ResolveSmscChipModel(info.RawChipID);
                }
                case MainboardChipVendor.NuvotonWinbond:
                case MainboardChipVendor.Fintek:
                case MainboardChipVendor.Via:
                case MainboardChipVendor.AsusEmbeddedController:
                    return ResolveNuvotonCompatibleChipModel(info.RawChipID, info.RawRevision, ref vendor, ref vendorName);
                case MainboardChipVendor.DellBiosEmbeddedController:
                {
                    vendorName = "Dell";

                    return MainboardChipModel.DellBiosEmbeddedController;
                }
                case MainboardChipVendor.Aspeed:
                {
                    vendorName = "ASPEED";

                    return ChipHigh(info.RawChipID) == 0x26 ? MainboardChipModel.AspeedAST26xx : MainboardChipModel.Unknown;
                }
                case MainboardChipVendor.AcpiEmbeddedController:
                {
                    vendorName = "ACPI";

                    return MainboardChipModel.AcpiEmbeddedController;
                }
                default:
                    return MainboardChipModel.Unknown;
            }
        }

        /// <summary>
        /// Retrieves vendor name.
        /// </summary>
        /// <param name="vendor">The detected hardware vendor.</param>
        /// <returns>The requested vendor name.</returns>
        private static string GetVendorName(MainboardChipVendor vendor)
        {
            return vendor switch
            {
                MainboardChipVendor.National                   => "National Semiconductor",
                MainboardChipVendor.Smsc                       => "SMSC",
                MainboardChipVendor.NuvotonWinbond             => "Nuvoton/Winbond",
                MainboardChipVendor.Ite                        => "ITE",
                MainboardChipVendor.Fintek                     => "Fintek",
                MainboardChipVendor.Via                        => "VIA",
                MainboardChipVendor.AsusEmbeddedController     => "ASUS",
                MainboardChipVendor.DellBiosEmbeddedController => "Dell",
                MainboardChipVendor.Aspeed                     => "ASPEED",
                MainboardChipVendor.AcpiEmbeddedController     => "ACPI",
                _                                              => "Unknown",
            };
        }

        /// <summary>
        /// Processes chip high for the mainboard chip name component.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The value produced by chip high.</returns>
        private static byte ChipHigh(uint rawChipID) => (byte)(rawChipID >> 24);

        /// <summary>
        /// Processes chip low for the mainboard chip name component.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The value produced by chip low.</returns>
        private static byte ChipLow(uint rawChipID) => (byte)(rawChipID >> 16);

        /// <summary>
        /// Processes chip ID for the mainboard chip name component.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The value produced by chip ID.</returns>
        private static ushort ChipID(uint rawChipID) => (ushort)(rawChipID >> 16);

        /// <summary>
        /// Processes revision nibble for the mainboard chip name component.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The value produced by revision nibble.</returns>
        private static int RevisionNibble(uint rawChipID) => (int)((rawChipID >> 8) & 0x0F);

        /// <summary>
        /// Resolves ITE chip model.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The resolved ITE chip model value.</returns>
        private static MainboardChipModel ResolveIteChipModel(uint rawChipID)
        {
            var chipID = ChipID(rawChipID);

            // Exact IDs take precedence because adjacent numeric values are not guaranteed to be compatible.
            if (s_iteChipModels.TryGetValue(chipID, out var chip))
            {
                return chip;
            }

            if (chipID >= 0x8500 && chipID <= 0x8799)
            {
                return MainboardChipModel.Unknown;
            }

            return MainboardChipModel.Unknown;
        }

        /// <summary>
        /// Resolves national chip model.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <param name="vendor">The detected hardware vendor.</param>
        /// <param name="vendorName">The display name of the hardware vendor.</param>
        /// <returns>The resolved national chip model value.</returns>
        private static MainboardChipModel ResolveNationalChipModel(uint rawChipID, ref MainboardChipVendor vendor, ref string vendorName)
        {
            var chipID   = ChipID(rawChipID);
            var chipHigh = ChipHigh(rawChipID);

            // National Semiconductor-compatible IDs reuse low words, so the high revision byte resolves derivative models.
            switch (chipID)
            {
                case 0x8510:
                {
                    vendor     = MainboardChipVendor.Ite;
                    vendorName = "ITE";

                    return MainboardChipModel.IteIT8510E;
                }
                case 0x8512:
                {
                    vendor     = MainboardChipVendor.Ite;
                    vendorName = "ITE";

                    return MainboardChipModel.IteIT8512E;
                }
                case 0x8518:
                {
                    vendor     = MainboardChipVendor.Ite;
                    vendorName = "ITE";

                    return MainboardChipModel.IteIT8518E;
                }
                case 0x8519:
                {
                    vendor     = MainboardChipVendor.Ite;
                    vendorName = "ITE";

                    return MainboardChipModel.IteIT8519E;
                }
                case 0x8587:
                {
                    vendor     = MainboardChipVendor.Ite;
                    vendorName = "ITE";

                    return MainboardChipModel.IteIT8587E;
                }
            }

            switch (chipID & 0xFFE0)
            {
                case 0xEC00: return MainboardChipModel.NationalPC87591E;
                case 0xEC20: return MainboardChipModel.NationalPC87591S;
                case 0xEC80: return MainboardChipModel.NationalPC87591L;
            }

            return chipHigh switch
            {
                0x1C => MainboardChipModel.NationalNPCD379,
                0x85 => MainboardChipModel.IteIT8500,
                0xA5 => MainboardChipModel.NationalPC87308,
                0xC0 => MainboardChipModel.NationalPC87307,
                0xCF => MainboardChipModel.NationalPC97307,
                0xD0 => MainboardChipModel.NationalPC87317,
                0xDF => MainboardChipModel.NationalPC87317,
                0xE0 => MainboardChipModel.NationalPC87309,
                0xE1 => MainboardChipModel.NationalPC87360,
                0xE2 => MainboardChipModel.NationalPC87351,
                0xE4 => MainboardChipModel.NationalPC87364,
                0xE5 => MainboardChipModel.NationalPC87365,
                0xE8 => MainboardChipModel.NationalPC87363,
                0xE9 => MainboardChipModel.NationalPC87366,
                0xEA => MainboardChipModel.NationalPC87392,
                0xEC => MainboardChipModel.NationalPC87591,
                0xEE => MainboardChipModel.NationalPC87417,
                0xF0 => MainboardChipModel.NationalPC87372,
                0xF2 => MainboardChipModel.NationalPC87427,
                0xF3 => MainboardChipModel.NationalPC87373,
                0xF4 => MainboardChipModel.NationalPC87382,
                _    => MainboardChipModel.Unknown,
            };
        }

        /// <summary>
        /// Resolves SMSC chip model.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <returns>The resolved SMSC chip model value.</returns>
        private static MainboardChipModel ResolveSmscChipModel(uint rawChipID)
        {
            // SMSC device families are selected by the high byte; lower bytes carry revision or
            // model details only for the few helper-resolved branches below.
            var chipHigh = ChipHigh(rawChipID);

            return chipHigh switch
            {
                0x01 => MainboardChipModel.SmscFdc37c667,
                0x02 => MainboardChipModel.SmscFdc37c93x,
                0x03 => MainboardChipModel.SmscFdc37c93xFr,
                0x07 => MainboardChipModel.SmscFdc37c957Fr,
                0x09 => MainboardChipModel.SmscFdc37n958Fr,
                0x0A => MainboardChipModel.SmscFdc37n971,
                0x0B => MainboardChipModel.SmscFdc37n972,
                0x0E => MainboardChipModel.SmscLpc47n252,
                0x14 => MainboardChipModel.SmscLpc47m172,
                0x15 => MainboardChipModel.SmscLpc47n350,
                0x16 => MainboardChipModel.SmscEmc2101,
                0x28 => MainboardChipModel.SmscEmc2101R,
                0x2E => MainboardChipModel.SmscEmc2113,
                0x30 => MainboardChipModel.SmscFdc37c93xApm,
                0x32 => MainboardChipModel.SmscEce5021,
                0x34 => MainboardChipModel.SmscEmc2305,
                0x35 => MainboardChipModel.SmscEmc2303,
                0x36 => MainboardChipModel.SmscEmc2302,
                0x37 => MainboardChipModel.SmscEmc2301,
                0x40 => MainboardChipModel.SmscFdc37c672,
                0x42 => MainboardChipModel.SmscFdc37m707Fdc37m807,
                0x43 => MainboardChipModel.SmscFdc37b77x,
                0x44 => MainboardChipModel.SmscFdc37b78x,
                0x46 => MainboardChipModel.SmscFdc37c602,
                0x47 => MainboardChipModel.SmscFdc37m60x,
                0x48 => MainboardChipModel.SmscFdc37c68x,
                0x4C => MainboardChipModel.SmscFdc37b72x,
                0x4D => MainboardChipModel.SmscFdc37m81x,
                0x51 => MainboardChipModel.SmscLpc47b27x,
                0x52 => MainboardChipModel.SmscLpc47b37x,
                0x54 => MainboardChipModel.SmscLpc47u33x,
                0x56 => MainboardChipModel.SmscLpc47b34x,
                0x57 => MainboardChipModel.SmscLpc47s42x,
                0x58 => MainboardChipModel.SmscLpc47u32x,
                0x59 => MainboardChipModel.SmscLpc47m112,
                0x5A => MainboardChipModel.SmscLpc47n227,
                0x5B => MainboardChipModel.SmscSio10n268,
                0x5C => MainboardChipModel.SmscLpc47m120,
                0x5D => MainboardChipModel.SmscLpc47b357,
                0x5F => MainboardChipModel.SmscLpc47m14x,
                0x60 => MainboardChipModel.SmscLpc47m192,
                0x62 => MainboardChipModel.SmscLpc47s45x,
                0x65 => MainboardChipModel.SmscEmc6d102,
                0x67 => MainboardChipModel.SmscEmc2700p,
                0x68 => MainboardChipModel.SmscEmc6d103,
                0x6B => MainboardChipModel.SmscLpc47m292,
                0x6F => MainboardChipModel.SmscLpc47b397,
                0x74 => MainboardChipModel.SmscLpc47m182,
                0x76 => MainboardChipModel.SmscLpc47m584,
                0x77 => MainboardChipModel.SmscA8000,
                0x78 => MainboardChipModel.SmscSch5017,
                0x79 => MainboardChipModel.SmscSch5504,
                0x7A => MainboardChipModel.SmscLpc47n217,
                0x7C => MainboardChipModel.SmscSch3112,
                0x7D => MainboardChipModel.SmscSch3114,
                0x7F => MainboardChipModel.SmscSch3116,
                0x81 => MainboardChipModel.SmscSch5307,
                0x83 => MainboardChipModel.SmscSch5514,
                0x85 => MainboardChipModel.SmscSch5317,
                0x89 => MainboardChipModel.SmscSch5027D,
                0x8C => MainboardChipModel.SmscSch5327,
                0x90 => MainboardChipModel.SmscSch4307,
                0xC4 => MainboardChipModel.SmscSch5545,
                0xC6 => MainboardChipModel.SmscSch5627,
                0xC7 => MainboardChipModel.SmscSch5636,
                _    => MainboardChipModel.Unknown,
            };
        }

        /// <summary>
        /// Resolves Nuvoton compatible chip model.
        /// </summary>
        /// <param name="rawChipID">The raw chip ID used by the operation.</param>
        /// <param name="rawRevision">The raw revision used by the operation.</param>
        /// <param name="vendor">The detected hardware vendor.</param>
        /// <param name="vendorName">The display name of the hardware vendor.</param>
        /// <returns>The resolved Nuvoton compatible chip model value.</returns>
        private static MainboardChipModel ResolveNuvotonCompatibleChipModel(uint rawChipID, uint rawRevision, ref MainboardChipVendor vendor, ref string vendorName)
        {
            var chipHigh = ChipHigh(rawChipID);
            var chipLow  = ChipLow(rawChipID);
            var chipID   = ChipID(rawChipID);

            var legacyIteChip = ResolveLegacyIteInNuvotonSpaceChipModel(chipID);

            // Historic discovery APIs reported several ITE and Fintek identifiers through the
            // same numeric space. Resolve those aliases before assigning the Nuvoton vendor.
            if (legacyIteChip != MainboardChipModel.Unknown)
            {
                vendor     = MainboardChipVendor.Ite;
                vendorName = "ITE";

                return legacyIteChip;
            }

            var fintekChip = ResolveFintekChipModel(chipID);

            if (fintekChip != MainboardChipModel.Unknown)
            {
                vendor     = MainboardChipVendor.Fintek;
                vendorName = "Fintek";

                return fintekChip;
            }

            if (chipHigh == 0x3C)
            {
                vendor     = MainboardChipVendor.Via;
                vendorName = "VIA";

                return MainboardChipModel.ViaVT1211;
            }

            if (chipHigh == 0x59)
            {
                vendor     = MainboardChipVendor.AsusEmbeddedController;
                vendorName = "ASUS";

                return MainboardChipModel.AsusAS99127F;
            }

            if (chipHigh == 0x87)
            {
                vendor     = MainboardChipVendor.AsusEmbeddedController;
                vendorName = "ASUS";

                return MainboardChipModel.AsusAS99127;
            }

            vendor     = MainboardChipVendor.NuvotonWinbond;
            vendorName = "Nuvoton/Winbond";

            // NCT7904D reuses the high-byte family and needs its extended revision to disambiguate.
            if (chipHigh == 0xC5 && rawRevision == 0x9000)
            {
                return MainboardChipModel.NuvotonNCT7904D;
            }

            return chipHigh switch
            {
                0x10 => MainboardChipModel.WinbondW83781D,
                0x11 => MainboardChipModel.WinbondW83781D1100,
                0x21 => MainboardChipModel.WinbondW83627HF2100,
                0x30 => MainboardChipModel.WinbondW83782D,
                0x40 => MainboardChipModel.WinbondW83783S,
                0x52 => chipLow == 0xF4 ? MainboardChipModel.WinbondW83977EF : MainboardChipModel.WinbondW83627HF,
                0x5A => MainboardChipModel.WinbondW83L517D,
                0x60 => MainboardChipModel.WinbondW83697HF,
                0x61 => MainboardChipModel.WinbondW83697UF,
                0x68 => MainboardChipModel.WinbondW83697SF,
                0x70 => ResolveW83L51xW83637ChipModel(chipLow),
                0x71 => MainboardChipModel.WinbondW83791SD,
                0x72 => MainboardChipModel.WinbondW83791SG,
                0x79 => MainboardChipModel.WinbondW83795G,
                0x7A => MainboardChipModel.WinbondW83792D,
                0x7B => MainboardChipModel.WinbondW83793G,
                0x80 => MainboardChipModel.WinbondW83637HF8000,
                0x82 => MainboardChipModel.WinbondW83627THF,
                0x85 => MainboardChipModel.WinbondW83687THF,
                0x88 => chipLow < 0x63 ? MainboardChipModel.WinbondW83627EHF : MainboardChipModel.WinbondW83627EHG,
                0x96 => MainboardChipModel.WinbondW967FAF,
                0x97 => ResolveW83977ChipModel(chipLow),
                0xA0 => MainboardChipModel.WinbondW83627DHG,
                0xA2 => MainboardChipModel.WinbondW83627UHG,
                0xA5 => MainboardChipModel.WinbondW83667HGA,
                0xB0 => MainboardChipModel.WinbondW83627DHGP,
                0xB2 => MainboardChipModel.NuvotonNCT6681D,
                0xB3 => MainboardChipModel.WinbondW83667HGB,
                0xB4 => ResolveW83667HgiChipModel(chipLow),
                0xC3 => MainboardChipModel.NuvotonNCT6776F,
                0xC4 => MainboardChipModel.NuvotonNCT6106D,
                0xC5 => MainboardChipModel.NuvotonNCT6779D,
                0xC7 => ResolveNctC7ChipModel(chipID),
                0xC8 => MainboardChipModel.NuvotonNCT6791D,
                0xC9 => chipLow == 0x13 ? MainboardChipModel.NuvotonNCT6792DA : MainboardChipModel.NuvotonNCT6792D,
                0xCA => MainboardChipModel.NuvotonNCT67xx,
                0xD1 => MainboardChipModel.NuvotonNCT6793D,
                0xD2 => ResolveNctD2ChipModel(chipLow),
                0xD3 => MainboardChipModel.NuvotonNCT6795D,
                0xD4 => ResolveNctD4ChipModel(chipID),
                0xD5 => ResolveNctD5ChipModel(chipLow, rawRevision),
                0xD8 => ResolveNctD8ChipModel(chipLow),
                _    => MainboardChipModel.Unknown,
            };
        }

        /// <summary>
        /// Resolves a Nuvoton chip model from the 0xD5-family identifier.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <param name="rawRevision">The raw revision used by the operation.</param>
        /// <returns>The resolved Nuvoton chip model.</returns>
        private static MainboardChipModel ResolveNctD5ChipModel(byte chipLow, uint rawRevision)
        {
            return chipLow switch
            {
                0x00 => MainboardChipModel.NuvotonNCT6687D,
                0x05 => MainboardChipModel.NuvotonNCT5887D,
                0x92 => MainboardChipModel.NuvotonNCT6687D,
                _    => (rawRevision & NuvotonRevisionFlagNct5887D) != 0
                    ? MainboardChipModel.NuvotonNCT5887D
                    : MainboardChipModel.NuvotonNCT6687D,
            };
        }

        /// <summary>
        /// Resolves legacy ITE in Nuvoton space chip model.
        /// </summary>
        /// <param name="chipID">The chip ID used by the operation.</param>
        /// <returns>The resolved legacy ITE in Nuvoton space chip model value.</returns>
        private static MainboardChipModel ResolveLegacyIteInNuvotonSpaceChipModel(ushort chipID)
        {
            return chipID switch
            {
                0x0708 => MainboardChipModel.IteIT8708F,
                0x0710 => MainboardChipModel.IteIT8710F,
                0x0711 => MainboardChipModel.IteIT8711F,
                0x0890 => MainboardChipModel.IteIT8390E,
                _      => MainboardChipModel.Unknown,
            };
        }

        /// <summary>
        /// Resolves the Winbond W83L51x or W83637 chip model.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <returns>The resolved Winbond W83L51x or W83637 chip model.</returns>
        private static MainboardChipModel ResolveW83L51xW83637ChipModel(byte chipLow)
        {
            return (chipLow & 0xF0) switch
            {
                0x10 => MainboardChipModel.WinbondW83L518D,
                0x20 => MainboardChipModel.WinbondW83L519D,
                _    => MainboardChipModel.WinbondW83637HF,
            };
        }

        /// <summary>
        /// Resolves the Winbond W83977 chip model.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <returns>The resolved Winbond W83977 chip model.</returns>
        private static MainboardChipModel ResolveW83977ChipModel(byte chipLow)
        {
            return chipLow switch
            {
                0x71 => MainboardChipModel.WinbondW83977AFGA,
                0x74 => MainboardChipModel.WinbondW83977ATF,
                _    => MainboardChipModel.WinbondW83977TF,
            };
        }

        /// <summary>
        /// Resolves a Nuvoton chip model from the 0xC7-family identifier.
        /// </summary>
        /// <param name="chipID">The chip ID used by the operation.</param>
        /// <returns>The resolved Nuvoton chip model.</returns>
        private static MainboardChipModel ResolveNctC7ChipModel(ushort chipID)
        {
            if (chipID == 0xC73A)
            {
                return MainboardChipModel.NuvotonNCT6685D;
            }

            return chipID < 0xC73A ? MainboardChipModel.NuvotonNCT6683DT : MainboardChipModel.NuvotonNCT6686D;
        }

        /// <summary>
        /// Resolves a Nuvoton chip model from the 0xD2-family identifier.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <returns>The resolved Nuvoton chip model.</returns>
        private static MainboardChipModel ResolveNctD2ChipModel(byte chipLow)
        {
            return chipLow switch
            {
                0x82 => MainboardChipModel.NuvotonNCT6116D,
                0x83 => MainboardChipModel.NuvotonNCT6122D6126D,
                0x84 => MainboardChipModel.NuvotonNCT6126D,
                0xB3 => MainboardChipModel.NuvotonNCT5525D,
                _    => MainboardChipModel.NuvotonNCT6116D,
            };
        }

        /// <summary>
        /// Resolves the Winbond W83667HGI chip model.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <returns>The resolved Winbond W83667HGI chip model.</returns>
        private static MainboardChipModel ResolveW83667HgiChipModel(byte chipLow)
        {
            return chipLow switch
            {
                0x72 => MainboardChipModel.WinbondW83667HGIA,
                0x73 => MainboardChipModel.WinbondW83667HGIB,
                _    => MainboardChipModel.WinbondW83667HGI,
            };
        }

        /// <summary>
        /// Resolves a Nuvoton chip model from the 0xD4-family identifier.
        /// </summary>
        /// <param name="chipID">The chip ID used by the operation.</param>
        /// <returns>The resolved Nuvoton chip model.</returns>
        private static MainboardChipModel ResolveNctD4ChipModel(ushort chipID)
        {
            // The low byte distinguishes pin-compatible D4-family variants; unknown revisions retain the base
            // NCT6796D identity so established boards do not lose monitoring support.
            switch (chipID)
            {
                case 0xD423: return MainboardChipModel.NuvotonNCT6796D;
                case 0xD42A: return MainboardChipModel.NuvotonNCT6796DR;
                case 0xD42B: return MainboardChipModel.NuvotonNCT6798D;
                case 0xD440:
                case 0xD441: return MainboardChipModel.NuvotonNCT6686A;
                case 0xD451: return MainboardChipModel.NuvotonNCT6797D;
                default:     return MainboardChipModel.NuvotonNCT6796D;
            }
        }

        /// <summary>
        /// Resolves a Nuvoton chip model from the 0xD8-family identifier.
        /// </summary>
        /// <param name="chipLow">The chip low used by the operation.</param>
        /// <returns>The resolved Nuvoton chip model.</returns>
        private static MainboardChipModel ResolveNctD8ChipModel(byte chipLow)
        {
            // D8-family chips share the high-byte signature but expose different register layouts by low-byte ID.
            switch (chipLow)
            {
                case 0x02: return MainboardChipModel.NuvotonNCT6799D;
                case 0x04: return MainboardChipModel.NuvotonNCT5584D;
                case 0x06: return MainboardChipModel.NuvotonNCT6701D;
                default:   return MainboardChipModel.NuvotonNCT6799D;
            }
        }

        /// <summary>
        /// Resolves Fintek chip model.
        /// </summary>
        /// <param name="chipID">The chip ID used by the operation.</param>
        /// <returns>The resolved Fintek chip model value.</returns>
        private static MainboardChipModel ResolveFintekChipModel(ushort chipID)
        {
            // NPCD379 revisions occupy a small ID range, whereas the remaining Fintek devices use exact IDs.
            if ((chipID & 0xFFF0) == 0x1C10)
            {
                return MainboardChipModel.FintekNpcd379Hakfx;
            }

            return chipID switch
            {
                0x0341 => MainboardChipModel.FintekF71806FGF71872,
                0x0406 => MainboardChipModel.FintekF71805FFG,
                0x0408 => MainboardChipModel.FintekF71809U,
                0x0501 => MainboardChipModel.FintekF71862F,
                0x0507 => MainboardChipModel.FintekF71858,
                0x0541 => MainboardChipModel.FintekF71882F71883,
                0x0581 => MainboardChipModel.FintekF8000,
                0x0601 => MainboardChipModel.FintekF71862FGF71863FG,
                0x0704 => MainboardChipModel.FintekF81865F,
                0x0723 => MainboardChipModel.FintekF71889F,
                0x0814 => MainboardChipModel.FintekF71869,
                0x0901 => MainboardChipModel.FintekF71808E,
                0x0909 => MainboardChipModel.FintekF71889ED,
                0x1001 => MainboardChipModel.FintekF71808A,
                0x1005 => MainboardChipModel.FintekF71879AF71889A,
                0x1007 => MainboardChipModel.FintekF71869AF71811,
                0x1014 => MainboardChipModel.FintekF71869AF71868AF71870A,
                0x101D => MainboardChipModel.FintekF81866,
                0x1106 => MainboardChipModel.FintekF71878ADF71868AD,
                0x1117 => MainboardChipModel.FintekF71877,
                0x1118 => MainboardChipModel.FintekF71811F71812,
                0x150F => MainboardChipModel.FintekF81804U,
                _      => MainboardChipModel.Unknown,
            };
        }

        #endregion
    }
}
