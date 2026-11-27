using System.Globalization;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed record FirmwareAliasSpec(
    string AliasName,
    FamilyRef Family,
    bool Optional,
    string SnakeName,
    string UpperSnakeName);

internal sealed record FieldSchemaEntry(
    string Name,
    FieldSchemaKind Kind,
    CIntKind IntKind,
    StructSchema? NestedStruct,
    string? ElementCType,
    StructSchema? ArrayElementStruct,
    uint MaxCount);

internal enum FieldSchemaKind
{
    Int,
    Bool,
    Str,
    Struct,
    Array,
    RefNode,
    RefProvider,
    RefStorage,
    PtrOrNull
}

internal sealed class StructSchema
{
    public required string CTypeName { get; init; }
    public List<FieldSchemaEntry> Fields { get; } = [];
}

internal static class EmitterHelpers
{
    private static readonly UTF8Encoding StrictUtf8 = new(encoderShouldEmitUTF8Identifier: false, throwOnInvalidBytes: true);
    private static readonly Regex FormattedDiagRegex = new(
        @"^(?<file>(?:[A-Za-z]:)?[^:\r\n]+):(?<member>[^:\s]+)\s+(?<cat>OSCFG_[A-Z0-9_]+):\s*(?<desc>.+)$",
        RegexOptions.CultureInvariant);
    private static readonly Regex LeadingOscfgRegex = new(
        @"^(?<cat>OSCFG_[A-Z0-9_]+):\s*(?<desc>.*)$",
        RegexOptions.CultureInvariant);

    public static bool IsSupportedFamilyName(string? familyName) =>
        familyName?.ToLowerInvariant() is "uart" or "spi" or "i2c" or "mtd";

    public static SourceRef NormalizeSourceRef(SourceRef src, string? sourceRootDirectory)
    {
        ArgumentNullException.ThrowIfNull(src);
        string file = string.IsNullOrWhiteSpace(src.File) ? "board.cs" : src.File;
        string member = string.IsNullOrWhiteSpace(src.Member) ? nameof(BoardDefinition) : src.Member;

        if (!string.IsNullOrWhiteSpace(sourceRootDirectory) && Path.IsPathRooted(file))
        {
            try
            {
                string rootFull = Path.GetFullPath(sourceRootDirectory).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
                string fileFull = Path.GetFullPath(file);
                var cmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
                if (fileFull.Equals(rootFull, cmp) ||
                    fileFull.StartsWith(rootFull + Path.DirectorySeparatorChar, cmp) ||
                    fileFull.StartsWith(rootFull + Path.AltDirectorySeparatorChar, cmp))
                {
                    file = Path.GetRelativePath(rootFull, fileFull).Replace('\\', '/');
                }
            }
            catch
            {
                // Keep original path if not a valid filesystem path.
            }
        }
        else if (file.Contains('\\'))
        {
            file = file.Replace('\\', '/');
        }

        return new SourceRef(file, member);
    }

    public static string StripOscfgPrefix(string message)
    {
        string current = message.TrimStart();
        while (true)
        {
            var m = LeadingOscfgRegex.Match(current);
            if (!m.Success)
                break;
            current = m.Groups["desc"].Value.TrimStart();
        }
        return current;
    }

    public static string MapLegacyCategory(string rawCategory, string description, string defaultCategory = "OSCFG_TOPOLOGY")
    {
        switch (rawCategory)
        {
            case "OSCFG_PIN_CONFLICT":
            case "OSCFG_CLOCK_CONFLICT":
            case "OSCFG_DMA_EXHAUSTED":
            case "OSCFG_DMA_DOMAIN":
            case "OSCFG_CONFIG_MISSING":
            case "OSCFG_TOPOLOGY":
                return rawCategory;

            case "OSCFG_CLOCK":
                return "OSCFG_CLOCK_CONFLICT";

            case "OSCFG_SCHEMA_VERSION":
            case "OSCFG_RANGE":
                return "OSCFG_CONFIG_MISSING";

            case "OSCFG_BUDGET":
                return description.Contains("DMA", StringComparison.OrdinalIgnoreCase) ||
                       description.Contains("domain", StringComparison.OrdinalIgnoreCase) ||
                       description.Contains("cache line", StringComparison.OrdinalIgnoreCase) ||
                       description.Contains("memory window", StringComparison.OrdinalIgnoreCase)
                    ? "OSCFG_DMA_DOMAIN"
                    : "OSCFG_CONFIG_MISSING";

            case "OSCFG_REFERENCE":
                if (description.Contains("DMA1/2", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("DMA stream", StringComparison.OrdinalIgnoreCase))
                {
                    return "OSCFG_DMA_EXHAUSTED";
                }
                if (description.Contains("pin is not bonded", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("does not carry", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("AF", StringComparison.Ordinal) ||
                    description.Contains("UART pins", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("flow control", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("GPIO", StringComparison.OrdinalIgnoreCase))
                {
                    return "OSCFG_PIN_CONFLICT";
                }
                if (description.Contains("peripheral unavailable", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("LPUART1", StringComparison.OrdinalIgnoreCase) ||
                    description.Contains("mixed chip instances", StringComparison.OrdinalIgnoreCase))
                {
                    return "OSCFG_TOPOLOGY";
                }
                return defaultCategory;

            default:
                return defaultCategory;
        }
    }

    public static void NormalizeDiagnosticException(
        Exception ex,
        SourceRef fallbackSource,
        string? sourceRootDirectory,
        ValidationContext ctx,
        string defaultCategory = "OSCFG_TOPOLOGY")
    {
        ArgumentNullException.ThrowIfNull(ex);
        ArgumentNullException.ThrowIfNull(fallbackSource);
        ArgumentNullException.ThrowIfNull(ctx);

        Exception unwrapped = ex;
        while (unwrapped is TargetInvocationException or TypeInitializationException && unwrapped.InnerException is not null)
            unwrapped = unwrapped.InnerException;

        string fallbackCat = unwrapped is KeyNotFoundException ? "OSCFG_TOPOLOGY" : defaultCategory;
        SourceRef normFallback = NormalizeSourceRef(fallbackSource, sourceRootDirectory);
        string raw = unwrapped.Message ?? unwrapped.GetType().Name;
        string[] lines = raw.Split(["\r\n", "\n"], StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        if (lines.Length == 0)
        {
            ctx.Error(normFallback, fallbackCat, unwrapped.GetType().Name);
            return;
        }

        foreach (string line in lines)
        {
            var formatted = FormattedDiagRegex.Match(line);
            if (formatted.Success)
            {
                var src = NormalizeSourceRef(
                    new SourceRef(formatted.Groups["file"].Value, formatted.Groups["member"].Value),
                    sourceRootDirectory);
                string cleanDesc = StripOscfgPrefix(formatted.Groups["desc"].Value);
                string cat = MapLegacyCategory(formatted.Groups["cat"].Value, cleanDesc, fallbackCat);
                ctx.Error(src, cat, string.IsNullOrWhiteSpace(cleanDesc) ? line : cleanDesc);
                continue;
            }

            var oscfgOnly = LeadingOscfgRegex.Match(line);
            if (oscfgOnly.Success)
            {
                string cleanDesc = StripOscfgPrefix(oscfgOnly.Groups["desc"].Value);
                string cat = MapLegacyCategory(oscfgOnly.Groups["cat"].Value, cleanDesc, fallbackCat);
                ctx.Error(normFallback, cat, string.IsNullOrWhiteSpace(cleanDesc) ? line : cleanDesc);
                continue;
            }

            ctx.Error(normFallback, fallbackCat, line);
        }
    }

    public static string FormatExceptionDiagnostic(
        Exception ex,
        SourceRef fallbackSource,
        string? sourceRootDirectory,
        string defaultCategory = "OSCFG_TOPOLOGY")
    {
        var ctx = new ValidationContext();
        NormalizeDiagnosticException(ex, fallbackSource, sourceRootDirectory, ctx, defaultCategory);
        return string.Join(Environment.NewLine, ctx.Errors.Select(e => e.Format()));
    }

    public static IReadOnlyList<FirmwareAliasSpec> CollectFirmwareAliases(
        IPlatform mainPlatform,
        SourceRef? aliasSource = null,
        SourceRef? optionalAliasSource = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        SourceRef reqSrc = aliasSource ?? new SourceRef(
            mainPlatform.Source?.File ?? mainPlatform.BoardName,
            nameof(BoardDefinition.Aliases));
        SourceRef optSrc = optionalAliasSource ?? new SourceRef(
            mainPlatform.Source?.File ?? mainPlatform.BoardName,
            nameof(FirmwareDecl.OptionalAliases));

        var devicesByName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in mainPlatform.Devices)
            devicesByName.TryAdd(d.Name, d);

        var specs = new List<FirmwareAliasSpec>();
        var seenRaw = new HashSet<string>(StringComparer.Ordinal);
        var seenSnake = new HashSet<string>(StringComparer.Ordinal);

        void AddAlias(string rawAlias, FamilyRef family, bool optional, SourceRef src)
        {
            if (string.IsNullOrWhiteSpace(rawAlias))
                throw new InvalidDataException($"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias name must not be empty.");
            if (!IsValidAliasName(rawAlias))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias name '{rawAlias}' must be non-empty printable ASCII without whitespace or '/'.");
            }
            if (!seenRaw.Add(rawAlias))
                throw new InvalidDataException($"{src.File}:{src.Member} OSCFG_TOPOLOGY: Duplicate firmware alias '{rawAlias}'.");

            string snake = ToSnakeIdentifier(rawAlias);
            if (!CValueEmitter.IsValidIdentifier(snake))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias '{rawAlias}' produces invalid C identifier '{snake}'.");
            }
            if (!seenSnake.Add(snake))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias '{rawAlias}' collides with another alias C identifier 'g_os_alias_{snake}'.");
            }

            specs.Add(new FirmwareAliasSpec(rawAlias, family, optional, snake, snake.ToUpperInvariant()));
        }

        foreach (var (alias, target) in mainPlatform.Aliases.OrderBy(kv => kv.Key, StringComparer.Ordinal))
        {
            if (!devicesByName.TryGetValue(target, out var dev))
            {
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Main board alias '{alias}' points to missing device '{target}'.");
            }
            AddAlias(alias, dev.Family, optional: false, reqSrc);
        }

        foreach (var (optAlias, optFamily) in mainPlatform.Firmware.OptionalAliases)
        {
            if (optFamily is null)
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Optional alias '{optAlias}' must specify a FamilyRef.");
            AddAlias(optAlias, optFamily, optional: true, optSrc);
        }

        specs.Sort((a, b) => StringComparer.Ordinal.Compare(a.AliasName, b.AliasName));
        return specs;
    }

    public static bool IsValidAliasName(string? alias) =>
        !string.IsNullOrEmpty(alias) && alias.All(static c => c is >= '!' and <= '~' and not '/');

    public static string ToSnakeIdentifier(string raw)
    {
        if (string.IsNullOrEmpty(raw))
            return string.Empty;

        var sb = new StringBuilder(raw.Length);
        foreach (char c in raw)
        {
            if (char.IsAsciiLetterOrDigit(c) || c == '_')
                sb.Append(char.ToLowerInvariant(c));
            else
                sb.Append('_');
        }
        return sb.ToString();
    }

    public static string SanitizeSymbolFragment(string raw)
    {
        if (string.IsNullOrEmpty(raw))
            return "item";

        var sb = new StringBuilder(raw.Length);
        foreach (char c in raw)
        {
            if (char.IsAsciiLetterOrDigit(c) || c == '_')
                sb.Append(char.ToLowerInvariant(c));
            else
                sb.Append('_');
        }

        string s = sb.ToString();
        if (!char.IsAsciiLetter(s[0]) && s[0] != '_')
            s = "_" + s;
        return s;
    }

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

    public static Dictionary<DriverRef, StructSchema?> BuildFirmwareDriverSchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<DriverRef, StructSchema?>();
        foreach (var drv in mainPlatform.IncludedDrivers)
        {
            var values = mainPlatform.Devices.Where(d => d.Driver == drv).Select(d => d.HwConfig);
            if (drv.ConfigSchema is { } drvProto)
                values = values.Prepend(drvProto);
            map[drv] = MergeSchemas(values, drv.ConfigType.Name);
        }
        return map;
    }

    public static Dictionary<FamilyRef, StructSchema?> BuildFirmwareFamilySchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<FamilyRef, StructSchema?>();
        foreach (var fam in mainPlatform.IncludedFamilies)
        {
            var values = mainPlatform.Devices.Where(d => d.Family == fam).Select(d => d.FamilyConfig);
            if (fam.ConfigSchema is { } famProto)
                values = values.Prepend(famProto);
            map[fam] = MergeSchemas(values, fam.FamilyConfigType.Name);
        }
        return map;
    }

    public static Dictionary<string, StructSchema?> BuildFirmwareProviderSchemas(IPlatform mainPlatform)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        var map = new Dictionary<string, StructSchema?>(StringComparer.Ordinal);
        foreach (var prov in mainPlatform.Providers)
        {
            var values = mainPlatform.Devices
                .SelectMany(d => d.Resources)
                .Where(r => string.Equals(r.Provider.Symbol, prov.Symbol, StringComparison.Ordinal))
                .Select(r => r.Config);
            if (prov.ConfigSchema is { } provProto)
                values = values.Prepend(provProto);
            map[prov.Symbol] = MergeSchemas(values, prov.ConfigType.Name);
        }
        return map;
    }

    public static void ValidateDerivedConfigAgainstSchema(
        StructSchema? firmwareSchema,
        CValue derivedValue,
        string expectedTypeName,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(derivedValue);
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(ctx);

        if (derivedValue is CNull)
        {
            if (firmwareSchema is not null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} is CNull, but firmware schema expects CStruct '{firmwareSchema.CTypeName}'.");
            }
            return;
        }

        if (derivedValue is not CStruct st)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} must be CStruct '{expectedTypeName}', got '{derivedValue.GetType().Name}'.");
            return;
        }

        if (firmwareSchema is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} provides CStruct '{st.Type.Name}', but firmware has no decode schema for '{expectedTypeName}'.");
            return;
        }

        ValidateStructAgainstSchema(firmwareSchema, st, source, subjectLabel, ctx, checkTypeName: false);
    }

    private static void ValidateStructAgainstSchema(
        StructSchema expectedSchema,
        CStruct actualStruct,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx,
        bool checkTypeName = true)
    {
        if (checkTypeName && !string.Equals(expectedSchema.CTypeName, actualStruct.Type.Name, StringComparison.Ordinal))
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} struct type mismatch: expected '{expectedSchema.CTypeName}', got '{actualStruct.Type.Name}'.");
            return;
        }

        if (expectedSchema.Fields.Count != actualStruct.Fields.Count)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} struct '{expectedSchema.CTypeName}' field count mismatch: expected {expectedSchema.Fields.Count}, got {actualStruct.Fields.Count}.");
            return;
        }

        for (int i = 0; i < actualStruct.Fields.Count; i++)
        {
            var expected = expectedSchema.Fields[i];
            var actual = actualStruct.Fields[i];
            if (!string.Equals(expected.Name, actual.Name, StringComparison.Ordinal))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} struct '{expectedSchema.CTypeName}' field[{i}] mismatch: expected '{expected.Name}', got '{actual.Name}'.");
                continue;
            }

            ValidateFieldAgainstSchema(expected, actual.Value, expectedSchema.CTypeName, source, subjectLabel, ctx);
        }
    }

    private static void ValidateFieldAgainstSchema(
        FieldSchemaEntry expected,
        CValue actualValue,
        string parentStructName,
        SourceRef source,
        string subjectLabel,
        ValidationContext ctx)
    {
        if (expected.Kind == FieldSchemaKind.PtrOrNull)
        {
            if (actualValue is not CNull)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} field '{parentStructName}.{expected.Name}' cannot provide '{actualValue.GetType().Name}' where firmware schema only permits CNull.");
            }
            return;
        }

        if (actualValue is CNull)
        {
            if (expected.Kind != FieldSchemaKind.Struct)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} field '{parentStructName}.{expected.Name}' ({expected.Kind}) cannot be CNull.");
            }
            return;
        }

        FieldSchemaEntry actual;
        try
        {
            actual = BuildFieldSchema(expected.Name, actualValue);
        }
        catch (InvalidDataException ex)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: {StripOscfgPrefix(ex.Message)}");
            return;
        }

        if (expected.Kind != actual.Kind)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' kind mismatch: expected {expected.Kind}, got {actual.Kind}.");
            return;
        }

        if (expected.Kind == FieldSchemaKind.Int && expected.IntKind != actual.IntKind)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' integer kind mismatch: expected {expected.IntKind}, got {actual.IntKind}.");
            return;
        }

        if (expected.Kind == FieldSchemaKind.Struct && expected.NestedStruct != null && actualValue is CStruct stNested)
        {
            ValidateStructAgainstSchema(expected.NestedStruct, stNested, source, subjectLabel, ctx);
            return;
        }

        if (expected.Kind == FieldSchemaKind.Array && actualValue is CArray arrActual)
        {
            if (!string.Equals(expected.ElementCType, arrActual.Element.Name, StringComparison.Ordinal))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' element type mismatch: expected '{expected.ElementCType}', got '{arrActual.Element.Name}'.");
            }

            if ((uint)arrActual.Items.Count > expected.MaxCount)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' has {arrActual.Items.Count} item(s), exceeding firmware max_count ({expected.MaxCount}).");
            }

            if (expected.ArrayElementStruct != null)
            {
                foreach (var item in arrActual.Items)
                {
                    if (item is CStruct stItem)
                    {
                        ValidateStructAgainstSchema(expected.ArrayElementStruct, stItem, source, subjectLabel, ctx);
                    }
                    else
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel} array field '{parentStructName}.{expected.Name}' element must be CStruct '{expected.ArrayElementStruct.CTypeName}', got '{item.GetType().Name}'.");
                    }
                }
            }
            else if (actual.ArrayElementStruct != null)
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' contains CStruct elements, but firmware schema expects scalar elements '{expected.ElementCType}'.");
            }
        }
    }

    public static StructSchema? MergeSchemas(IEnumerable<CValue> values, string? expectedTypeName = null)
    {
        StructSchema? merged = null;
        foreach (var val in values)
        {
            if (val is CNull)
                continue;
            if (val is not CStruct st)
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Expected CStruct or CNull for config schema, got '{val.GetType().Name}'.");
            }

            string typeName = expectedTypeName ?? st.Type.Name;
            if (merged is null)
            {
                merged = BuildStructSchema(st, typeName);
            }
            else
            {
                MergeIntoStructSchema(merged, st);
            }
        }
        return merged;
    }

    private static StructSchema BuildStructSchema(CStruct st, string typeName)
    {
        var schema = new StructSchema { CTypeName = typeName };
        var indexByName = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (var field in st.Fields)
        {
            if (!CValueEmitter.IsValidIdentifier(field.Name))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Invalid C field identifier '{field.Name}' in struct '{st.Type.Name}'.");
            if (indexByName.ContainsKey(field.Name))
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Duplicate field '{field.Name}' in struct '{st.Type.Name}'.");

            indexByName.Add(field.Name, schema.Fields.Count);
            schema.Fields.Add(BuildFieldSchema(field.Name, field.Value));
        }
        return schema;
    }

    private static void MergeIntoStructSchema(StructSchema target, CStruct st)
    {
        if (target.Fields.Count != st.Fields.Count)
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' field count mismatch ({target.Fields.Count} vs {st.Fields.Count}).");
        }

        for (int i = 0; i < st.Fields.Count; i++)
        {
            var incoming = st.Fields[i];
            var existing = target.Fields[i];
            if (!string.Equals(existing.Name, incoming.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Struct '{target.CTypeName}' field[{i}] mismatch ('{existing.Name}' vs '{incoming.Name}').");
            }

            target.Fields[i] = MergeFieldSchema(existing, incoming.Value, target.CTypeName);
        }
    }

    private static FieldSchemaEntry BuildFieldSchema(string name, CValue value)
    {
        switch (value)
        {
            case CInt i:
                return new FieldSchemaEntry(name, FieldSchemaKind.Int, NormalizeIntKind(i.Kind), null, null, null, 0u);

            case CBool:
                return new FieldSchemaEntry(name, FieldSchemaKind.Bool, CIntKind.U8, null, null, null, 0u);

            case CStr:
                return new FieldSchemaEntry(name, FieldSchemaKind.Str, CIntKind.U32, null, null, null, 0u);

            case CIdent id:
                if (id.NumericValue.HasValue)
                    return new FieldSchemaEntry(name, FieldSchemaKind.Int, NormalizeIntKind(id.NumericKind), null, null, null, 0u);
                return new FieldSchemaEntry(name, FieldSchemaKind.Str, CIntKind.U32, null, null, null, 0u);

            case CNull:
                return new FieldSchemaEntry(name, FieldSchemaKind.PtrOrNull, CIntKind.U32, null, null, null, 0u);

            case CRefNode:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefNode, CIntKind.U32, null, null, null, 0u);

            case CRefProvider:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefProvider, CIntKind.U32, null, null, null, 0u);

            case CRefStorage:
                return new FieldSchemaEntry(name, FieldSchemaKind.RefStorage, CIntKind.U32, null, null, null, 0u);

            case CStruct st:
                return new FieldSchemaEntry(
                    name,
                    FieldSchemaKind.Struct,
                    CIntKind.U32,
                    BuildStructSchema(st, st.Type.Name),
                    null,
                    null,
                    0u);

            case CArray arr:
            {
                if (arr.Items.Count == 0)
                    throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Empty CArray for field '{name}' is forbidden.");

                StructSchema? elemSchema = null;
                if (arr.Items.All(it => it is CStruct))
                    elemSchema = MergeSchemas(arr.Items, arr.Element.Name);

                return new FieldSchemaEntry(
                    name,
                    FieldSchemaKind.Array,
                    CIntKind.U32,
                    null,
                    arr.Element.Name,
                    elemSchema,
                    checked((uint)arr.Items.Count));
            }

            default:
                throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported CValue subtype '{value.GetType().Name}'.");
        }
    }

    private static FieldSchemaEntry MergeFieldSchema(FieldSchemaEntry existing, CValue incoming, string parentStructName)
    {
        if (existing.Kind == FieldSchemaKind.PtrOrNull)
        {
            if (incoming is CNull)
                return existing;
            if (incoming is CStruct st)
                return BuildFieldSchema(existing.Name, st);
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' cannot merge CNull with '{incoming.GetType().Name}'.");
        }

        if (incoming is CNull)
        {
            if (existing.Kind == FieldSchemaKind.Struct)
                return existing;
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' ({existing.Kind}) cannot merge with CNull.");
        }

        var next = BuildFieldSchema(existing.Name, incoming);
        if (existing.Kind != next.Kind)
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' kind mismatch ({existing.Kind} vs {next.Kind}).");
        }

        if (existing.Kind == FieldSchemaKind.Int && existing.IntKind != next.IntKind)
        {
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' integer kind mismatch ({existing.IntKind} vs {next.IntKind}).");
        }

        if (existing.Kind == FieldSchemaKind.Struct && existing.NestedStruct != null && incoming is CStruct stIncoming)
        {
            if (!string.Equals(existing.NestedStruct.CTypeName, stIncoming.Type.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' struct type mismatch ('{existing.NestedStruct.CTypeName}' vs '{stIncoming.Type.Name}').");
            }
            MergeIntoStructSchema(existing.NestedStruct, stIncoming);
            return existing;
        }

        if (existing.Kind == FieldSchemaKind.Array && incoming is CArray arrIncoming)
        {
            if (!string.Equals(existing.ElementCType, arrIncoming.Element.Name, StringComparison.Ordinal))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' array element type mismatch ('{existing.ElementCType}' vs '{arrIncoming.Element.Name}').");
            }

            if (existing.ArrayElementStruct != null)
            {
                foreach (var item in arrIncoming.Items)
                {
                    if (item is not CStruct stItem)
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' element mismatch.");
                    MergeIntoStructSchema(existing.ArrayElementStruct, stItem);
                }
            }

            return existing with { MaxCount = Math.Max(existing.MaxCount, checked((uint)arrIncoming.Items.Count)) };
        }

        return existing;
    }

    public static void ValidateCValue(
        CValue? value,
        SourceRef source,
        string subjectLabel,
        IReadOnlySet<IDeviceNode>? validDevices,
        IReadOnlyDictionary<string, IProviderNode>? validProviders,
        IReadOnlySet<StorageRequest>? validStorage,
        Dictionary<string, (ulong Value, CIntKind Kind)>? numericIdents,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(ctx);

        if (value is null)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} must not be null.");
            return;
        }

        switch (value)
        {
            case CInt i:
                ValidateCIntRange(i.Value, i.Kind, source, subjectLabel, ctx);
                break;

            case CBool:
            case CNull:
                break;

            case CStr s:
                if (s.Value is null || s.Value.Contains('\0'))
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} contains null or embedded NUL string.");
                }
                else
                {
                    try { _ = StrictUtf8.GetBytes(s.Value); }
                    catch (EncoderFallbackException)
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} contains invalid Unicode surrogate sequence.");
                    }
                }
                break;

            case CIdent id:
                if (!CValueEmitter.IsValidIdentifier(id.Name))
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel} has invalid C identifier '{id.Name}'.");
                }
                else if (id.NumericValue is ulong num)
                {
                    ValidateCIntRange(num, id.NumericKind, source, subjectLabel, ctx);
                    if (numericIdents is not null)
                    {
                        if (numericIdents.TryGetValue(id.Name, out var existing))
                        {
                            if (existing.Value != num || existing.Kind != id.NumericKind)
                            {
                                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                                    $"{subjectLabel}: conflicting numeric values for CIdent '{id.Name}' ({existing.Value}:{existing.Kind} vs {num}:{id.NumericKind}).");
                            }
                        }
                        else
                        {
                            numericIdents[id.Name] = (num, id.NumericKind);
                        }
                    }
                }
                break;

            case CRefNode rn:
                if (validDevices is not null && !validDevices.Contains(rn.Node))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefNode references unknown device '{rn.Node.Name}'.");
                }
                break;

            case CRefProvider rp:
                if (validProviders is not null &&
                    (!validProviders.TryGetValue(rp.Provider.Symbol, out var reg) || !ReferenceEquals(reg, rp.Provider)))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefProvider references unknown provider '{rp.Provider.Symbol}'.");
                }
                break;

            case CRefStorage rs:
                if (validStorage is not null && !validStorage.Contains(rs.Storage))
                {
                    ctx.Error(source, "OSCFG_TOPOLOGY",
                        $"{subjectLabel}: CRefStorage references undeclared storage '{rs.Storage.Name}'.");
                }
                break;

            case CStruct st:
                if (string.IsNullOrWhiteSpace(st.Type.Name) || st.Type.Name.IndexOfAny([';', '{', '}', '\r', '\n']) >= 0)
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING",
                        $"{subjectLabel} has invalid C struct type name '{st.Type.Name}'.");
                }
                var seenFields = new HashSet<string>(StringComparer.Ordinal);
                foreach (var field in st.Fields)
                {
                    if (!CValueEmitter.IsValidIdentifier(field.Name))
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel}: invalid C field identifier '{field.Name}' in struct '{st.Type.Name}'.");
                    }
                    else if (!seenFields.Add(field.Name))
                    {
                        ctx.Error(source, "OSCFG_CONFIG_MISSING",
                            $"{subjectLabel}: duplicate C field '{field.Name}' in struct '{st.Type.Name}'.");
                    }
                    ValidateCValue(field.Value, source, $"{subjectLabel}.{field.Name}", validDevices, validProviders, validStorage, numericIdents, ctx);
                }
                break;

            case CArray arr:
                if (arr.Items.Count == 0)
                {
                    ctx.Error(source, "OSCFG_CONFIG_MISSING",
                        $"{subjectLabel}: empty CArray for element '{arr.Element.Name}' is forbidden in ISO C11.");
                }
                for (int i = 0; i < arr.Items.Count; i++)
                {
                    ValidateCValue(arr.Items[i], source, $"{subjectLabel}[{i}]", validDevices, validProviders, validStorage, numericIdents, ctx);
                }
                break;

            default:
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel}: unsupported CValue subtype '{value.GetType().Name}'.");
                break;
        }
    }

    private static void ValidateCIntRange(ulong val, CIntKind kind, SourceRef source, string subjectLabel, ValidationContext ctx)
    {
        switch (kind)
        {
            case CIntKind.U8:
                if (val > byte.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {val} exceeds U8 range [0, {byte.MaxValue}].");
                break;
            case CIntKind.U16:
                if (val > ushort.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {val} exceeds U16 range [0, {ushort.MaxValue}].");
                break;
            case CIntKind.U32:
                if (val > uint.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {val} exceeds U32 range [0, {uint.MaxValue}].");
                break;
            case CIntKind.Hex32:
                if (val > uint.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value 0x{val:x} exceeds Hex32 range.");
                break;
            case CIntKind.I8:
            {
                long s = unchecked((long)val);
                if (s < sbyte.MinValue || s > sbyte.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {s} exceeds I8 range [{sbyte.MinValue}, {sbyte.MaxValue}].");
                break;
            }
            case CIntKind.I16:
            {
                long s = unchecked((long)val);
                if (s < short.MinValue || s > short.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {s} exceeds I16 range [{short.MinValue}, {short.MaxValue}].");
                break;
            }
            case CIntKind.I32:
            {
                long s = unchecked((long)val);
                if (s < int.MinValue || s > int.MaxValue)
                    ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: CInt value {s} exceeds I32 range [{int.MinValue}, {int.MaxValue}].");
                break;
            }
            case CIntKind.U64:
            case CIntKind.I64:
            case CIntKind.Size:
            case CIntKind.UIntPtr:
            case CIntKind.Hex64:
                break;
            default:
                ctx.Error(source, "OSCFG_CONFIG_MISSING", $"{subjectLabel}: unsupported CIntKind '{kind}'.");
                break;
        }
    }

    public static void ValidateBoardDomainBudgets(
        IPlatform platform,
        ValidationContext ctx,
        string? sourceRootDirectory = null,
        string? boardSourceFile = null)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        string? normalizedDerivedFile = platform.IsDerived && !string.IsNullOrWhiteSpace(boardSourceFile)
            ? NormalizeSourceRef(new SourceRef(boardSourceFile, nameof(BoardDefinition.Devices)), sourceRootDirectory).File
            : null;
        var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;

        SourceRef PickSource(SourceRef? current, SourceRef candidate)
        {
            if (!platform.IsDerived || string.IsNullOrEmpty(normalizedDerivedFile))
                return candidate;
            if (string.Equals(candidate.File, normalizedDerivedFile, pathCmp))
                return candidate;
            if (current is not null && string.Equals(current.File, normalizedDerivedFile, pathCmp))
                return current;
            return new SourceRef(normalizedDerivedFile, nameof(BoardDefinition.Devices));
        }

        var windowsByName = new Dictionary<string, MemoryWindow>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in platform.MemoryWindows)
            windowsByName.TryAdd(w.Name.Trim(), w);

        var usageByDomain = new Dictionary<string, (ulong TotalBytes, int DeviceCount, ulong MaxSingleBytes, SourceRef PreferredSource)>(StringComparer.OrdinalIgnoreCase);
        foreach (var dev in platform.Devices)
        {
            SourceRef devSrc = NormalizeSourceRef(dev.Source, sourceRootDirectory);
            if (dev.Family == UartFamily.Ref)
            {
                string? domain = null;
                ulong storageSum = 0UL;
                foreach (var st in dev.Storage)
                {
                    if (domain is null && !string.IsNullOrWhiteSpace(st.MemoryDomain))
                        domain = st.MemoryDomain.Trim();
                    storageSum = checked(storageSum + st.Bytes);
                }
                ulong devBytes = dev is UartNodeBase uartNode ? uartNode.RxMode.RingBytes : storageSum;
                if (devBytes == 0UL || domain is null)
                    continue;

                if (usageByDomain.TryGetValue(domain, out var entry))
                {
                    usageByDomain[domain] = (
                        checked(entry.TotalBytes + devBytes),
                        entry.DeviceCount + 1,
                        Math.Max(entry.MaxSingleBytes, devBytes),
                        PickSource(entry.PreferredSource, devSrc));
                }
                else
                {
                    usageByDomain[domain] = (devBytes, 1, devBytes, PickSource(null, devSrc));
                }
            }
            else
            {
                foreach (var st in dev.Storage)
                {
                    if (string.IsNullOrWhiteSpace(st.MemoryDomain) || st.Bytes == 0u)
                        continue;
                    string domain = st.MemoryDomain.Trim();
                    if (usageByDomain.TryGetValue(domain, out var entry))
                    {
                        usageByDomain[domain] = (
                            checked(entry.TotalBytes + st.Bytes),
                            entry.DeviceCount + 1,
                            Math.Max(entry.MaxSingleBytes, st.Bytes),
                            PickSource(entry.PreferredSource, devSrc));
                    }
                    else
                    {
                        usageByDomain[domain] = (st.Bytes, 1, st.Bytes, PickSource(null, devSrc));
                    }
                }
            }
        }

        foreach (var (domain, info) in usageByDomain)
        {
            if (!windowsByName.TryGetValue(domain, out var window))
                continue;

            if (info.TotalBytes > window.Size && (info.DeviceCount > 1 || info.MaxSingleBytes <= window.Size))
            {
                ctx.Error(info.PreferredSource, "OSCFG_DMA_DOMAIN",
                    $"Combined storage for memory domain '{window.Name}' ({info.TotalBytes} bytes across {info.DeviceCount} device(s)) exceeds window size ({window.Size} bytes).");
            }
        }
    }

    public static string? ValidateAndResolveHeadroomMemoryDomain(
        IPlatform mainPlatform,
        IReadOnlyDictionary<string, uint> uartCapacity,
        bool requiresDma,
        string boardSourceFile,
        ValidationContext? ctx,
        string? sourceRootDirectory = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(uartCapacity);

        if (ctx is not null)
            ValidateBoardDomainBudgets(mainPlatform, ctx, sourceRootDirectory, boardSourceFile);

        if (!requiresDma)
            return null;

        var windows = mainPlatform.MemoryWindows;
        static bool IsDmaWritable(MemoryWindow w) =>
            (w.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite && w.MasterMask != 0UL;

        var usedBytesByDomain = new Dictionary<string, ulong>(StringComparer.OrdinalIgnoreCase);
        ulong unassignedBytes = 0UL;
        SourceRef? firstUnassignedSource = null;
        foreach (var dev in mainPlatform.Devices)
        {
            if (dev.Family == UartFamily.Ref)
            {
                string? domain = null;
                ulong storageSum = 0UL;
                foreach (var st in dev.Storage)
                {
                    if (domain is null && !string.IsNullOrWhiteSpace(st.MemoryDomain))
                        domain = st.MemoryDomain.Trim();
                    storageSum = checked(storageSum + st.Bytes);
                }

                ulong devBytes = dev is UartNodeBase uartNode ? uartNode.RxMode.RingBytes : storageSum;
                if (devBytes == 0UL)
                    continue;

                if (domain is null)
                {
                    unassignedBytes = checked(unassignedBytes + devBytes);
                    firstUnassignedSource ??= NormalizeSourceRef(dev.Source, sourceRootDirectory);
                }
                else
                {
                    usedBytesByDomain[domain] = checked(usedBytesByDomain.GetValueOrDefault(domain, 0UL) + devBytes);
                }
            }
            else
            {
                foreach (var st in dev.Storage)
                {
                    if (string.IsNullOrWhiteSpace(st.MemoryDomain) || st.Bytes == 0u)
                        continue;
                    string domain = st.MemoryDomain.Trim();
                    usedBytesByDomain[domain] = checked(usedBytesByDomain.GetValueOrDefault(domain, 0UL) + st.Bytes);
                }
            }
        }

        uint assignedRxBytes = UartFamily.Package
            .AggregateUsage(mainPlatform.Devices)
            .GetValueOrDefault(UartFamily.RxBytesBudgetKey, 0u);
        uint maxRxBytes = uartCapacity.GetValueOrDefault(UartFamily.RxBytesBudgetKey, 0u);
        uint headroomBytes = maxRxBytes > assignedRxBytes ? maxRxBytes - assignedRxBytes : 0u;
        ulong neededAdditionalBytes = checked((ulong)headroomBytes + unassignedBytes);

        var dmaUartDrivers = new HashSet<DriverRef>();
        foreach (var u in mainPlatform.Devices.OfType<UartNodeBase>())
        {
            if (u.UseDma)
                dmaUartDrivers.Add(u.Driver);
        }
        foreach (var sup in mainPlatform.Firmware.AlsoSupport)
        {
            if (sup.Driver.Family == UartFamily.Ref &&
                sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true)
            {
                dmaUartDrivers.Add(sup.Driver);
            }
        }

        var driverMasks = dmaUartDrivers
            .Select(d => d.SupportedMasterMask)
            .Where(m => m != 0UL)
            .Distinct()
            .ToArray();

        if (driverMasks.Length == 0)
        {
            driverMasks = mainPlatform.IncludedDrivers
                .Where(d => d.Family == UartFamily.Ref && d.SupportedMasterMask != 0UL)
                .Select(d => d.SupportedMasterMask)
                .Distinct()
                .ToArray();
        }

        bool WindowFits(MemoryWindow w)
        {
            ulong usedInW = usedBytesByDomain.GetValueOrDefault(w.Name.Trim(), 0UL);
            return w.Size >= usedInW && (w.Size - usedInW) >= neededAdditionalBytes;
        }

        var writableCandidates = windows.Where(IsDmaWritable).ToArray();
        MemoryWindow[] compatibleCandidates;
        if (driverMasks.Length == 0)
        {
            compatibleCandidates = writableCandidates;
        }
        else
        {
            var allReachable = writableCandidates
                .Where(w => driverMasks.All(m => (w.MasterMask & m) != 0UL))
                .ToArray();
            compatibleCandidates = allReachable.Length > 0
                ? allReachable
                : writableCandidates.Where(w => driverMasks.Any(m => (w.MasterMask & m) != 0UL)).ToArray();
        }

        var fitting = compatibleCandidates.Where(WindowFits).ToArray();
        if (fitting.Length == 0)
        {
            if (neededAdditionalBytes == 0UL)
                return null;

            SourceRef? capSource = mainPlatform.Firmware.Capacity
                .FirstOrDefault(c => c.Family == UartFamily.Ref && c.Source is not null)?.Source;
            SourceRef? alsoSource = mainPlatform.Firmware.AlsoSupport
                .FirstOrDefault(s => s.Driver.Family == UartFamily.Ref && s.Source is not null)?.Source;
            SourceRef errSource = NormalizeSourceRef(
                headroomBytes > 0u
                    ? (capSource ?? alsoSource ?? new SourceRef(boardSourceFile, nameof(BoardDefinition.Firmware)))
                    : (firstUnassignedSource ?? new SourceRef(boardSourceFile, nameof(BoardDefinition.Devices))),
                sourceRootDirectory);
            string msg = $"No compatible DMA-writable memory window has {neededAdditionalBytes} free bytes for UART RX pool/headroom.";
            if (ctx is not null)
            {
                ctx.Error(errSource, "OSCFG_DMA_DOMAIN", msg);
                return null;
            }
            throw new InvalidDataException($"{errSource.File}:{errSource.Member} OSCFG_DMA_DOMAIN: {msg}");
        }

        var fittingNames = new HashSet<string>(fitting.Select(w => w.Name.Trim()), StringComparer.OrdinalIgnoreCase);
        foreach (var dev in mainPlatform.Devices.OfType<UartNodeBase>())
        {
            if (!dev.UseDma)
                continue;
            foreach (var st in dev.Storage)
            {
                if (string.IsNullOrWhiteSpace(st.MemoryDomain))
                    continue;
                string domain = st.MemoryDomain.Trim();
                if (fittingNames.Contains(domain))
                {
                    var match = fitting.First(w => string.Equals(w.Name.Trim(), domain, StringComparison.OrdinalIgnoreCase));
                    return match.Name.Trim();
                }
            }
        }

        var preferred =
            fitting.FirstOrDefault(w => w.CachePolicy == CachePolicy.None) ??
            fitting.FirstOrDefault(w => w.Name.Contains("D2", StringComparison.OrdinalIgnoreCase)) ??
            fitting.FirstOrDefault(w => w.Name.Contains("DMA", StringComparison.OrdinalIgnoreCase)) ??
            fitting[0];
        return preferred.Name.Trim();
    }

    public static CIntKind NormalizeIntKind(CIntKind kind) => kind switch
    {
        CIntKind.Hex32 => CIntKind.U32,
        CIntKind.Hex64 => CIntKind.U64,
        _ => kind
    };
}
