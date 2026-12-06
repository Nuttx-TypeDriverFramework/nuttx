using System.Globalization;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class FlashLayoutValidator
{
    public static bool TryGetFlashBounds(IChip chip, out ulong flashBase, out ulong flashBytes)
    {
        ArgumentNullException.ThrowIfNull(chip);
        flashBase = 0;
        flashBytes = 0;

        if (!chip.Identity.TryGetValue("flash_bytes", out var bytesText) ||
            !ulong.TryParse(bytesText, NumberStyles.Integer, CultureInfo.InvariantCulture, out flashBytes) ||
            flashBytes == 0)
        {
            return false;
        }

        if (!chip.Identity.TryGetValue("flash_base", out var baseText) ||
            !TryParseUInt64(baseText, out flashBase))
        {
            flashBase = 0;
            flashBytes = 0;
            return false;
        }

        return true;
    }

    public static bool TryParseUInt64(string? text, out ulong value)
    {
        value = 0;
        if (string.IsNullOrWhiteSpace(text))
            return false;
        string trimmed = text.Trim();
        if (trimmed.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
        {
            return ulong.TryParse(trimmed.AsSpan(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out value);
        }
        return ulong.TryParse(trimmed, NumberStyles.Integer, CultureInfo.InvariantCulture, out value);
    }

    public static void ValidateDtbPartition(
        IChip chip,
        DtbPartition partition,
        string sourceFile,
        ValidationContext? ctx = null)
    {
        ArgumentNullException.ThrowIfNull(chip);
        ArgumentNullException.ThrowIfNull(partition);

        SourceRef src = partition.Source ?? new SourceRef(sourceFile, nameof(FirmwareDecl.Dtb));

        void Report(string category, string message)
        {
            if (ctx != null)
                ctx.Error(src, category, message);
            else
                throw new InvalidDataException($"{src.File}:{src.Member} {category}: {message}");
        }

        if (partition.Size == 0)
        {
            Report("OSCFG_CONFIG_MISSING", "Firmware.Dtb partition size must be greater than 0.");
            return;
        }

        if (partition.Address > ulong.MaxValue - partition.Size)
        {
            Report("OSCFG_CONFIG_MISSING",
                $"Firmware.Dtb partition (0x{partition.Address:x8} + {partition.Size}) overflows 64-bit address space.");
            return;
        }

        if (partition.Address > uint.MaxValue || partition.Address + partition.Size > 0x1_0000_0000UL)
        {
            Report("OSCFG_CONFIG_MISSING",
                $"Firmware.Dtb partition [0x{partition.Address:x}, 0x{partition.Address + partition.Size:x}) exceeds 32-bit addressable Flash/Intel-HEX space.");
            return;
        }

        if (TryGetFlashBounds(chip, out ulong flashBase, out ulong flashBytes))
        {
            if (flashBase > ulong.MaxValue - flashBytes)
            {
                Report("OSCFG_CONFIG_MISSING", "Chip flash bounds overflow 64-bit address space.");
                return;
            }

            ulong flashEnd = flashBase + flashBytes;
            ulong dtbEnd = partition.Address + partition.Size;
            if (partition.Address < flashBase || dtbEnd > flashEnd)
            {
                Report("OSCFG_CONFIG_MISSING",
                    $"Firmware.Dtb partition [0x{partition.Address:x8}, 0x{dtbEnd:x8}) lies outside chip flash [0x{flashBase:x8}, 0x{flashEnd:x8}).");
            }
        }
    }
}
