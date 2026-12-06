using System.Globalization;
using System.Numerics;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed record FirmwareStorageLayout(
    IReadOnlyList<(FamilyRef Family, IReadOnlyList<FamilyStoragePool> Pools)> FamilyPools,
    IReadOnlyDictionary<FamilyRef, FamilyStoragePool> DevicePoolsByFamily,
    IReadOnlyList<FamilyStoragePool> GlobalStoragePools);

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
    uint MaxCount,
    bool ArrayElementIsBool = false);

internal enum FieldSchemaKind
{
    Int,
    Bool,
    Str,
    Bytes,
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
        NuttXFamilyRegistry.IsSupported(familyName);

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
            case "OSCFG_IRQ_CONFLICT":
            case "OSCFG_DMA_EXHAUSTED":
            case "OSCFG_DMA_DOMAIN":
            case "OSCFG_CONFIG_MISSING":
            case "OSCFG_CONFIG_CONFLICT":
            case "OSCFG_TOPOLOGY":
            case "OSCFG_VALUE_RANGE":
            case "OSCFG_RESOURCE_CONFLICT":
            case "OSCFG_MEMORY_BUDGET":
            case "OSCFG_USB_EMPTY_CONFIG":
            case "OSCFG_USB_FIFO_OVERFLOW":
            case "OSCFG_DISPLAY_BANDWIDTH":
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
            if (NoneFamily.IsNoneFamily(family))
            {
                throw new InvalidDataException(
                    $"{src.File}:{src.Member} OSCFG_TOPOLOGY: Alias '{rawAlias}' cannot bind to family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE).");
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

        var optionalFamilyByAlias = new Dictionary<string, FamilyRef>(StringComparer.Ordinal);
        foreach (var (optAlias, optFamily) in mainPlatform.Firmware.OptionalAliases)
        {
            if (optFamily is null)
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Optional alias '{optAlias}' must specify a FamilyRef.");
            if (!optionalFamilyByAlias.TryAdd(optAlias, optFamily))
                throw new InvalidDataException($"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Duplicate firmware alias '{optAlias}'.");
        }

        foreach (var (alias, target) in mainPlatform.Aliases.OrderBy(kv => kv.Key, StringComparer.Ordinal))
        {
            if (!devicesByName.TryGetValue(target, out var dev))
            {
                throw new InvalidDataException(
                    $"{reqSrc.File}:{reqSrc.Member} OSCFG_TOPOLOGY: Main board alias '{alias}' points to missing device '{target}'.");
            }
            bool isOptional = false;
            if (optionalFamilyByAlias.TryGetValue(alias, out var optFam))
            {
                if (optFam != dev.Family)
                {
                    throw new InvalidDataException(
                        $"{optSrc.File}:{optSrc.Member} OSCFG_TOPOLOGY: Optional alias '{alias}' family '{optFam.Name}' does not match main board device '{target}' ({dev.Family.Name}).");
                }
                isOptional = true;
            }
            AddAlias(alias, dev.Family, optional: isOptional, reqSrc);
        }

        foreach (var (optAlias, optFamily) in mainPlatform.Firmware.OptionalAliases)
        {
            if (mainPlatform.Aliases.ContainsKey(optAlias))
                continue;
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
            if (expected.Kind is not (FieldSchemaKind.Struct or FieldSchemaKind.RefStorage))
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
            string cat = ex.Message.Contains("OSCFG_VALUE_RANGE", StringComparison.Ordinal)
                ? "OSCFG_VALUE_RANGE"
                : "OSCFG_CONFIG_MISSING";
            ctx.Error(source, cat, $"{subjectLabel}: {StripOscfgPrefix(ex.Message)}");
            return;
        }

        if (expected.Kind != actual.Kind)
        {
            ctx.Error(source, "OSCFG_CONFIG_MISSING",
                $"{subjectLabel} field '{parentStructName}.{expected.Name}' kind mismatch: expected {expected.Kind}, got {actual.Kind}.");
            return;
        }

        if (expected.Kind == FieldSchemaKind.Bytes && actualValue is CBytes bytesActual)
        {
            if ((uint)bytesActual.Data.Length > expected.MaxCount)
            {
                ctx.Error(source, "OSCFG_VALUE_RANGE",
                    $"{subjectLabel} bytes field '{parentStructName}.{expected.Name}' has {bytesActual.Data.Length} byte(s), exceeding firmware max_count ({expected.MaxCount}).");
            }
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
            else if (expected.ArrayElementIsBool != actual.ArrayElementIsBool ||
                     (!expected.ArrayElementIsBool && expected.IntKind != actual.IntKind))
            {
                ctx.Error(source, "OSCFG_CONFIG_MISSING",
                    $"{subjectLabel} array field '{parentStructName}.{expected.Name}' scalar element kind mismatch: expected {(expected.ArrayElementIsBool ? "Bool" : expected.IntKind.ToString())}, got {(actual.ArrayElementIsBool ? "Bool" : actual.IntKind.ToString())}.");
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

            case CBytes bytes:
                bytes.ValidateBounds($"field '{name}'");
                return new FieldSchemaEntry(name, FieldSchemaKind.Bytes, CIntKind.U8, null, null, null, bytes.ResolvedMaxBytes);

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
                {
                    if (TryInferScalarArrayElement(arr.Element.Name, out var inferredKind, out var inferredBool))
                    {
                        return new FieldSchemaEntry(
                            name,
                            FieldSchemaKind.Array,
                            inferredKind,
                            null,
                            arr.Element.Name,
                            null,
                            0u,
                            inferredBool);
                    }
                    throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Empty CArray for field '{name}' is forbidden.");
                }

                if (arr.Items.All(it => it is CStruct))
                {
                    StructSchema? elemSchema = MergeSchemas(arr.Items, arr.Element.Name);
                    return new FieldSchemaEntry(
                        name,
                        FieldSchemaKind.Array,
                        CIntKind.U32,
                        null,
                        arr.Element.Name,
                        elemSchema,
                        checked((uint)arr.Items.Count));
                }

                if (arr.Items.All(it => it is CBool))
                {
                    return new FieldSchemaEntry(
                        name,
                        FieldSchemaKind.Array,
                        CIntKind.U8,
                        null,
                        arr.Element.Name,
                        null,
                        checked((uint)arr.Items.Count),
                        ArrayElementIsBool: true);
                }

                CIntKind? scalarKind = null;
                foreach (var it in arr.Items)
                {
                    CIntKind itemKind;
                    if (it is CInt ci)
                        itemKind = NormalizeIntKind(ci.Kind);
                    else if (it is CIdent cid && cid.NumericValue.HasValue)
                        itemKind = NormalizeIntKind(cid.NumericKind);
                    else
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Unsupported or mixed element '{it.GetType().Name}' in CArray field '{name}'.");

                    if (scalarKind is null)
                        scalarKind = itemKind;
                    else if (scalarKind.Value != itemKind)
                        throw new InvalidDataException($"OSCFG_CONFIG_MISSING: Mixed scalar integer kinds ({scalarKind.Value} vs {itemKind}) in CArray field '{name}'.");
                }

                return new FieldSchemaEntry(
                    name,
                    FieldSchemaKind.Array,
                    scalarKind!.Value,
                    null,
                    arr.Element.Name,
                    null,
                    checked((uint)arr.Items.Count),
                    ArrayElementIsBool: false);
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
            if (incoming is CRefStorage rs)
                return BuildFieldSchema(existing.Name, rs);
            if (incoming is CRefNode rn)
                return BuildFieldSchema(existing.Name, rn);
            throw new InvalidDataException(
                $"OSCFG_CONFIG_MISSING: Field '{parentStructName}.{existing.Name}' cannot merge CNull with '{incoming.GetType().Name}'.");
        }

        if (incoming is CNull)
        {
            if (existing.Kind is FieldSchemaKind.Struct or FieldSchemaKind.RefStorage or FieldSchemaKind.RefNode)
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

        if (existing.Kind == FieldSchemaKind.Bytes && incoming is CBytes bytesIncoming)
        {
            bytesIncoming.ValidateBounds($"field '{parentStructName}.{existing.Name}'");
            return existing with { MaxCount = Math.Max(existing.MaxCount, bytesIncoming.ResolvedMaxBytes) };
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
            else if (next.ArrayElementStruct != null)
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' cannot merge scalar and struct elements.");
            }
            else if (existing.ArrayElementIsBool != next.ArrayElementIsBool ||
                     (!existing.ArrayElementIsBool && existing.IntKind != next.IntKind))
            {
                throw new InvalidDataException(
                    $"OSCFG_CONFIG_MISSING: Array '{parentStructName}.{existing.Name}' scalar element kind mismatch.");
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

            case CBytes bytes:
                if (!bytes.TryValidateBounds(out string? bytesErr))
                {
                    ctx.Error(source, "OSCFG_VALUE_RANGE", $"{subjectLabel}: {bytesErr}");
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
                if (arr.Items.Count == 0 && !TryInferScalarArrayElement(arr.Element.Name, out _, out _))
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

        MemoryWindow? defaultRamWin = ResolveDefaultRamWindow(platform.Chip, platform.MemoryWindows);
        string? defaultDomainName = defaultRamWin?.Name.Trim();

        var usageByDomain = new Dictionary<string, (ulong TotalBytes, int DeviceCount, ulong MaxSingleBytes, SourceRef PreferredSource)>(StringComparer.OrdinalIgnoreCase);
        foreach (var dev in platform.Devices)
        {
            SourceRef devSrc = NormalizeSourceRef(dev.Source, sourceRootDirectory);
            foreach (var st in dev.Storage)
            {
                if (st.Bytes == 0u)
                    continue;
                string? domain = !string.IsNullOrWhiteSpace(st.MemoryDomain)
                    ? st.MemoryDomain.Trim()
                    : defaultDomainName;
                if (string.IsNullOrEmpty(domain))
                    continue;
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

        foreach (var (domain, info) in usageByDomain)
        {
            if (!windowsByName.TryGetValue(domain, out var window))
                continue;

            if (info.TotalBytes > window.Size)
            {
                ctx.Error(info.PreferredSource, "OSCFG_DMA_DOMAIN",
                    $"Combined storage for memory domain '{window.Name}' ({info.TotalBytes} bytes across {info.DeviceCount} device(s)) exceeds window size ({window.Size} bytes).");
            }
        }
    }

    public static CIntKind NormalizeIntKind(CIntKind kind) => kind switch
    {
        CIntKind.Hex32 => CIntKind.U32,
        CIntKind.Hex64 => CIntKind.U64,
        _ => kind
    };

    public static FirmwareStorageLayout BuildFirmwareStorageLayout(
        IPlatform mainPlatform,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>> getCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(getCapacity);

        var familyPools = new List<(FamilyRef Family, IReadOnlyList<FamilyStoragePool> Pools)>();
        var devicePoolsByFamily = new Dictionary<FamilyRef, FamilyStoragePool>();
        var globalStoragePools = new List<FamilyStoragePool>();

        uint dcacheLineBytes = ChipCacheGeometry.ResolveDcacheLineBytes(mainPlatform.Chip, mainPlatform.MemoryWindows);
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            var includedFam = mainPlatform.IncludedFamilies.FirstOrDefault(
                f => NuttXFamilyRegistry.TryGetPackage(f, out var p) && ReferenceEquals(p, pkg));
            if (includedFam is null)
                continue;

            var rawPools = pkg.BuildStoragePools(getCapacity(pkg.Family), mainPlatform.Devices, dcacheLineBytes);
            var normalized = new List<FamilyStoragePool>(rawPools.Count);
            foreach (var raw in rawPools)
            {
                var pool = raw with
                {
                    FamilyName = string.IsNullOrEmpty(raw.FamilyName) ? pkg.Family.Name : raw.FamilyName,
                    CFamilyEnumMacro = string.IsNullOrEmpty(raw.CFamilyEnumMacro) ? pkg.CFamilyEnumMacro : raw.CFamilyEnumMacro
                };
                normalized.Add(pool);
                if (pool.IsDevicePool)
                    devicePoolsByFamily[includedFam] = pool;
                else
                    globalStoragePools.Add(pool);
            }

            familyPools.Add((includedFam, normalized));
        }

        return new FirmwareStorageLayout(familyPools, devicePoolsByFamily, globalStoragePools);
    }

    public static MemoryWindow? ResolveDefaultRamWindow(IChip? chip, IReadOnlyList<MemoryWindow> windows)
    {
        if (windows.Count == 0)
            return null;
        if (chip?.Identity.TryGetValue("ram_base", out string? ramBaseText) == true &&
            TryParseUInt64(ramBaseText, out ulong ramBase))
        {
            return windows.FirstOrDefault(w =>
                ramBase >= w.CpuBase && w.Size > 0UL && (ramBase - w.CpuBase) < w.Size);
        }
        return null;
    }

    public static ulong ResolvePoolMasterMask(IChip? chip, IReadOnlyList<MemoryWindow> windows, string? domain)
    {
        if (!string.IsNullOrWhiteSpace(domain))
        {
            string trimmed = domain.Trim();
            for (int i = 0; i < windows.Count; i++)
            {
                if (string.Equals(windows[i].Name.Trim(), trimmed, StringComparison.OrdinalIgnoreCase))
                    return windows[i].MasterMask;
            }
            return 0UL;
        }

        return ResolveDefaultRamWindow(chip, windows)?.MasterMask ?? 0UL;
    }

    public static uint ComputeFirmwareDeviceCapacity(
        IPlatform mainPlatform,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>> getCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        ArgumentNullException.ThrowIfNull(getCapacity);

        ulong total = 0UL;
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            if (mainPlatform.IncludedFamilies.Any(
                f => NuttXFamilyRegistry.TryGetPackage(f, out var p) && ReferenceEquals(p, pkg)))
            {
                total += getCapacity(pkg.Family).GetValueOrDefault("devices", 0u);
            }
        }

        var unpackagedCounts = new Dictionary<string, ulong>(StringComparer.Ordinal);
        foreach (var dev in mainPlatform.Devices)
        {
            if (!NuttXFamilyRegistry.TryGetPackage(dev.Family, out _))
                unpackagedCounts[dev.Driver.Symbol] = unpackagedCounts.GetValueOrDefault(dev.Driver.Symbol) + 1UL;
        }

        foreach (var sup in mainPlatform.Firmware.AlsoSupport)
        {
            if (!NuttXFamilyRegistry.TryGetPackage(sup.Driver.Family, out _))
                unpackagedCounts[sup.Driver.Symbol] = unpackagedCounts.GetValueOrDefault(sup.Driver.Symbol) + sup.MaxDevices;
        }

        foreach (var dc in mainPlatform.Firmware.DriverCapacity)
        {
            if (dc?.Driver is not null &&
                dc.MaxDevices > 0 &&
                !NuttXFamilyRegistry.TryGetPackage(dc.Driver.Family, out _))
            {
                ulong cur = unpackagedCounts.GetValueOrDefault(dc.Driver.Symbol);
                if ((ulong)dc.MaxDevices > cur)
                    unpackagedCounts[dc.Driver.Symbol] = (ulong)dc.MaxDevices;
            }
        }

        foreach (var count in unpackagedCounts.Values)
            total += count;

        ulong mainCount = (ulong)mainPlatform.Devices.Count;
        ulong effective = Math.Max(total, mainCount);
        return (uint)Math.Min(effective, uint.MaxValue);
    }

    public static uint ComputeFirmwareResourceCapacity(IPlatform mainPlatform, uint deviceCapacity)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        if (deviceCapacity == 0u)
            return 0u;

        ulong mainResources = 0UL;
        ulong maxMainResPerDev = 0UL;
        bool firmwareSupportsDma = false;
        foreach (var dev in mainPlatform.Devices)
        {
            ulong count = 0UL;
            foreach (var res in dev.Resources)
            {
                count++;
                if (res?.Provider?.Kind == ResourceKind.Dma)
                    firmwareSupportsDma = true;
            }
            if (!firmwareSupportsDma &&
                (dev is IDmaTransportNode { UsesDmaTransport: true } ||
                 (dev is IExtraConfigNode extra && extra.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true)))
            {
                firmwareSupportsDma = true;
            }
            mainResources += count;
            if (count > maxMainResPerDev)
                maxMainResPerDev = count;
        }

        if (!firmwareSupportsDma)
        {
            foreach (var sup in mainPlatform.Firmware.AlsoSupport)
            {
                if (sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true ||
                    sup.RequestedTransports?.Contains(TransportMode.Dma) == true)
                {
                    firmwareSupportsDma = true;
                    break;
                }
            }
        }

        ulong extraSlots = deviceCapacity > (uint)mainPlatform.Devices.Count
            ? (ulong)(deviceCapacity - (uint)mainPlatform.Devices.Count)
            : 0UL;
        ulong minPerExtraSlot = firmwareSupportsDma ? 5UL : 4UL;
        ulong perExtraSlot = Math.Max(minPerExtraSlot, Math.Min(maxMainResPerDev, 6UL));
        ulong target = mainResources + extraSlots * perExtraSlot + 8UL;
        return (uint)Math.Min(target, uint.MaxValue);
    }

    public static uint ComputeFirmwareConfigArenaBytes(
        IPlatform mainPlatform,
        uint deviceCapacity,
        uint resourceCapacity,
        Func<FamilyRef, IReadOnlyDictionary<string, uint>>? getCapacity = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);
        if (deviceCapacity == 0u && mainPlatform.MemoryWindows.Count == 0)
            return 0u;

        ulong ptrSize = ResolvePointerSize(mainPlatform.Chip);
        ulong boardNameBudget = Math.Max(64UL, (ulong)Encoding.UTF8.GetByteCount(mainPlatform.BoardName ?? string.Empty) + 1UL);
        ulong mainEst = EstimatePlatformConfigArenaBytes(mainPlatform, fixedBoardNameBudgetBytes: boardNameBudget);
        ulong mainResources = 0UL;
        foreach (var dev in mainPlatform.Devices)
            mainResources += (ulong)dev.Resources.Count();

        Dictionary<DriverRef, StructSchema?>? driverSchemas = null;
        Dictionary<FamilyRef, StructSchema?>? familySchemas = null;
        Dictionary<string, StructSchema?>? providerSchemas = null;
        try
        {
            driverSchemas = BuildFirmwareDriverSchemas(mainPlatform);
            familySchemas = BuildFirmwareFamilySchemas(mainPlatform);
            providerSchemas = BuildFirmwareProviderSchemas(mainPlatform);
        }
        catch (InvalidDataException)
        {
            // Schema diagnostics are already reported by HardwareProfile.From.
        }

        ulong extraBudget = 0UL;
        if (driverSchemas is not null && familySchemas is not null && providerSchemas is not null)
        {
            var accountedSlotsByFamily = new Dictionary<FamilyRef, ulong>();
            var accountedSlotsByDriver = new Dictionary<string, ulong>(StringComparer.Ordinal);
            var providerArrayDeltas = new Dictionary<string, List<ulong>>(StringComparer.Ordinal);

            // 1. Main board devices: cover any schema ceiling above actual main-board values
            //    (e.g. empty/small CBytes or CNull optional nested structs upgraded by derived boards).
            foreach (var dev in mainPlatform.Devices)
            {
                if (driverSchemas.TryGetValue(dev.Driver, out var drvSchema))
                {
                    ulong schemaEst = EstimateTopStructSchemaArenaBytes(drvSchema, ptrSize);
                    ulong actualEst = EstimateSingleStructArenaBytes(dev.HwConfig, ptrSize);
                    if (schemaEst > actualEst)
                        extraBudget += schemaEst - actualEst;
                }
                if (familySchemas.TryGetValue(dev.Family, out var famSchema))
                {
                    ulong schemaEst = EstimateTopStructSchemaArenaBytes(famSchema, ptrSize);
                    ulong actualEst = EstimateSingleStructArenaBytes(dev.FamilyConfig, ptrSize);
                    if (schemaEst > actualEst)
                        extraBudget += schemaEst - actualEst;
                }
                foreach (var res in dev.Resources)
                {
                    if (res?.Provider is not null &&
                        providerSchemas.TryGetValue(res.Provider.Symbol, out var provSchema))
                    {
                        ulong fullSchemaEst = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize, includeArrays: true);
                        ulong nonArraySchemaEst = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize, includeArrays: false);
                        ulong actualEst = EstimateSingleStructArenaBytes(res.Config, ptrSize);

                        if (nonArraySchemaEst > actualEst)
                            extraBudget += nonArraySchemaEst - actualEst;

                        ulong arrayBaseline = Math.Max(actualEst, nonArraySchemaEst);
                        if (fullSchemaEst > arrayBaseline)
                        {
                            if (!providerArrayDeltas.TryGetValue(res.Provider.Symbol, out var deltas))
                            {
                                deltas = [];
                                providerArrayDeltas[res.Provider.Symbol] = deltas;
                            }
                            deltas.Add(fullSchemaEst - arrayBaseline);
                        }
                    }
                }

                accountedSlotsByFamily[dev.Family] =
                    accountedSlotsByFamily.GetValueOrDefault(dev.Family, 0UL) + 1UL;
                accountedSlotsByDriver[dev.Driver.Symbol] =
                    accountedSlotsByDriver.GetValueOrDefault(dev.Driver.Symbol, 0UL) + 1UL;
            }

            // Cap shared-provider array expansion delta on existing main-board resources to the top 2
            // largest deltas per provider (e.g. up to +128 pins across upgraded peripherals like USB ULPI,
            // 8-bit eMMC, Octo-SPI, or MII) instead of multiplying the merged max_count (64 pins) across
            // every single-pin GPIO/LED/button/PWM resource. ValidatePlatformFitsFirmwarePools enforces
            // exact derived-board arena fit at Host build time.
            const int MaxProviderArrayExpansionResources = 2;
            foreach (var deltas in providerArrayDeltas.Values)
            {
                if (deltas.Count > MaxProviderArrayExpansionResources)
                {
                    deltas.Sort(static (a, b) => b.CompareTo(a));
                    for (int i = 0; i < MaxProviderArrayExpansionResources; i++)
                        extraBudget += deltas[i];
                }
                else
                {
                    for (int i = 0; i < deltas.Count; i++)
                        extraBudget += deltas[i];
                }
            }

            // 2. AlsoSupport reserved drivers: budget MaxDevices slots from merged Driver + Family schemas.
            foreach (var sup in mainPlatform.Firmware.AlsoSupport)
            {
                ulong perSlot = 64UL;
                if (driverSchemas.TryGetValue(sup.Driver, out var drvSchema))
                    perSlot += EstimateTopStructSchemaArenaBytes(drvSchema, ptrSize);
                if (familySchemas.TryGetValue(sup.Driver.Family, out var famSchema))
                    perSlot += EstimateTopStructSchemaArenaBytes(famSchema, ptrSize);
                extraBudget += (ulong)sup.MaxDevices * perSlot;

                accountedSlotsByFamily[sup.Driver.Family] =
                    accountedSlotsByFamily.GetValueOrDefault(sup.Driver.Family, 0UL) + sup.MaxDevices;
                accountedSlotsByDriver[sup.Driver.Symbol] =
                    accountedSlotsByDriver.GetValueOrDefault(sup.Driver.Symbol, 0UL) + sup.MaxDevices;
            }

            // 3. Extra Firmware.Capacity slots above main + AlsoSupport per packaged family.
            if (getCapacity is not null)
            {
                foreach (var fam in mainPlatform.IncludedFamilies)
                {
                    ulong capSlots = getCapacity(fam).GetValueOrDefault("devices", 0u);
                    ulong accounted = accountedSlotsByFamily.GetValueOrDefault(fam, 0UL);
                    if (capSlots <= accounted)
                        continue;

                    ulong extraFamSlots = capSlots - accounted;
                    ulong maxDrvArena = 0UL;
                    foreach (var drv in mainPlatform.IncludedDrivers)
                    {
                        if (drv.Family == fam && driverSchemas.TryGetValue(drv, out var dSchema))
                        {
                            ulong b = EstimateTopStructSchemaArenaBytes(dSchema, ptrSize);
                            if (b > maxDrvArena)
                                maxDrvArena = b;
                        }
                    }
                    ulong famArena = familySchemas.TryGetValue(fam, out var fSchema)
                        ? EstimateTopStructSchemaArenaBytes(fSchema, ptrSize)
                        : 0UL;
                    extraBudget += extraFamSlots * (maxDrvArena + famArena + 64UL);
                }
            }

            // 4. Extra Firmware.DriverCapacity slots above main + AlsoSupport for unpackaged drivers.
            foreach (var dc in mainPlatform.Firmware.DriverCapacity)
            {
                if (dc?.Driver is null || dc.MaxDevices <= 0 || NuttXFamilyRegistry.TryGetPackage(dc.Driver.Family, out _))
                    continue;

                ulong capSlots = (ulong)dc.MaxDevices;
                ulong accounted = accountedSlotsByDriver.GetValueOrDefault(dc.Driver.Symbol, 0UL);
                if (capSlots <= accounted)
                    continue;

                ulong extraDrvSlots = capSlots - accounted;
                ulong drvArena = driverSchemas.TryGetValue(dc.Driver, out var dSchema)
                    ? EstimateTopStructSchemaArenaBytes(dSchema, ptrSize)
                    : 0UL;
                extraBudget += extraDrvSlots * (drvArena + 64UL);
            }

            // 5. Extra resource pool slots above mainResources using two-tier provider mix:
            //    reserve max-tier provider schema size for up to max(1, extraDeviceSlots) slots
            //    (covering a unified wide pin bus such as 39-pin SDRAM or 1 wide pin block per extra
            //    device), and average provider schema size for the remaining RCC/IRQ/DMA/small-pin mix.
            ulong extraResources = resourceCapacity > mainResources ? (ulong)resourceCapacity - mainResources : 0UL;
            if (extraResources > 0UL)
            {
                ulong maxProvArena = 0UL;
                ulong sumProvArena = 0UL;
                ulong provCount = 0UL;
                foreach (var provSchema in providerSchemas.Values)
                {
                    ulong b = EstimateTopStructSchemaArenaBytes(provSchema, ptrSize);
                    if (b > maxProvArena)
                        maxProvArena = b;
                    if (b > 0UL)
                    {
                        sumProvArena += b;
                        provCount++;
                    }
                }
                if (maxProvArena == 0UL)
                    maxProvArena = 64UL;
                ulong avgProvArena = provCount > 0UL ? (sumProvArena + provCount - 1UL) / provCount : maxProvArena;
                ulong extraDeviceSlots = deviceCapacity > (uint)mainPlatform.Devices.Count
                    ? (ulong)(deviceCapacity - (uint)mainPlatform.Devices.Count)
                    : 0UL;
                ulong maxTierSlots = Math.Min(extraResources, Math.Max(1UL, extraDeviceSlots));
                ulong avgTierSlots = extraResources - maxTierSlots;
                extraBudget += maxTierSlots * maxProvArena + avgTierSlots * avgProvArena;
            }
        }

        // 6. Safety headroom (512 B covers extra derived memory windows, board names, and alignment slack).
        ulong target = ((mainEst + extraBudget + 512UL) + 7UL) & ~7UL;
        return (uint)Math.Min(target, uint.MaxValue);
    }

    private static ulong ResolvePointerSize(IChip? chip)
    {
        string arch = chip?.Architecture?.Trim() ?? string.Empty;
        if (arch.Equals("arm", StringComparison.OrdinalIgnoreCase) ||
            arch.StartsWith("armv7", StringComparison.OrdinalIgnoreCase) ||
            arch.StartsWith("armv8-m", StringComparison.OrdinalIgnoreCase) ||
            arch.Equals("riscv32", StringComparison.OrdinalIgnoreCase) ||
            arch.Equals("xtensa", StringComparison.OrdinalIgnoreCase) ||
            arch.Equals("avr", StringComparison.OrdinalIgnoreCase))
        {
            return 4UL;
        }
        return 8UL;
    }

    private static ulong AlignUpArena(ulong off, ulong align) =>
        align <= 1UL ? off : ((off + align - 1UL) / align) * align;

    // Proven mathematical upper bound on C sizeof(struct) over ANY field declaration permutation
    // (for fields with natural alignment <= 8 and no over-aligned _Alignas(>8) config members).
    private static (ulong Size, ulong Align) CalcWorstCaseStructLayout(
        IReadOnlyList<(ulong Size, ulong Align)> fields)
    {
        if (fields.Count == 0)
            return (1UL, 1UL);

        ulong maxAlign = 1UL;
        ulong rawSum = 0UL;
        ulong k8 = 0UL, k4 = 0UL, k2 = 0UL;
        ulong m4 = 0UL, m2 = 0UL, m1 = 0UL;
        for (int i = 0; i < fields.Count; i++)
        {
            var (s, a) = fields[i];
            if (a > maxAlign)
                maxAlign = a;
            rawSum += s;
            if (a >= 8UL)
                k8++;
            else if (a == 4UL)
                k4++;
            else if (a == 2UL)
                k2++;

            if (s % 8UL != 0UL)
                m4++;
            if (s % 4UL != 0UL)
                m2++;
            if (s % 2UL != 0UL)
                m1++;
        }

        ulong pad8 = Math.Min(k8, m4) * (m1 > 0UL ? 7UL : m2 > 0UL ? 6UL : 4UL);
        ulong pad4 = Math.Min(k4, m2) * (m1 > 0UL ? 3UL : 2UL);
        ulong pad2 = Math.Min(k2, m1);
        return (AlignUpArena(Math.Max(1UL, rawSum + pad8 + pad4 + pad2), maxAlign), maxAlign);
    }

    private static (ulong Size, ulong Align) CalcIntSlot(CIntKind kind, ulong ptrSize) => kind switch
    {
        CIntKind.U8 or CIntKind.I8 => (1UL, 1UL),
        CIntKind.U16 or CIntKind.I16 => (2UL, 2UL),
        CIntKind.U32 or CIntKind.I32 or CIntKind.Hex32 => (4UL, 4UL),
        CIntKind.Size or CIntKind.UIntPtr => (ptrSize, ptrSize),
        _ => (8UL, 8UL)
    };

    private static bool TryInferScalarArrayElement(string? cType, out CIntKind kind, out bool isBool)
    {
        isBool = false;
        switch (cType?.Trim())
        {
            case "uint8_t":   kind = CIntKind.U8;      return true;
            case "int8_t":    kind = CIntKind.I8;      return true;
            case "uint16_t":  kind = CIntKind.U16;     return true;
            case "int16_t":   kind = CIntKind.I16;     return true;
            case "uint32_t":  kind = CIntKind.U32;     return true;
            case "int32_t":   kind = CIntKind.I32;     return true;
            case "uint64_t":  kind = CIntKind.U64;     return true;
            case "int64_t":   kind = CIntKind.I64;     return true;
            case "size_t":    kind = CIntKind.Size;    return true;
            case "uintptr_t": kind = CIntKind.UIntPtr; return true;
            case "bool":      kind = CIntKind.U8;      isBool = true; return true;
            default:          kind = CIntKind.U32;     return false;
        }
    }

    private static ulong ResolveScalarElementSize(FieldSchemaEntry f, ulong ptrSize) =>
        f.ArrayElementIsBool ? 1UL : CalcIntSlot(f.IntKind, ptrSize).Size;

    private static (ulong Size, ulong Align) CalcSchemaFieldSlot(FieldSchemaEntry f, ulong ptrSize) => f.Kind switch
    {
        FieldSchemaKind.Bool => (1UL, 1UL),
        FieldSchemaKind.Int => CalcIntSlot(f.IntKind, ptrSize),
        FieldSchemaKind.Bytes => (ptrSize == 4UL ? 8UL : 16UL, ptrSize),
        FieldSchemaKind.Struct when f.NestedStruct is not null =>
            CalcSchemaStructLayout(f.NestedStruct, ptrSize) is var (ns, na)
                ? (Math.Max(ns, ptrSize), Math.Max(na, ptrSize))
                : (ptrSize, ptrSize),
        _ => (ptrSize, ptrSize)
    };

    private static (ulong Size, ulong Align) CalcSchemaStructLayout(StructSchema? schema, ulong ptrSize)
    {
        if (schema is null)
            return (0UL, 1UL);

        var slots = new (ulong Size, ulong Align)[schema.Fields.Count];
        for (int i = 0; i < schema.Fields.Count; i++)
            slots[i] = CalcSchemaFieldSlot(schema.Fields[i], ptrSize);
        return CalcWorstCaseStructLayout(slots);
    }

    private static ulong EstimateSchemaDynamicBytes(
        StructSchema? schema,
        ulong ptrSize,
        bool includeArrays = true)
    {
        if (schema is null)
            return 0UL;

        static ulong AlignUp4(ulong n) => (n + 3UL) & ~3UL;

        ulong dyn = 0UL;
        foreach (var f in schema.Fields)
        {
            switch (f.Kind)
            {
                case FieldSchemaKind.Bytes:
                    // Each non-empty os_dtb_bytes allocates AlignUp(len, 4) + up to 3B alignment slack.
                    dyn += AlignUp4(f.MaxCount) + 4UL;
                    break;
                case FieldSchemaKind.Str:
                    dyn += 64UL;
                    break;
                case FieldSchemaKind.Struct when f.NestedStruct is not null:
                    // Nested struct size is already accounted once in parent's layout; add ptrSize + 4B + 7B align
                    // slack to cover PTR_OR_NULL heap-like arena allocation without double-counting the struct body.
                    dyn += ptrSize + 11UL + EstimateSchemaDynamicBytes(f.NestedStruct, ptrSize, includeArrays);
                    break;
                case FieldSchemaKind.Array when includeArrays:
                    if (f.ArrayElementStruct is not null)
                    {
                        var (elemSz, _) = CalcSchemaStructLayout(f.ArrayElementStruct, ptrSize);
                        dyn += 7UL + (ulong)f.MaxCount * (elemSz + EstimateSchemaDynamicBytes(f.ArrayElementStruct, ptrSize, includeArrays));
                    }
                    else
                    {
                        dyn += 7UL + (ulong)f.MaxCount * ResolveScalarElementSize(f, ptrSize);
                    }
                    break;
            }
        }
        return dyn;
    }

    private static ulong EstimateTopStructSchemaArenaBytes(
        StructSchema? schema,
        ulong ptrSize,
        bool includeArrays = true)
    {
        if (schema is null)
            return 0UL;
        var (sz, _) = CalcSchemaStructLayout(schema, ptrSize);
        return AlignUpArena(sz, 8UL) + EstimateSchemaDynamicBytes(schema, ptrSize, includeArrays);
    }

    private static (ulong Size, ulong Align) CalcValueStructLayout(CStruct st, ulong ptrSize)
    {
        var slots = new (ulong Size, ulong Align)[st.Fields.Count];
        for (int i = 0; i < st.Fields.Count; i++)
            slots[i] = CalcValueFieldSlot(st.Fields[i].Value, ptrSize);
        return CalcWorstCaseStructLayout(slots);
    }

    private static (ulong Size, ulong Align) CalcValueFieldSlot(CValue? v, ulong ptrSize) => v switch
    {
        CBool => (1UL, 1UL),
        CInt ci => CalcIntSlot(ci.Kind, ptrSize),
        CIdent id => id.NumericValue.HasValue ? CalcIntSlot(id.NumericKind, ptrSize) : (ptrSize, ptrSize),
        CBytes => (ptrSize == 4UL ? 8UL : 16UL, ptrSize),
        CStruct nested => CalcValueStructLayout(nested, ptrSize) is var (ns, na)
            ? (Math.Max(ns, ptrSize), Math.Max(na, ptrSize))
            : (ptrSize, ptrSize),
        // Pointers (CStr, CArray, CRefNode, CRefProvider, CRefStorage, CNull / PTR_OR_NULL)
        _ => (ptrSize, ptrSize)
    };

    private static void AllocValueDynamicInArena(
        ref ulong used,
        CValue? val,
        bool isNestedStructField,
        ulong ptrSize)
    {
        static void Alloc(ref ulong u, ulong size, ulong align)
        {
            if (size == 0UL)
                return;
            u = AlignUpArena(u, align) + size;
        }

        static void AllocStr(ref ulong u, string? s)
        {
            if (string.IsNullOrEmpty(s))
                Alloc(ref u, 1UL, 1UL);
            else
                Alloc(ref u, (ulong)Encoding.UTF8.GetByteCount(s) + 1UL, 1UL);
        }

        switch (val)
        {
            case CStr cs:
                AllocStr(ref used, cs.Value);
                break;

            case CBytes cb:
                if (cb.Data.Length > 0)
                    Alloc(ref used, AlignUpArena((ulong)cb.Data.Length, 4UL), 4UL);
                break;

            case CIdent id when !id.NumericValue.HasValue:
                AllocStr(ref used, id.Name);
                break;

            case CStruct sub:
                if (isNestedStructField)
                {
                    // Struct body is already counted once in parent's layout; aligning to 8 and adding
                    // (ptrSize + 4) guarantees upper bound for PTR_OR_NULL allocation by induction.
                    Alloc(ref used, ptrSize + 4UL, 8UL);
                }
                foreach (var sf in sub.Fields)
                    AllocValueDynamicInArena(ref used, sf.Value, isNestedStructField: true, ptrSize);
                break;

            case CArray arr when arr.Items.Count > 0:
            {
                ulong maxElemSz = 0UL;
                foreach (var it in arr.Items)
                {
                    ulong eSz = it is CStruct elemSt
                        ? CalcValueStructLayout(elemSt, ptrSize).Size
                        : CalcValueFieldSlot(it, ptrSize).Size;
                    if (eSz > maxElemSz)
                        maxElemSz = eSz;
                }
                Alloc(ref used, (ulong)arr.Items.Count * Math.Max(1UL, maxElemSz), 8UL);
                foreach (var it in arr.Items)
                    AllocValueDynamicInArena(ref used, it, isNestedStructField: false, ptrSize);
                break;
            }
        }
    }

    private static ulong EstimateSingleStructArenaBytes(CValue? value, ulong ptrSize)
    {
        if (value is not CStruct root)
            return 0UL;

        var (sz, align) = CalcValueStructLayout(root, ptrSize);
        ulong used = AlignUpArena(0UL, align) + sz;
        foreach (var f in root.Fields)
            AllocValueDynamicInArena(ref used, f.Value, isNestedStructField: true, ptrSize);
        return used;
    }

    public static ulong EstimatePlatformConfigArenaBytes(
        IPlatform platform,
        ulong? fixedBoardNameBudgetBytes = null)
    {
        ArgumentNullException.ThrowIfNull(platform);
        if (platform.Devices.Count == 0 && platform.MemoryWindows.Count == 0)
            return 0UL;

        ulong ptrSize = ResolvePointerSize(platform.Chip);
        ulong memWinSize = ptrSize == 4UL ? 32UL : 48UL;
        ulong used = 0UL;

        void Alloc(ulong size, ulong align)
        {
            if (size == 0UL)
                return;
            used = AlignUpArena(used, align) + size;
        }

        void AllocStr(string? s)
        {
            if (string.IsNullOrEmpty(s))
                Alloc(1UL, 1UL);
            else
                Alloc((ulong)Encoding.UTF8.GetByteCount(s) + 1UL, 1UL);
        }

        void AllocTopStruct(CStruct st)
        {
            var (sz, align) = CalcValueStructLayout(st, ptrSize);
            Alloc(sz, align);
            foreach (var f in st.Fields)
                AllocValueDynamicInArena(ref used, f.Value, isNestedStructField: true, ptrSize);
        }

        if (fixedBoardNameBudgetBytes is ulong fixedBoardName)
            Alloc(fixedBoardName, 1UL);
        else
            AllocStr(platform.BoardName);

        if (platform.MemoryWindows.Count > 0)
        {
            Alloc((ulong)platform.MemoryWindows.Count * memWinSize, 8UL);
            foreach (var w in platform.MemoryWindows)
                AllocStr(w.Name);
        }

        var orderedDevs = OrderDevicesForDtb(platform.Devices);

        // Pass 1 (matches dtb_decode.c): device Name and Compatible strings
        foreach (var dev in orderedDevs)
        {
            AllocStr(dev.Name);
            AllocStr(dev.Driver?.Compatible ?? string.Empty);
        }

        // Pass 2 (matches dtb_decode.c): Resources -> FamilyConfig -> HwConfig
        foreach (var dev in orderedDevs)
        {
            try
            {
                foreach (var res in dev.Resources)
                {
                    if (res?.Config is CStruct resSt)
                        AllocTopStruct(resSt);
                }
                if (!string.IsNullOrEmpty(dev.Family?.Name) && dev.FamilyConfig is CStruct famSt)
                    AllocTopStruct(famSt);
                if (dev.HwConfig is CStruct hwSt)
                    AllocTopStruct(hwSt);
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException)
            {
                // Reported by ValidateBoardCValues.
            }
        }

        return used;
    }

    public static IReadOnlyList<IDeviceNode> OrderDevicesForDtb(IEnumerable<IDeviceNode> rawDevices)
    {
        ArgumentNullException.ThrowIfNull(rawDevices);
        IReadOnlyList<IDeviceNode> devices = rawDevices as IReadOnlyList<IDeviceNode> ?? rawDevices.ToArray();
        int count = devices.Count;
        if (count <= 1)
            return devices;

        var firstIndexByNode = new Dictionary<IDeviceNode, int>(ReferenceEqualityComparer.Instance);
        for (int i = 0; i < count; i++)
            firstIndexByNode.TryAdd(devices[i], i);

        var children = new List<int>[count];
        var inDegree = new int[count];
        for (int i = 0; i < count; i++)
            children[i] = [];

        for (int i = 0; i < count; i++)
        {
            var parent = devices[i].Parent;
            if (parent is null || ReferenceEquals(parent, devices[i]))
                continue;
            if (firstIndexByNode.TryGetValue(parent, out int parentIdx) && parentIdx != i)
            {
                children[parentIdx].Add(i);
                inDegree[i]++;
            }
        }

        var ready = new SortedSet<(int Level, string Name, int Index)>(DtbDeviceOrderComparer.Instance);
        var visited = new bool[count];
        for (int i = 0; i < count; i++)
        {
            if (inDegree[i] == 0)
                ready.Add(((int)devices[i].Level, devices[i].Name ?? string.Empty, i));
        }

        var ordered = new List<IDeviceNode>(count);
        while (ready.Count > 0)
        {
            var min = ready.Min;
            ready.Remove(min);
            visited[min.Index] = true;
            ordered.Add(devices[min.Index]);

            foreach (int childIdx in children[min.Index])
            {
                int next = --inDegree[childIdx];
                if (next == 0)
                    ready.Add(((int)devices[childIdx].Level, devices[childIdx].Name ?? string.Empty, childIdx));
            }
        }

        if (ordered.Count < count)
        {
            var rem = new List<(int Level, string Name, int Index)>(count - ordered.Count);
            for (int i = 0; i < count; i++)
            {
                if (!visited[i])
                    rem.Add(((int)devices[i].Level, devices[i].Name ?? string.Empty, i));
            }
            rem.Sort(DtbDeviceOrderComparer.Instance);
            foreach (var item in rem)
                ordered.Add(devices[item.Index]);
        }

        return ordered;
    }

    public static IReadOnlyList<StorageRequest> CollectDeviceCRefStoragesInDtbOrder(IDeviceNode device)
    {
        ArgumentNullException.ThrowIfNull(device);
        var list = new List<StorageRequest>();

        try
        {
            foreach (var res in device.Resources)
            {
                if (res is not null)
                    AppendCRefStorages(res.Config, list);
            }

            if (!string.IsNullOrEmpty(device.Family?.Name))
                AppendCRefStorages(device.FamilyConfig, list);

            AppendCRefStorages(device.HwConfig, list);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException)
        {
            // Malformed CValue diagnostics are emitted by ValidateBoardCValues.
        }

        return list;
    }

    public static void AppendMergedNamedDomainPools(
        List<FamilyStoragePool> targetPools,
        IEnumerable<IDeviceNode> devices,
        Func<FamilyRef?, bool> isMatchingFamily,
        string baseSymbol,
        CType elementType,
        uint minPoolAlign,
        string familyName,
        string cFamilyEnumMacro)
    {
        ArgumentNullException.ThrowIfNull(targetPools);
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(isMatchingFamily);

        var orderedDevices = OrderDevicesForDtb(devices);
        var domainGroups = new List<(string CanonicalDomain, uint MaxReqAlign, List<StorageRequest> Requests)>();
        var groupIndexByDomain = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);

        foreach (var device in orderedDevices)
        {
            if (!isMatchingFamily(device.Family))
                continue;

            var dtbStorages = CollectDeviceCRefStoragesInDtbOrder(device);
            var seenInDtb = new HashSet<StorageRequest>(dtbStorages, ReferenceEqualityComparer.Instance);
            var combined = new List<StorageRequest>(dtbStorages);
            foreach (var st in device.Storage)
            {
                if (st is not null && seenInDtb.Add(st))
                    combined.Add(st);
            }

            foreach (var st in combined)
            {
                if (st is null || st.Bytes == 0u || string.IsNullOrWhiteSpace(st.MemoryDomain))
                    continue;

                string canonical = st.MemoryDomain.Trim();
                uint reqAlign = st.Align > 0u && BitOperations.IsPow2(st.Align) ? st.Align : 1u;
                if (!groupIndexByDomain.TryGetValue(canonical, out int grpIdx))
                {
                    grpIdx = domainGroups.Count;
                    groupIndexByDomain.Add(canonical, grpIdx);
                    domainGroups.Add((canonical, reqAlign, [st]));
                }
                else
                {
                    var cur = domainGroups[grpIdx];
                    cur.Requests.Add(st);
                    domainGroups[grpIdx] = (cur.CanonicalDomain, Math.Max(cur.MaxReqAlign, reqAlign), cur.Requests);
                }
            }
        }

        for (int i = 0; i < domainGroups.Count; i++)
        {
            var grp = domainGroups[i];
            uint poolAlign = Math.Max(minPoolAlign, grp.MaxReqAlign);
            ulong offset64 = 0UL;
            foreach (var req in grp.Requests)
            {
                uint reqAlign = req.Align > 0u && BitOperations.IsPow2(req.Align) ? req.Align : 1u;
                ulong pad = ((ulong)reqAlign - (offset64 % reqAlign)) % reqAlign;
                offset64 += pad + req.Bytes;
            }

            uint poolIdx = (uint)(i + 1);
            string sym = poolIdx == 1u ? baseSymbol : $"{baseSymbol}_{poolIdx}";
            targetPools.Add(new FamilyStoragePool(
                Symbol: sym,
                ElementType: elementType,
                Count: (uint)Math.Min(offset64, uint.MaxValue),
                Align: poolAlign,
                MemoryDomain: grp.CanonicalDomain,
                IsDevicePool: false,
                FamilyName: familyName,
                CFamilyEnumMacro: cFamilyEnumMacro));
        }
    }

    private static void AppendCRefStorages(CValue? value, List<StorageRequest> target)
    {
        switch (value)
        {
            case CRefStorage rs when rs.Storage is not null:
                target.Add(rs.Storage);
                break;

            case CStruct st:
                foreach (var field in st.Fields)
                    AppendCRefStorages(field.Value, target);
                break;

            case CArray arr:
                foreach (var item in arr.Items)
                    AppendCRefStorages(item, target);
                break;
        }
    }

    private sealed class DtbDeviceOrderComparer : IComparer<(int Level, string Name, int Index)>
    {
        public static DtbDeviceOrderComparer Instance { get; } = new();

        public int Compare((int Level, string Name, int Index) x, (int Level, string Name, int Index) y)
        {
            int cmp = x.Level.CompareTo(y.Level);
            if (cmp != 0)
                return cmp;
            cmp = StringComparer.Ordinal.Compare(x.Name, y.Name);
            if (cmp != 0)
                return cmp;
            return x.Index.CompareTo(y.Index);
        }
    }
}
