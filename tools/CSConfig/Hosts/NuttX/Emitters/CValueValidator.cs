using CSConfig.Hardware;

namespace CSConfig.NuttX;

internal static class CValueValidator
{
    public static void ValidateCValue(
        CValue? value,
        SourceRef source,
        string subjectLabel,
        IReadOnlySet<IDeviceNode>? validDevices,
        IReadOnlyDictionary<string, IProviderNode>? validProviders,
        IReadOnlySet<StorageRequest>? validStorage,
        Dictionary<string, (ulong Value, CIntKind Kind)>? numericIdents,
        ValidationContext ctx,
        bool validateNeutralCValues = true)
    {
        ArgumentNullException.ThrowIfNull(source);
        ArgumentNullException.ThrowIfNull(ctx);

        if (!validateNeutralCValues)
        {
            if (numericIdents is not null)
                CValueValidation.TrackNumericIdents(value, source, subjectLabel, numericIdents, ctx);
            return;
        }

        CValueValidation.ValidateCValue(
            value,
            source,
            subjectLabel,
            ctx,
            validDevices: validDevices,
            validProviders: validProviders,
            validStorage: validStorage,
            numericIdents: numericIdents);
    }

    public static void ValidateFirmwareSchemaCValues(
        IPlatform platform,
        string sourceFile,
        Dictionary<string, (ulong Value, CIntKind Kind)> numericIdents,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(numericIdents);
        ArgumentNullException.ThrowIfNull(ctx);

        var schemaSrc = new SourceRef(sourceFile, nameof(BoardDefinition.Firmware));
        foreach (var fam in platform.IncludedFamilies)
        {
            if (fam.ConfigSchema is { } famProto)
            {
                ValidateCValue(
                    famProto,
                    schemaSrc,
                    $"Family({fam.Name}).ConfigSchema",
                    validDevices: null,
                    validProviders: null,
                    validStorage: null,
                    numericIdents,
                    ctx);
            }
        }
        foreach (var drv in platform.IncludedDrivers)
        {
            if (drv.ConfigSchema is { } drvProto)
            {
                ValidateCValue(
                    drvProto,
                    schemaSrc,
                    $"Driver({drv.Symbol}).ConfigSchema",
                    validDevices: null,
                    validProviders: null,
                    validStorage: null,
                    numericIdents,
                    ctx);
            }
        }
        foreach (var prov in platform.Providers)
        {
            if (prov.ConfigSchema is { } provProto)
            {
                ValidateCValue(
                    provProto,
                    schemaSrc,
                    $"Provider({prov.Symbol}).ConfigSchema",
                    validDevices: null,
                    validProviders: null,
                    validStorage: null,
                    numericIdents,
                    ctx);
            }
        }
    }

    public static void ValidateBoardCValues(
        IPlatform platform,
        string? sourceRootDirectory,
        Dictionary<string, (ulong Value, CIntKind Kind)>? numericIdents,
        ValidationContext ctx,
        bool suppressGetterExceptions = false)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        var validDevices = new HashSet<IDeviceNode>(platform.Devices, ReferenceEqualityComparer.Instance);
        var validProviders = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
        foreach (var p in platform.Providers)
            validProviders.TryAdd(p.Symbol, p);

        string platformSourceFile = platform.Source?.File ?? platform.BoardName;
        bool validateNeutralCValues = platform is not (NuttXPlatform or BoardPlatform);
        SourceRef clkSrc = (platform.Clock.Source ?? new SourceRef(platformSourceFile, nameof(BoardDefinition.Clock)))
            .Normalize(sourceRootDirectory);
        try
        {
            if (platform.Clock.Config is { } clkCfg)
            {
                ValidateCValue(
                    clkCfg,
                    clkSrc,
                    "Clock.Config",
                    validDevices,
                    validProviders,
                    validStorage: null,
                    numericIdents,
                    ctx,
                    validateNeutralCValues: validateNeutralCValues);
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            if (!suppressGetterExceptions)
                HardwareDiagnostics.NormalizeDiagnosticException(ex, clkSrc, sourceRootDirectory, ctx, "OSCFG_CONFIG_MISSING");
        }

        foreach (var dev in platform.Devices)
        {
            SourceRef devSrc = (dev.Source ?? new SourceRef(platformSourceFile, nameof(BoardDefinition.Devices)))
                .Normalize(sourceRootDirectory);
            HashSet<StorageRequest>? validStorage = validateNeutralCValues
                ? new HashSet<StorageRequest>(dev.Storage ?? [], ReferenceEqualityComparer.Instance)
                : null;
            try
            {
                ValidateCValue(
                    dev.HwConfig,
                    devSrc,
                    $"{dev.Name}.HwConfig",
                    validDevices,
                    validProviders,
                    validStorage,
                    numericIdents,
                    ctx,
                    validateNeutralCValues: validateNeutralCValues);
                ValidateCValue(
                    dev.FamilyConfig,
                    devSrc,
                    $"{dev.Name}.FamilyConfig",
                    validDevices,
                    validProviders,
                    validStorage,
                    numericIdents,
                    ctx,
                    validateNeutralCValues: validateNeutralCValues);
                if (dev.Resources is not null)
                {
                    int resIdx = 0;
                    foreach (var res in dev.Resources)
                    {
                        if (res is not null)
                        {
                            ValidateCValue(
                                res.Config,
                                devSrc,
                                $"{dev.Name}.Resources[{resIdx}]",
                                validDevices,
                                validProviders,
                                validStorage,
                                numericIdents,
                                ctx,
                                validateNeutralCValues: validateNeutralCValues);
                        }
                        resIdx++;
                    }
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                if (!suppressGetterExceptions)
                    HardwareDiagnostics.NormalizeDiagnosticException(ex, devSrc, sourceRootDirectory, ctx, "OSCFG_CONFIG_MISSING");
            }
        }
    }
}
