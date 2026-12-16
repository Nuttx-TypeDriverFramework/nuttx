using System.Runtime.Loader;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.NuttX.Families.Usb;

namespace CSConfig.NuttX;

public sealed class NuttXDtbCompilePolicy : IDtbCompilePolicy
{
    public static NuttXDtbCompilePolicy Instance { get; } = new();

    private NuttXDtbCompilePolicy() { }

    public AssemblyLoadContext HostLoadContext =>
        AssemblyLoadContext.GetLoadContext(typeof(NuttXDtbCompilePolicy).Assembly) ?? AssemblyLoadContext.Default;

    public IReadOnlyList<string> AdditionalReferencePaths { get; } =
    [
        typeof(CSConfig.Config.IHardwareFacts).Assembly.Location,
        typeof(NuttXFamilyRegistry).Assembly.Location
    ];

    public IDisposable? EnterValidationScope(IPlatform platform, bool isOverlay)
    {
        ArgumentNullException.ThrowIfNull(platform);
        return FamilyDmaValidation.UsePlatformValidationScope(
            platform.Chip,
            platform.MemoryWindows);
    }

    public IPlatform? CreateBasePlatform(
        BoardDefinition baseBoard,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx,
        out IReadOnlyDictionary<IDeviceNode, IDeviceNode> originalToBoundMap)
    {
        var plat = NuttXPlatform.TryCreate(
            baseBoard,
            isDerived: false,
            sourceFile,
            sourceRootDirectory,
            ctx);
        originalToBoundMap = plat?.OriginalToBoundMap
            ?? new Dictionary<IDeviceNode, IDeviceNode>(ReferenceEqualityComparer.Instance);
        return plat;
    }

    public void ValidateBasePlatformInto(IPlatform basePlatform, ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(basePlatform);
        ArgumentNullException.ThrowIfNull(ctx);

        if (basePlatform is NuttXPlatform nuttxPlatform)
            nuttxPlatform.ValidateInto(ctx);
        else if (basePlatform is BoardPlatform boardPlatform)
            boardPlatform.ValidateInto(ctx);
        else
            basePlatform.Validate(ctx);
    }

    public IReadOnlyList<IDeviceNode> CompileOverlayDevices(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(basePlatform);
        ArgumentNullException.ThrowIfNull(overlayDevices);
        ArgumentNullException.ThrowIfNull(overlayAliases);
        ArgumentNullException.ThrowIfNull(ctx);

        var baseSet = new HashSet<IDeviceNode>(basePlatform.Devices, ReferenceEqualityComparer.Instance);
        bool hasBaseUsbParentError = false;
        foreach (var dev in overlayDevices)
        {
            if (dev is IUsbFunctionNode fn && fn.Parent is not null && baseSet.Contains(fn.Parent))
            {
                SourceRef devSrc = (dev.Source ?? new SourceRef(sourceFile, dev.Name)).Normalize(sourceRootDirectory);
                ctx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"Overlay USB function '{fn.Name}' cannot attach to base USB controller '{fn.Parent.Name}'; base composite USB descriptors are immutable.");
                hasBaseUsbParentError = true;
            }
        }

        if (hasBaseUsbParentError)
            return overlayDevices;

        var compileCtx = new PlatformCompileContext(
            new Chosen(),
            overlayAliases,
            overlayName,
            isDerived: false,
            sourceFile,
            sourceRootDirectory);

        return NuttXPlatform.RunFamilyDeviceCompilers(
            overlayDevices,
            compileCtx,
            (devs, replacements, vctx) => PlatformGraphBinder.RemapOnly(
                devs,
                replacements,
                basePlatform.Chip,
                basePlatform.Clock,
                vctx),
            ctx);
    }

    public void ValidateOverlay(
        IPlatform basePlatform,
        BoardDefinition baseBoard,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(basePlatform);
        ArgumentNullException.ThrowIfNull(baseBoard);
        ArgumentNullException.ThrowIfNull(overlayDevices);
        ArgumentNullException.ThrowIfNull(overlayAliases);
        ArgumentNullException.ThrowIfNull(ctx);

        var includedDrivers = new HashSet<DriverRef>(basePlatform.IncludedDrivers);
        var includedFamilies = new HashSet<FamilyRef>(basePlatform.IncludedFamilies);

        var requirements = HardwareProfile.DeriveRequirements(baseBoard, basePlatform);
        var requiredSymbols = requirements
            .Where(r => r.Required)
            .Select(r => r.Symbol)
            .ToHashSet(StringComparer.Ordinal);
        bool firmwareRequiresDma = requiredSymbols.Contains("OS_DMA");

        Dictionary<DriverRef, StructSchema?>? driverSchemas = null;
        Dictionary<FamilyRef, StructSchema?>? familySchemas = null;
        Dictionary<string, StructSchema?>? providerSchemas = null;
        try
        {
            driverSchemas = SchemaExtractor.BuildFirmwareDriverSchemas(basePlatform);
            familySchemas = SchemaExtractor.BuildFirmwareFamilySchemas(basePlatform);
            providerSchemas = SchemaExtractor.BuildFirmwareProviderSchemas(basePlatform);
        }
        catch (InvalidDataException ex)
        {
            HardwareDiagnostics.NormalizeDiagnosticException(
                ex,
                new SourceRef(sourceFile, nameof(OverlayDefinition.GetDevices)),
                sourceRootDirectory,
                ctx,
                "OSCFG_CONFIG_MISSING");
        }

        var validDevices = new HashSet<IDeviceNode>(basePlatform.Devices, ReferenceEqualityComparer.Instance);
        foreach (var d in overlayDevices)
            validDevices.Add(d);

        var validProviders = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
        foreach (var p in basePlatform.Providers)
            validProviders.TryAdd(p.Symbol, p);

        var numericIdents = new Dictionary<string, (ulong Value, CIntKind Kind)>(StringComparer.Ordinal);
        string baseSourceFile = basePlatform.Source?.File ?? basePlatform.BoardName;
        CValueValidator.ValidateFirmwareSchemaCValues(basePlatform, baseSourceFile, numericIdents, ctx);
        CValueValidator.ValidateBoardCValues(basePlatform, sourceRootDirectory: null, numericIdents, ctx);

        foreach (var dev in overlayDevices)
        {
            SourceRef devSrc = (dev.Source ?? new SourceRef(sourceFile, dev.Name)).Normalize(sourceRootDirectory);

            if (!AliasCollector.IsSupportedFamilyName(dev.Family.Name))
            {
                ctx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"Overlay device '{dev.Name}' references unsupported peripheral family '{dev.Family.Name}'.");
            }
            else if (!includedFamilies.Contains(dev.Family))
            {
                ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                    $"Overlay device '{dev.Name}' requires family '{dev.Family.Name}' ({dev.Family.ConfigSymbol}), which is not included in base board '{basePlatform.BoardName}'; add a matching driver to Firmware.AlsoSupport.");
            }

            bool driverIncluded = includedDrivers.Contains(dev.Driver);
            if (!driverIncluded)
            {
                ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                    $"{dev.Name} requires driver {dev.Driver.ConfigSymbol} ({dev.Driver.Compatible}), which is not included in base board {basePlatform.BoardName}; add it to Firmware.AlsoSupport.");
            }

            try
            {
                if (!firmwareRequiresDma && HardwareProfile.DeviceUsesDma(dev))
                {
                    ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                        $"{dev.Name} requires OS_DMA, which is not compiled into base board {basePlatform.BoardName} firmware; add DMA support to Firmware.AlsoSupport or enable DMA on a base-board device.");
                }

                if (dev is IExtraConfigNode extraNode && extraNode.ExtraConfigSymbols is not null)
                {
                    foreach (var extraSym in extraNode.ExtraConfigSymbols)
                    {
                        if (string.IsNullOrWhiteSpace(extraSym) || extraSym == "OS_DMA")
                            continue;
                        if (!requiredSymbols.Contains(extraSym))
                        {
                            ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                $"{dev.Name} requires {extraSym}, which is not compiled into base board {basePlatform.BoardName} firmware; add it via Firmware.AlsoSupport.");
                        }
                    }
                }

                CValue hwConfig = dev.HwConfig;
                if (driverIncluded &&
                    driverSchemas is not null &&
                    driverSchemas.TryGetValue(dev.Driver, out var drvSchema) &&
                    CValueValidation.HasValidStructure(hwConfig))
                {
                    SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                        drvSchema,
                        hwConfig,
                        dev.Driver.ConfigType.Name,
                        devSrc,
                        $"{dev.Name}.HwConfig",
                        ctx);
                }

                CValueValidator.ValidateCValue(
                    hwConfig, devSrc, $"{dev.Name}.HwConfig",
                    validDevices, validProviders, validStorage: null, numericIdents, ctx,
                    validateNeutralCValues: false);

                CValue familyConfig = dev.FamilyConfig;
                if (familySchemas is not null &&
                    familySchemas.TryGetValue(dev.Family, out var famSchema) &&
                    CValueValidation.HasValidStructure(familyConfig))
                {
                    SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                        famSchema,
                        familyConfig,
                        dev.Family.FamilyConfigType.Name,
                        devSrc,
                        $"{dev.Name}.FamilyConfig",
                        ctx);
                }

                CValueValidator.ValidateCValue(
                    familyConfig, devSrc, $"{dev.Name}.FamilyConfig",
                    validDevices, validProviders, validStorage: null, numericIdents, ctx,
                    validateNeutralCValues: false);

                if (dev.Resources is not null)
                {
                    int resIdx = 0;
                    foreach (var res in dev.Resources)
                    {
                        if (res is not null)
                        {
                            CValueValidator.ValidateCValue(
                                res.Config, devSrc, $"{dev.Name}.Resources[{resIdx}]",
                                validDevices, validProviders, validStorage: null, numericIdents, ctx,
                                validateNeutralCValues: false);

                            if (res.Provider is not null &&
                                !string.IsNullOrWhiteSpace(res.Provider.Symbol) &&
                                providerSchemas is not null &&
                                validProviders.TryGetValue(res.Provider.Symbol, out var registeredProv) &&
                                ReferenceEquals(registeredProv, res.Provider) &&
                                providerSchemas.TryGetValue(registeredProv.Symbol, out var provSchema) &&
                                CValueValidation.HasValidStructure(res.Config))
                            {
                                SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                                    provSchema,
                                    res.Config,
                                    registeredProv.ConfigType.Name,
                                    devSrc,
                                    $"{dev.Name}.Resources[{resIdx}]({registeredProv.Symbol})",
                                    ctx);
                            }
                        }
                        resIdx++;
                    }
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                HardwareDiagnostics.NormalizeDiagnosticException(ex, devSrc, sourceRootDirectory, ctx, "OSCFG_CONFIG_MISSING");
            }
        }

        // Combined base + overlay board-level checks (bus session limits, DMA SRAM budgets, storage domain budgets).
        var combinedView = new CombinedOverlayPlatformView(
            basePlatform,
            overlayDevices,
            overlayAliases,
            overlayName,
            new SourceRef(sourceFile, nameof(OverlayDefinition)).Normalize(sourceRootDirectory));

        try
        {
            foreach (var pkg in NuttXFamilyRegistry.All)
                pkg.ValidateBoard(combinedView, ctx);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            HardwareDiagnostics.NormalizeDiagnosticException(
                ex,
                new SourceRef(sourceFile, nameof(OverlayDefinition.GetDevices)),
                sourceRootDirectory,
                ctx);
        }

        NuttXPlatform.ValidateStorageDomainHeapBacking(
            basePlatform,
            overlayDevices,
            firmwareRequiresDma,
            isOverlay: true,
            basePlatform.Firmware.ManualHeapWindows,
            ctx,
            sourceFile,
            sourceRootDirectory);

        NuttXPlatform.ValidateDmaRegionBudgets(
            combinedView,
            ctx,
            new SourceRef(sourceFile, nameof(BoardDefinition.Chip)).Normalize(sourceRootDirectory),
            sourceRootDirectory);

        StorageLayoutBuilder.ValidateBoardDomainBudgetsWithManualWindows(
            combinedView,
            ctx,
            sourceRootDirectory,
            sourceFile,
            basePlatform.Firmware.ManualHeapWindows,
            isOverlay: true,
            firmwareRequiresDmaOverride: firmwareRequiresDma);

        ValidateOverlayAliasesNuttX(
            basePlatform,
            overlayAliases,
            sourceFile,
            sourceRootDirectory,
            ctx);
    }

    public byte[]? ComputeEarlyBootFingerprint(
        BoardDefinition board,
        IPlatform platform,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(board);
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        try
        {
            var profile = platform is NuttXPlatform nuttxPlatform
                ? HardwareProfile.FromValidatedMain(
                    board,
                    nuttxPlatform,
                    mainSourceFile: sourceFile,
                    sourceRootDirectory: sourceRootDirectory)
                : HardwareProfile.From(
                    board,
                    derivedBoards: null,
                    boardId: null,
                    linkerScript: null,
                    project: null,
                    mainSourceFile: sourceFile,
                    sourceRootDirectory: sourceRootDirectory);
            return profile.CachedFirmwareFingerprint is { Length: > 0 } cachedFp
                ? cachedFp.ToArray()
                : FirmwareFingerprintEmitter.ComputeBytes(profile);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            HardwareDiagnostics.NormalizeDiagnosticException(
                ex,
                new SourceRef(sourceFile, nameof(BoardDefinition)),
                sourceRootDirectory,
                ctx,
                "OSCFG_CONFIG_MISSING");
            return null;
        }
    }

    private static void ValidateOverlayAliasesNuttX(
        IPlatform basePlatform,
        Aliases overlayAliases,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        var boundBaseAliases = new HashSet<string>(StringComparer.Ordinal);
        foreach (var entry in basePlatform.Aliases)
        {
            if (entry is not null && !string.IsNullOrWhiteSpace(entry.Name))
                boundBaseAliases.Add(entry.Name);
        }

        var fwAliasByName = new Dictionary<string, FirmwareAliasSpec>(StringComparer.Ordinal);
        var snakeOwner = new Dictionary<string, string>(StringComparer.Ordinal);
        try
        {
            foreach (var spec in AliasCollector.CollectFirmwareAliases(basePlatform))
            {
                fwAliasByName[spec.AliasName] = spec;
                snakeOwner[spec.SnakeName] = spec.AliasName;
            }
        }
        catch (InvalidDataException)
        {
            // Base platform aliases were already validated in Step 1.
        }

        var aliasSrc = new SourceRef(sourceFile, nameof(OverlayDefinition.GetAliases)).Normalize(sourceRootDirectory);
        var seenRaw = new HashSet<string>(StringComparer.Ordinal);

        foreach (var entry in overlayAliases)
        {
            if (entry is null || string.IsNullOrWhiteSpace(entry.Name) || !seenRaw.Add(entry.Name))
                continue;

            SourceRef entrySrc = entry.Source is { File.Length: > 0 }
                ? entry.Source.Normalize(sourceRootDirectory)
                : aliasSrc;

            bool isUnboundOptionalBase = fwAliasByName.TryGetValue(entry.Name, out var fwSpec)
                && fwSpec.Optional
                && !boundBaseAliases.Contains(entry.Name);

            if (HardwareDiagnostics.IsValidAliasName(entry.Name))
            {
                string snake = AliasCollector.ToSnakeIdentifier(entry.Name);
                if (!CValueValidation.IsValidIdentifier(snake))
                {
                    ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                        $"Overlay alias '{entry.Name}' produces invalid C identifier '{snake}'.");
                }
                else if (snakeOwner.TryGetValue(snake, out string? existingOwner))
                {
                    if (!((isUnboundOptionalBase || boundBaseAliases.Contains(entry.Name)) &&
                          string.Equals(existingOwner, entry.Name, StringComparison.Ordinal)))
                    {
                        ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                            $"Overlay alias '{entry.Name}' collides with alias '{existingOwner}' on C identifier 'g_os_alias_{snake}'.");
                    }
                }
                else
                {
                    snakeOwner[snake] = entry.Name;
                }
            }
        }
    }

    private sealed class CombinedOverlayPlatformView(
        IPlatform basePlatform,
        IReadOnlyList<IDeviceNode> overlayDevices,
        Aliases overlayAliases,
        string overlayName,
        SourceRef overlaySource) : IPlatform
    {
        public string BoardName => overlayName;
        public bool IsDerived => false;
        public bool IsCompiled => true;
        public SourceRef? Source => overlaySource;
        public IChip Chip => basePlatform.Chip;
        public IClockPlan Clock => basePlatform.Clock;
        public FirmwareDecl Firmware => basePlatform.Firmware;
        public IReadOnlyList<IDeviceNode> Devices { get; } = [.. basePlatform.Devices, .. overlayDevices];
        public IReadOnlyList<IProviderNode> Providers => basePlatform.Providers;
        public IReadOnlyList<MemoryWindow> MemoryWindows => basePlatform.MemoryWindows;
        public Aliases Aliases => overlayAliases;
        public Chosen Chosen { get; } = new();
        public IReadOnlyList<DriverRef> IncludedDrivers => basePlatform.IncludedDrivers;
        public IReadOnlyList<FamilyRef> IncludedFamilies => basePlatform.IncludedFamilies;
        public void Validate(ValidationContext ctx) { }
    }
}
