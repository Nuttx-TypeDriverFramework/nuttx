using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using CSConfig.Hardware;

namespace CSConfig.NuttX;

public static class OnChipHeapSpecEmitter
{
    public const uint SpecVersion = 1u;

    public static string Emit(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);

        var main = profile.MainPlatform;
        var chip = main.Chip;

        ulong krnCpuBase = 0UL;
        ulong krnSize = 0UL;
        if (chip.Identity.TryGetValue("ram_base", out string? ramBaseText))
            FlashLayoutValidator.TryParseUInt64(ramBaseText, out krnCpuBase);
        if (chip.Identity.TryGetValue("ram_bytes", out string? ramBytesText))
            FlashLayoutValidator.TryParseUInt64(ramBytesText, out krnSize);

        using var ms = new MemoryStream();
        using (var writer = new Utf8JsonWriter(ms, new JsonWriterOptions
        {
            Indented = true,
            Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping
        }))
        {
            writer.WriteStartObject();
            writer.WriteNumber("version", SpecVersion);

            writer.WritePropertyName("krn_heap_range");
            writer.WriteStartObject();
            writer.WriteNumber("cpu_base", krnCpuBase);
            writer.WriteNumber("size", krnSize);
            writer.WriteEndObject();

            writer.WritePropertyName("onchip_windows");
            writer.WriteStartArray();
            foreach (var w in chip.MemoryWindows)
            {
                writer.WriteStartObject();
                writer.WriteString("name", w.Name);
                writer.WriteNumber("cpu_base", w.CpuBase);
                writer.WriteNumber("dma_base", w.DmaBase);
                writer.WriteNumber("size", w.Size);
                writer.WriteNumber("master_mask", w.MasterMask);
                writer.WriteNumber("access", (uint)w.Access);
                writer.WriteNumber("cache_line_bytes", w.CacheLineBytes);
                writer.WriteEndObject();
            }
            writer.WriteEndArray();

            writer.WritePropertyName("manual_heap_windows");
            writer.WriteStartArray();
            foreach (var name in main.Firmware.ManualHeapWindows
                .Where(s => !string.IsNullOrWhiteSpace(s))
                .Select(s => s.Trim())
                .OrderBy(s => s, StringComparer.Ordinal))
            {
                writer.WriteStringValue(name);
            }
            writer.WriteEndArray();

            writer.WritePropertyName("board_budgets");
            writer.WriteStartArray();
            WriteBoardBudgets(writer, main);
            foreach (var derived in profile.DerivedBoards.OrderBy(d => d.Platform.BoardName, StringComparer.Ordinal))
            {
                WriteBoardBudgets(writer, derived.Platform);
            }
            writer.WriteEndArray();

            writer.WriteEndObject();
        }

        return Encoding.UTF8.GetString(ms.ToArray()).Replace("\r\n", "\n") + "\n";
    }

    private static void WriteBoardBudgets(Utf8JsonWriter writer, IPlatform platform)
    {
        writer.WriteStartObject();
        writer.WriteString("board", platform.BoardName);
        writer.WritePropertyName("budgets");
        writer.WriteStartArray();

        var chip = platform.Chip;
        if (chip.PlatformDmaBudgets is { Count: > 0 } platformBudgets)
        {
            foreach (var b in platformBudgets)
            {
                if (b.Bytes == 0u)
                    continue;
                WriteBudgetEntry(writer, chip.Name, b);
            }
        }

        foreach (var dev in platform.Devices)
        {
            if (dev is IDmaRegionConsumer consumer && consumer.DmaRegionBudgets is { Count: > 0 } devBudgets)
            {
                foreach (var b in devBudgets)
                {
                    if (b.Bytes == 0u)
                        continue;
                    WriteBudgetEntry(writer, dev.Name, b);
                }
            }
        }

        writer.WriteEndArray();
        writer.WriteEndObject();
    }

    private static void WriteBudgetEntry(Utf8JsonWriter writer, string owner, DmaRegionBudget budget)
    {
        string purpose = string.IsNullOrWhiteSpace(budget.Purpose) ? "DMA buffer" : budget.Purpose;
        writer.WriteStartObject();
        writer.WriteString("owner", owner);
        writer.WriteNumber("master_id", budget.MasterId);
        writer.WriteNumber("bytes", budget.Bytes);
        writer.WriteNumber("align_bytes", budget.AlignBytes);
        writer.WriteString("purpose", purpose);
        writer.WriteEndObject();
    }
}
