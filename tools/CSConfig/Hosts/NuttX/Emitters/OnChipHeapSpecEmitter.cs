using System.Numerics;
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
        ValidateSingleLineRequired(main.BoardName, "OSCFG_TOPOLOGY", "BoardName");
        ValidateSingleLineRequired(chip.Name, "OSCFG_TOPOLOGY", "Chip.Name");

        ulong krnCpuBase = 0UL;
        ulong krnSize = 0UL;
        if (chip.Identity.TryGetValue("ram_base", out string? ramBaseText) &&
            !FlashLayoutValidator.TryParseUInt64(ramBaseText, out krnCpuBase))
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Chip '{chip.Name}' Identity['ram_base'] '{ramBaseText}' is not a valid unsigned integer.");
        }
        if (chip.Identity.TryGetValue("ram_bytes", out string? ramBytesText) &&
            !FlashLayoutValidator.TryParseUInt64(ramBytesText, out krnSize))
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Chip '{chip.Name}' Identity['ram_bytes'] '{ramBytesText}' is not a valid unsigned integer.");
        }

        var validatedOnChipWindows = BuildValidatedOnChipWindows(chip, out _);
        string[] canonicalManualHeapWindows = NuttXPlatform.ResolveCanonicalManualHeapWindows(main);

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
            foreach (var w in validatedOnChipWindows)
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
            foreach (var name in canonicalManualHeapWindows)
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

    private static void ValidateSingleLineRequired(string? value, string category, string subject)
    {
        if (!CValueValidation.TryValidateSingleLineStrictUtf8(value, out string? utf8Err))
            throw new InvalidDataException($"{category}: {subject} {utf8Err}");
        if (string.IsNullOrWhiteSpace(value))
            throw new InvalidDataException($"{category}: {subject} must not be empty or whitespace.");
    }

    private static List<MemoryWindow> BuildValidatedOnChipWindows(
        IChip chip,
        out Dictionary<string, MemoryWindow> byName)
    {
        if (chip.MemoryWindows is null)
        {
            throw new InvalidDataException(
                $"OSCFG_DMA_DOMAIN: Chip '{chip.Name}' MemoryWindows must not be null.");
        }

        var validated = new List<MemoryWindow>(chip.MemoryWindows.Count);
        byName = new Dictionary<string, MemoryWindow>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in chip.MemoryWindows)
        {
            if (w is null)
            {
                throw new InvalidDataException(
                    $"OSCFG_DMA_DOMAIN: Chip '{chip.Name}' MemoryWindows must not contain null entries.");
            }
            if (!CValueValidation.TryValidateSingleLineStrictUtf8(w.Name, out string? winNameErr))
            {
                throw new InvalidDataException(
                    $"OSCFG_DMA_DOMAIN: Chip '{chip.Name}' MemoryWindow name {winNameErr}");
            }
            if (string.IsNullOrWhiteSpace(w.Name))
            {
                throw new InvalidDataException(
                    $"OSCFG_DMA_DOMAIN: Chip '{chip.Name}' MemoryWindow name must not be empty.");
            }
            validated.Add(w);
            byName.TryAdd(w.Name.Trim(), w);
        }

        return validated;
    }

    private static void WriteBoardBudgets(Utf8JsonWriter writer, IPlatform platform)
    {
        ValidateSingleLineRequired(platform.BoardName, "OSCFG_TOPOLOGY", "BoardName");
        var chip = platform.Chip;
        ValidateSingleLineRequired(chip.Name, "OSCFG_TOPOLOGY", "Chip.Name");
        _ = BuildValidatedOnChipWindows(chip, out var onChipByName);

        writer.WriteStartObject();
        writer.WriteString("board", platform.BoardName);
        writer.WritePropertyName("budgets");
        writer.WriteStartArray();

        // Emit CRefStorage budgets ("window" for explicit domain, "tier": "onchip_fast" for omitted domain)
        // BEFORE master-routed DmaRegionBudgets (matches runtime causality: DTB decode precedes Stage 10..60 probe).
        foreach (var dev in platform.Devices)
        {
            if (dev is null)
            {
                throw new InvalidDataException(
                    $"OSCFG_TOPOLOGY: Board '{platform.BoardName}' Devices must not contain null entries.");
            }
            ValidateSingleLineRequired(dev.Name, "OSCFG_TOPOLOGY", $"Device name on board '{platform.BoardName}'");

            var storages = StorageLayoutBuilder.CollectUniqueDeviceCRefStorages(dev, throwOnMalformed: true);
            foreach (var st in storages)
            {
                if (st is null)
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Device '{dev.Name}' contains a null StorageRequest.");
                }
                if (!CValueValidation.TryValidateSingleLineStrictUtf8(st.Name, out string? nameUtf8Err))
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Device '{dev.Name}' storage name {nameUtf8Err}");
                }
                if (string.IsNullOrWhiteSpace(st.Name))
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Device '{dev.Name}' storage name must not be empty or whitespace.");
                }
                if (st.Bytes == 0u)
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Device '{dev.Name}' storage '{st.Name}' must specify a non-zero byte length.");
                }
                if (st.Align != 0u && !BitOperations.IsPow2(st.Align))
                {
                    throw new InvalidDataException(
                        $"OSCFG_DMA_DOMAIN: Device '{dev.Name}' storage '{st.Name}' alignment ({st.Align}) must be a power of two.");
                }
                if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(st.MemoryDomain, out string? reqDom, out string? utf8Err))
                {
                    throw new InvalidDataException(
                        $"OSCFG_CONFIG_MISSING: Device '{dev.Name}' storage '{st.Name}' memory domain {utf8Err}");
                }

                if (reqDom is not null)
                {
                    string windowName = onChipByName.TryGetValue(reqDom, out var win) ? win.Name.Trim() : reqDom;
                    WriteStorageBudgetEntry(writer, dev.Name, "window", windowName, st);
                }
                else
                {
                    WriteStorageBudgetEntry(writer, dev.Name, "tier", "onchip_fast", st);
                }
            }
        }

        if (chip.PlatformDmaBudgets is { Count: > 0 } platformBudgets)
        {
            foreach (var b in platformBudgets)
                WriteBudgetEntry(writer, chip.Name, b);
        }

        foreach (var dev in platform.Devices)
        {
            if (dev is IDmaRegionConsumer consumer && consumer.DmaRegionBudgets is { Count: > 0 } devBudgets)
            {
                foreach (var b in devBudgets)
                    WriteBudgetEntry(writer, dev.Name, b);
            }
        }

        writer.WriteEndArray();
        writer.WriteEndObject();
    }

    private static void WriteStorageBudgetEntry(
        Utf8JsonWriter writer,
        string owner,
        string routingKey,
        string routingValue,
        StorageRequest storage)
    {
        uint alignBytes = storage.Align == 0u ? 1u : storage.Align;
        writer.WriteStartObject();
        writer.WriteString("owner", owner);
        writer.WriteString(routingKey, routingValue);
        writer.WriteNumber("bytes", storage.Bytes);
        writer.WriteNumber("align_bytes", alignBytes);
        writer.WriteString("purpose", storage.Name);
        writer.WriteEndObject();
    }

    private static void WriteBudgetEntry(Utf8JsonWriter writer, string owner, DmaRegionBudget budget)
    {
        if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(budget.Purpose, out string? normalizedPurpose, out string? purposeUtf8Err))
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: DMA budget purpose for '{owner}' {purposeUtf8Err}");
        }
        if (budget.Bytes == 0u)
            return;

        string purpose = normalizedPurpose ?? "DMA buffer";
        if (budget.MasterId >= 64u)
        {
            throw new InvalidDataException(
                $"OSCFG_DMA_DOMAIN: DMA budget '{purpose}' for '{owner}' has invalid master ID {budget.MasterId} (must be 0..63).");
        }
        if (budget.AlignBytes != 0u && !BitOperations.IsPow2(budget.AlignBytes))
        {
            throw new InvalidDataException(
                $"OSCFG_DMA_DOMAIN: DMA budget '{purpose}' for '{owner}' alignment ({budget.AlignBytes}) must be 0 or a power of two.");
        }

        writer.WriteStartObject();
        writer.WriteString("owner", owner);
        writer.WriteNumber("master_id", budget.MasterId);
        writer.WriteNumber("bytes", budget.Bytes);
        writer.WriteNumber("align_bytes", budget.AlignBytes);
        writer.WriteString("purpose", purpose);
        writer.WriteEndObject();
    }
}
