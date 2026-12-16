using System.Security.Cryptography;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

public static class FirmwareFingerprintEmitter
{
    private const string DomainTag = "CSConfig.NuttX.FirmwareFingerprint.v3";

    public static byte[] ComputeBytes(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        return ComputeBytes(
            profile.MainPlatform,
            profile.RequiresDma,
            profile.ExtraFirmwareSymbols);
    }

    internal static byte[] ComputeBytes(FirmwareEmitContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        return ComputeBytesCore(
            ctx.Main,
            ctx.Profile.RequiresDma,
            ctx.Profile.ExtraFirmwareSymbols,
            ctx.OrderedMemoryWindows,
            ctx.SortedProviders,
            ctx.ProviderSchemas,
            ctx.SortedDrivers,
            ctx.DriverSchemas,
            ctx.FamilySchemas,
            ctx.Aliases);
    }

    internal static byte[] ComputeBytes(
        IPlatform mainPlatform,
        bool requiresDma,
        IReadOnlyList<string>? extraFirmwareSymbols = null)
    {
        ArgumentNullException.ThrowIfNull(mainPlatform);

        using var _ = FamilyDmaValidation.UsePlatformValidationScope(mainPlatform.Chip, mainPlatform.MemoryWindows);

        var providerSchemas = SchemaExtractor.BuildFirmwareProviderSchemas(mainPlatform);
        var driverSchemas = SchemaExtractor.BuildFirmwareDriverSchemas(mainPlatform);
        var familySchemas = SchemaExtractor.BuildFirmwareFamilySchemas(mainPlatform);
        var aliases = AliasCollector.CollectFirmwareAliases(mainPlatform);

        var sortedWindows = mainPlatform.MemoryWindows
            .OrderBy(w => w.CpuBase)
            .ThenBy(w => w.DmaBase)
            .ThenBy(w => w.Size)
            .ThenBy(w => w.Name, StringComparer.Ordinal)
            .ToArray();
        var sortedProviders = mainPlatform.Providers
            .OrderBy(p => p.Symbol, StringComparer.Ordinal)
            .ToArray();
        var sortedDrivers = mainPlatform.IncludedDrivers
            .OrderBy(d => d.Compatible, StringComparer.Ordinal)
            .ThenBy(d => d.Symbol, StringComparer.Ordinal)
            .ToArray();

        return ComputeBytesCore(
            mainPlatform,
            requiresDma,
            extraFirmwareSymbols,
            sortedWindows,
            sortedProviders,
            providerSchemas,
            sortedDrivers,
            driverSchemas,
            familySchemas,
            aliases);
    }

    private static byte[] ComputeBytesCore(
        IPlatform mainPlatform,
        bool requiresDma,
        IReadOnlyList<string>? extraFirmwareSymbols,
        IReadOnlyList<MemoryWindow> sortedWindows,
        IReadOnlyList<IProviderNode> sortedProviders,
        IReadOnlyDictionary<string, StructSchema?> providerSchemas,
        IReadOnlyList<DriverRef> sortedDrivers,
        IReadOnlyDictionary<DriverRef, StructSchema?> driverSchemas,
        IReadOnlyDictionary<FamilyRef, StructSchema?> familySchemas,
        IReadOnlyList<FirmwareAliasSpec> aliases)
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);

        void AppendStr(string value) => CValueHasher.AppendStr(sha, value);
        void AppendU32(uint value) => CValueHasher.AppendU32(sha, value);
        void AppendU64(ulong value) => CValueHasher.AppendU64(sha, value);
        void AppendBool(bool value) => CValueHasher.AppendBool(sha, value);

        void AppendSchema(StructSchema? schema)
        {
            if (schema is null)
            {
                AppendBool(false);
                return;
            }

            AppendBool(true);
            AppendStr(schema.CTypeName);
            AppendU32(checked((uint)schema.Fields.Count));
            foreach (var field in schema.Fields)
            {
                AppendStr(field.Name);
                AppendU32((uint)field.Kind);
                AppendU32((uint)field.IntKind);
                AppendStr(field.ElementCType ?? string.Empty);
                AppendBool(field.ArrayElementIsBool);
                AppendU32(field.MaxCount);
                AppendStr(field.CountField ?? string.Empty);
                AppendSchema(field.NestedStruct);
                AppendSchema(field.ArrayElementStruct);
            }
        }

        void AppendCValue(CValue? val) => CValueHasher.AppendCValue(sha, val);

        // 1. Domain & DTB format version (zero board-name / derived-board coupling per I39).
        AppendStr(DomainTag);
        AppendU32(PlatformDtbWriter.FormatVersion);

        // 2. Chip identity, firmware clock tree, & memory topology.
        var chip = mainPlatform.Chip;
        AppendStr(chip.Name);
        AppendStr(chip.Architecture);
        AppendU64(mainPlatform.Clock.SystemClockHz);
        AppendCValue(
            mainPlatform.Clock.BuildFirmwareObject(
                mainPlatform.Devices,
                mainPlatform.Firmware.AlsoSupport)?.Value
            ?? mainPlatform.Clock.Config);

        var sortedIdentity = chip.Identity.OrderBy(kv => kv.Key, StringComparer.Ordinal).ToArray();
        AppendU32(checked((uint)sortedIdentity.Length));
        foreach (var (k, v) in sortedIdentity)
        {
            AppendStr(k);
            AppendStr(v);
        }

        AppendU32(checked((uint)sortedWindows.Count));
        foreach (var w in sortedWindows)
        {
            AppendStr(w.Name);
            AppendU64(w.CpuBase);
            AppendU64(w.DmaBase);
            AppendU64(w.Size);
            AppendU64(w.MasterMask);
            AppendU32((uint)w.Access);
            AppendU32((uint)w.CachePolicy);
            AppendU32(w.CacheLineBytes);
        }

        var sortedManualHeapWindows = NuttXPlatform.ResolveCanonicalManualHeapWindows(mainPlatform);
        AppendU32(checked((uint)sortedManualHeapWindows.Length));
        foreach (var wName in sortedManualHeapWindows)
            AppendStr(wName);

        // 3. Providers & extracted config schema.
        AppendU32(checked((uint)sortedProviders.Count));
        foreach (var p in sortedProviders)
        {
            AppendStr(p.Symbol);
            AppendU32((uint)p.Kind);
            AppendStr(p.ConfigType.Name);
            AppendStr(p.ConfigType.Header);
            AppendSchema(providerSchemas[p.Symbol]);
        }

        // 4. Included drivers & extracted HW/family schemas.
        AppendU32(checked((uint)sortedDrivers.Count));
        foreach (var drv in sortedDrivers)
        {
            AppendStr(drv.Compatible);
            AppendStr(drv.Symbol);
            AppendStr(drv.Header);
            AppendStr(drv.ConfigSymbol);
            AppendStr(drv.Family.Name);
            AppendStr(drv.Family.ConfigSymbol);
            AppendStr(drv.Family.DeviceType.Name);
            AppendStr(drv.Family.FamilyConfigType.Name);
            AppendBool(drv.SupportsPoll);
            AppendBool(drv.SupportsIrq);
            AppendBool(drv.SupportsDma);
            AppendSchema(driverSchemas[drv]);
        }

        var sortedFamilies = mainPlatform.IncludedFamilies
            .OrderBy(f => f.Name, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedFamilies.Length));
        foreach (var fam in sortedFamilies)
        {
            AppendStr(fam.Name);
            AppendStr(fam.ConfigSymbol);
            AppendStr(fam.DeviceType.Name);
            AppendStr(fam.FamilyConfigType.Name);
            AppendSchema(familySchemas[fam]);
        }

        // 5. DMA requirement, extra firmware symbols, and AlsoSupport inclusions.
        AppendBool(requiresDma);

        var sortedExtraSymbols = (extraFirmwareSymbols ?? [])
            .Distinct(StringComparer.Ordinal)
            .OrderBy(s => s, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedExtraSymbols.Length));
        foreach (var sym in sortedExtraSymbols)
            AppendStr(sym);

        var sortedSupport = mainPlatform.Firmware.AlsoSupport
            .OrderBy(s => s.Driver.Compatible, StringComparer.Ordinal)
            .ThenBy(s => s.Driver.Symbol, StringComparer.Ordinal)
            .ToArray();
        AppendU32(checked((uint)sortedSupport.Length));
        foreach (var sup in sortedSupport)
        {
            AppendStr(sup.Driver.Compatible);
            AppendStr(sup.Driver.Symbol);
            var extras = (sup.ExtraConfigSymbols ?? [])
                .OrderBy(x => x, StringComparer.Ordinal)
                .ToArray();
            AppendU32(checked((uint)extras.Length));
            foreach (var ex in extras)
                AppendStr(ex);
            var reqModes = (sup.RequestedTransports ?? [])
                .OrderBy(m => (int)m)
                .ToArray();
            AppendU32(checked((uint)reqModes.Length));
            foreach (var m in reqModes)
                AppendU32((uint)m);
        }

        // 6. Firmware alias contract (zero target device name coupling).
        AppendU32(checked((uint)aliases.Count));
        foreach (var a in aliases)
        {
            AppendStr(a.AliasName);
            AppendStr(a.Family.Name);
            AppendBool(a.Optional);
            bool hasCompat = !string.IsNullOrEmpty(a.Compatible);
            AppendBool(hasCompat);
            if (hasCompat)
                AppendStr(a.Compatible!);
        }

        // 7. DTB partition contract.
        AppendU64(mainPlatform.Firmware.Dtb.Address);
        AppendU64(mainPlatform.Firmware.Dtb.Size);

        return sha.GetHashAndReset();
    }

    public static string ComputeHex(HardwareProfile profile) =>
        Convert.ToHexStringLower(ComputeBytes(profile));

    public static string EmitHeader(HardwareProfile profile)
    {
        ArgumentNullException.ThrowIfNull(profile);
        return EmitHeader(ComputeBytes(profile));
    }

    public static string EmitHeader(ReadOnlySpan<byte> fingerprint)
    {
        if (fingerprint.Length != PlatformDtbWriter.FingerprintSize)
        {
            throw new ArgumentException(
                $"Fingerprint must be {PlatformDtbWriter.FingerprintSize} bytes.",
                nameof(fingerprint));
        }

        string hex = Convert.ToHexStringLower(fingerprint);
        var w = new CSourceWriter();
        w.Line("/* Generated by CSConfig. Do not edit. */");
        w.Line("#ifndef GENERATED_TYPED_FIRMWARE_FINGERPRINT_H");
        w.Line("#define GENERATED_TYPED_FIRMWARE_FINGERPRINT_H");
        w.Line();
        w.Line("#ifndef OS_DTB_FORMAT_VERSION");
        w.Line($"#  define OS_DTB_FORMAT_VERSION {PlatformDtbWriter.FormatVersion}u");
        w.Line("#endif");
        w.Line($"#define OS_FIRMWARE_FINGERPRINT_BYTES {PlatformDtbWriter.FingerprintSize}u");
        w.Line($"#define OS_FIRMWARE_FINGERPRINT_HEX \"{hex}\"");
        w.Line("#define OS_FIRMWARE_FINGERPRINT_INIT \\");
        w.Line("  { \\");
        w.PushIndent();
        w.PushIndent();
        w.AppendHexBytes(fingerprint, bytesPerLine: 8, lineSuffix: " \\");
        w.PopIndent();
        w.PopIndent();
        w.Line("  }");
        w.Line();
        w.Line("#endif /* GENERATED_TYPED_FIRMWARE_FINGERPRINT_H */");
        return w.ToString();
    }
}
