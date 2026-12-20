using System.Buffers.Binary;
using System.Globalization;
using System.Security.Cryptography;
using System.Text;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed record PackageVersion(string Id, string Version);

public sealed record SelectedProject(string BoardId, string Profile, PackageVersion[] Packages)
{
    public static SelectedProject? From(ProjectIdentity? project)
    {
        if (project == null)
            return null;

        var packages = project.AllPackages()
            .Select(p => new PackageVersion(p.Id, p.Version))
            .OrderBy(p => p.Id, StringComparer.Ordinal)
            .ToArray();
        return new SelectedProject(project.Board.Id, project.Board.Profile, packages);
    }
}

public sealed record ConfigRequirement(string Symbol, bool DefaultValue, bool Required, string[] Sources)
{
    public string? Reason => Sources.Length > 0 ? string.Join("; ", Sources) : null;
}

public enum NuttXSymbolType
{
    Bool,
    Tristate,
    Int,
    Hex,
    String
}

public sealed record NuttXConfigSymbol(string Name, NuttXSymbolType Type, string Value, string Source = "");

public interface INuttXChipSymbols
{
    IReadOnlyList<NuttXConfigSymbol> GetConfigSymbols(BoardDefinition board);
}

public sealed record LoadedDerivedBoard(BoardDefinition Board, IPlatform Platform, string SourceFile);

public sealed class HardwareProfile
{
    private readonly bool isValidated;

    public BoardDefinition MainBoard { get; }
    public IPlatform MainPlatform { get; }
    public IReadOnlyList<LoadedDerivedBoard> DerivedBoards { get; }
    public string BoardId { get; }
    public string? LinkerScript { get; }
    public SelectedProject? Project { get; }
    public IReadOnlyDictionary<string, NuttXConfigSymbol> ConfigSymbols { get; }
    public IReadOnlyList<ConfigRequirement> ConfigRequirements { get; }
    internal IReadOnlyList<string> ExtraFirmwareSymbols { get; }
    public IReadOnlyList<string> ActiveModules { get; }
    public bool HasDeclaredModules { get; }
    internal IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> SelectedModuleRoots { get; }
    public IReadOnlyList<SdkAssemblyArtifact> SdkAssemblies { get; }
    public IReadOnlyList<ValidationDiagnostic> Warnings { get; }
    internal byte[]? CachedFirmwareFingerprint { get; }

    public bool RequiresDma => ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required);
    public string ArchKconfigSymbol => MainPlatform.Chip.ArchConfigSymbol;
    public int AddressBits => MainPlatform.Chip.AddressBits;
    public string ArchFamily => IdentityValue("arch_family");
    public string ChipId => IdentityValue("chip_id");
    public string Part => IdentityValue("part", MainPlatform.Chip.Name);
    public string NuttxPart => IdentityValue("nuttx_part", Part);
    public string Package => IdentityValue("package");
    public string Cpu => IdentityValue("core");
    public string Isa => IdentityValue("isa");
    public string CpuFlags => IdentityValue("cpu_flags");
    public IReadOnlyList<string> SocCompileDefinitions => MainPlatform.Chip.SocCompileDefinitions;
    public string? LinkerEntrySymbol => MainPlatform.Chip.LinkerEntrySymbol;
    public string? LinkerFlashEndSymbol => MainPlatform.Chip.LinkerFlashEndSymbol;
    public uint FlashBytes => uint.TryParse(IdentityValue("flash_bytes"), NumberStyles.Integer, CultureInfo.InvariantCulture, out uint fb) ? fb : 0u;

    private HardwareProfile(
        BoardDefinition mainBoard,
        IPlatform mainPlatform,
        IReadOnlyList<LoadedDerivedBoard> derivedBoards,
        string boardId,
        string? linkerScript,
        SelectedProject? project,
        IReadOnlyDictionary<string, NuttXConfigSymbol> configSymbols,
        IReadOnlyList<ConfigRequirement> configRequirements,
        IReadOnlyList<string> extraFirmwareSymbols,
        IReadOnlyList<string> activeModules,
        bool hasDeclaredModules,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> selectedModuleRoots,
        IReadOnlyList<SdkAssemblyArtifact> sdkAssemblies,
        IReadOnlyList<ValidationDiagnostic> warnings,
        byte[]? cachedFirmwareFingerprint,
        bool isValidated)
    {
        MainBoard = mainBoard;
        MainPlatform = mainPlatform;
        DerivedBoards = derivedBoards;
        BoardId = boardId;
        LinkerScript = linkerScript;
        Project = project;
        ConfigSymbols = configSymbols;
        ConfigRequirements = configRequirements;
        ExtraFirmwareSymbols = extraFirmwareSymbols;
        ActiveModules = activeModules;
        HasDeclaredModules = hasDeclaredModules;
        SelectedModuleRoots = selectedModuleRoots;
        SdkAssemblies = sdkAssemblies;
        Warnings = warnings;
        CachedFirmwareFingerprint = cachedFirmwareFingerprint;
        this.isValidated = isValidated;
    }

    public static HardwareProfile From(
        BoardDefinition mainBoard,
        IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derivedBoards = null,
        string? boardId = null,
        string? linkerScript = null,
        SelectedProject? project = null,
        string? mainSourceFile = null,
        string? sourceRootDirectory = null,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null,
        IReadOnlyList<SdkAssemblyArtifact>? sdkAssemblies = null)
    {
        ArgumentNullException.ThrowIfNull(mainBoard);

        string effectiveMainSourceFile = ResolveMainSourceFile(mainBoard, mainSourceFile, sourceRootDirectory);
        var ctx = new ValidationContext();
        var mainPlatform = NuttXPlatform.TryCreate(
            mainBoard,
            isDerived: false,
            effectiveMainSourceFile,
            sourceRootDirectory,
            ctx);

        if (mainPlatform is null)
        {
            ctx.ThrowIfErrors();
            throw new InvalidDataException($"{effectiveMainSourceFile}:BoardDefinition OSCFG_TOPOLOGY: Failed to load main board.");
        }

        mainPlatform.Validate(ctx);
        return BuildProfileCore(
            mainBoard,
            mainPlatform,
            effectiveMainSourceFile,
            ctx,
            mainValidatedInCall: true,
            derivedBoards,
            boardId,
            linkerScript,
            project,
            sourceRootDirectory,
            selectedModuleRoots,
            sdkAssemblies);
    }

    internal static HardwareProfile FromValidatedMain(
        BoardDefinition mainBoard,
        NuttXPlatform mainPlatform,
        string? mainSourceFile = null,
        string? sourceRootDirectory = null,
        IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derivedBoards = null,
        string? boardId = null,
        string? linkerScript = null,
        SelectedProject? project = null,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null,
        IReadOnlyList<SdkAssemblyArtifact>? sdkAssemblies = null)
    {
        ArgumentNullException.ThrowIfNull(mainBoard);
        ArgumentNullException.ThrowIfNull(mainPlatform);

        string effectiveMainSourceFile = ResolveMainSourceFile(
            mainBoard,
            string.IsNullOrWhiteSpace(mainSourceFile) ? mainPlatform.SourceFile : mainSourceFile,
            sourceRootDirectory);
        var ctx = new ValidationContext();
        return BuildProfileCore(
            mainBoard,
            mainPlatform,
            effectiveMainSourceFile,
            ctx,
            mainValidatedInCall: false,
            derivedBoards,
            boardId,
            linkerScript,
            project,
            sourceRootDirectory,
            selectedModuleRoots,
            sdkAssemblies);
    }

    private static HardwareProfile BuildProfileCore(
        BoardDefinition mainBoard,
        NuttXPlatform mainPlatform,
        string effectiveMainSourceFile,
        ValidationContext ctx,
        bool mainValidatedInCall,
        IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derivedBoards,
        string? boardId,
        string? linkerScript,
        SelectedProject? project,
        string? sourceRootDirectory,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots,
        IReadOnlyList<SdkAssemblyArtifact>? sdkAssemblies)
    {
        var includedDrivers = new HashSet<DriverRef>(mainPlatform.IncludedDrivers);

        var numericIdents = new Dictionary<string, (ulong Value, CIntKind Kind)>(StringComparer.Ordinal);
        Dictionary<DriverRef, StructSchema?>? driverSchemas = null;
        Dictionary<FamilyRef, StructSchema?>? familySchemas = null;
        Dictionary<string, StructSchema?>? providerSchemas = null;
        using (FamilyDmaValidation.UsePlatformValidationScope(mainPlatform.Chip, mainPlatform.MemoryWindows))
        {
            CValueValidator.ValidateFirmwareSchemaCValues(mainPlatform, effectiveMainSourceFile, numericIdents, ctx);
            CValueValidator.ValidateBoardCValues(
                mainPlatform,
                sourceRootDirectory,
                numericIdents,
                ctx,
                suppressGetterExceptions: mainValidatedInCall);

            bool hasValidMainValueStructures;
            try
            {
                hasValidMainValueStructures =
                    mainPlatform.IncludedDrivers.All(d => d.ConfigSchema is null || CValueValidation.HasValidStructure(d.ConfigSchema)) &&
                    mainPlatform.IncludedFamilies.All(f => f.ConfigSchema is null || CValueValidation.HasValidStructure(f.ConfigSchema)) &&
                    mainPlatform.Providers.All(p => p.ConfigSchema is null || CValueValidation.HasValidStructure(p.ConfigSchema)) &&
                    mainPlatform.Devices.All(d =>
                        CValueValidation.HasValidStructure(d.HwConfig) &&
                        CValueValidation.HasValidStructure(d.FamilyConfig) &&
                        (d.Resources?.All(r => r is null || CValueValidation.HasValidStructure(r.Config)) ?? true));
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                if (!mainValidatedInCall)
                {
                    HardwareDiagnostics.NormalizeDiagnosticException(
                        ex,
                        new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices)),
                        sourceRootDirectory,
                        ctx,
                        "OSCFG_CONFIG_MISSING");
                }
                hasValidMainValueStructures = false;
            }

            if (hasValidMainValueStructures)
            {
                try
                {
                    driverSchemas = SchemaExtractor.BuildFirmwareDriverSchemas(mainPlatform);
                    familySchemas = SchemaExtractor.BuildFirmwareFamilySchemas(mainPlatform);
                    providerSchemas = SchemaExtractor.BuildFirmwareProviderSchemas(mainPlatform);
                }
                catch (InvalidDataException ex)
                {
                    HardwareDiagnostics.NormalizeDiagnosticException(
                        ex,
                        new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices)),
                        sourceRootDirectory,
                        ctx,
                        "OSCFG_CONFIG_MISSING");
                }
            }
        }

        IReadOnlyList<FirmwareAliasSpec>? fwAliases = null;
        try
        {
            fwAliases = AliasCollector.CollectFirmwareAliases(
                mainPlatform,
                new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Aliases)),
                new SourceRef(effectiveMainSourceFile, nameof(FirmwareDecl.OptionalAliases)));
        }
        catch (InvalidDataException ex)
        {
            bool alreadyReportedMainAliasError = mainValidatedInCall && mainPlatform.HasAliasErrors;
            if (!alreadyReportedMainAliasError)
            {
                HardwareDiagnostics.NormalizeDiagnosticException(
                    ex,
                    new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Aliases)),
                    sourceRootDirectory,
                    ctx,
                    "OSCFG_TOPOLOGY");
            }
        }

        var requirements = DeriveRequirements(mainBoard, mainPlatform);
        var requiredSymbols = requirements
            .Where(r => r.Required)
            .Select(r => r.Symbol)
            .ToHashSet(StringComparer.Ordinal);
        bool firmwareRequiresDma = requiredSymbols.Contains("OS_DMA");
        var extraFirmwareSymbols = ExtractExtraFirmwareSymbols(mainPlatform, requiredSymbols);

        using (FamilyDmaValidation.UsePlatformValidationScope(mainPlatform.Chip, mainPlatform.MemoryWindows))
        {
            StorageLayoutBuilder.ValidateBoardDomainBudgetsWithManualWindows(
                mainPlatform,
                ctx,
                sourceRootDirectory,
                effectiveMainSourceFile,
                mainPlatform.Firmware.ManualHeapWindows,
                isOverlay: false,
                firmwareRequiresDmaOverride: firmwareRequiresDma);
        }

        var loadedDerived = new List<LoadedDerivedBoard>();
        var dtbNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase)
        {
            "board",
            SanitizeFileName(mainPlatform.BoardName)
        };

        if (derivedBoards != null)
        {
            foreach (var (dBoard, rawDerivedSource) in derivedBoards)
            {
                string dSource = new SourceRef(rawDerivedSource ?? "derived.cs", nameof(BoardDefinition))
                    .Normalize(sourceRootDirectory).File;

                if (dBoard is null)
                {
                    ctx.Error(new SourceRef(dSource, nameof(BoardDefinition)), "OSCFG_TOPOLOGY",
                        "Derived board instance must not be null.");
                    continue;
                }

                var dType = dBoard.GetType();
                BoardDefinition.ValidateDerivedContract(dType, ctx, new SourceRef(dSource, nameof(BoardDefinition)));

                IChip? preCheckedDerivedChip = null;
                string preCheckedDerivedName = dType.Name;
                try
                {
                    preCheckedDerivedChip = dBoard.Chip;
                    if (!string.IsNullOrWhiteSpace(dBoard.Name))
                        preCheckedDerivedName = dBoard.Name;
                }
                catch
                {
                    // Let NuttXPlatform.TryCreate normalize malformed Chip/Name getter exceptions.
                }

                if (preCheckedDerivedChip is not null &&
                    !string.Equals(preCheckedDerivedChip.Name, mainPlatform.Chip.Name, StringComparison.Ordinal))
                {
                    ctx.Error(new SourceRef(dSource, nameof(BoardDefinition.Chip)),
                        "OSCFG_TOPOLOGY",
                        $"Derived board '{preCheckedDerivedName}' chip '{preCheckedDerivedChip.Name}' does not match main board '{mainPlatform.BoardName}' chip '{mainPlatform.Chip.Name}'.");
                    continue;
                }

                var dPlatform = NuttXPlatform.TryCreate(
                    dBoard,
                    isDerived: true,
                    dSource,
                    sourceRootDirectory,
                    ctx);
                if (dPlatform is null)
                    continue;

                dPlatform.Validate(ctx, firmwareRequiresDma, mainPlatform.Firmware.ManualHeapWindows);

                using (FamilyDmaValidation.UsePlatformValidationScope(dPlatform.Chip, dPlatform.MemoryWindows))
                {
                    StorageLayoutBuilder.ValidateBoardDomainBudgetsWithManualWindows(
                        dPlatform,
                        ctx,
                        sourceRootDirectory,
                        dSource,
                        mainPlatform.Firmware.ManualHeapWindows,
                        isOverlay: false,
                        firmwareRequiresDmaOverride: firmwareRequiresDma);
                    CValueValidator.ValidateBoardCValues(
                        dPlatform,
                        sourceRootDirectory,
                        numericIdents,
                        ctx,
                        suppressGetterExceptions: true);

                    var mainProvidersBySymbol = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
                    foreach (var p in mainPlatform.Providers)
                        mainProvidersBySymbol.TryAdd(p.Symbol, p);
                    var derivedProvidersBySymbol = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
                    foreach (var p in dPlatform.Providers)
                        derivedProvidersBySymbol.TryAdd(p.Symbol, p);

                    foreach (var dev in dPlatform.Devices)
                    {
                        SourceRef devSrc = dPlatform.NormalizeDeviceSource(dev);
                        if (!includedDrivers.Contains(dev.Driver))
                        {
                            ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                $"{dev.Name} requires driver {dev.Driver.ConfigSymbol} ({dev.Driver.Compatible}), which is not included in main board {mainPlatform.BoardName}; add it to Firmware.AlsoSupport.");
                        }
                        else if (driverSchemas != null &&
                                 driverSchemas.TryGetValue(dev.Driver, out var drvSchema) &&
                                 CValueValidation.HasValidStructure(dev.HwConfig))
                        {
                            SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                                drvSchema,
                                dev.HwConfig,
                                dev.Driver.ConfigType.Name,
                                devSrc,
                                $"{dev.Name}.HwConfig",
                                ctx);
                        }

                        if (familySchemas != null &&
                            familySchemas.TryGetValue(dev.Family, out var famSchema) &&
                            CValueValidation.HasValidStructure(dev.FamilyConfig))
                        {
                            SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                                famSchema,
                                dev.FamilyConfig,
                                dev.Family.FamilyConfigType.Name,
                                devSrc,
                                $"{dev.Name}.FamilyConfig",
                                ctx);
                        }

                        if (dev.Resources is not null)
                        {
                            int resIdx = 0;
                            foreach (var res in dev.Resources)
                            {
                                if (res is null || res.Provider is null || string.IsNullOrWhiteSpace(res.Provider.Symbol))
                                {
                                    resIdx++;
                                    continue;
                                }
                                if (providerSchemas != null)
                                {
                                    if (mainProvidersBySymbol.TryGetValue(res.Provider.Symbol, out var mainProv))
                                    {
                                        if (ReferenceEquals(mainProv, res.Provider) &&
                                            providerSchemas.TryGetValue(mainProv.Symbol, out var provSchema) &&
                                            CValueValidation.HasValidStructure(res.Config))
                                        {
                                            SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                                                provSchema,
                                                res.Config,
                                                mainProv.ConfigType.Name,
                                                devSrc,
                                                $"{dev.Name}.Resources[{resIdx}]({mainProv.Symbol})",
                                                ctx);
                                        }
                                    }
                                    else if (derivedProvidersBySymbol.TryGetValue(res.Provider.Symbol, out var dProv) &&
                                             ReferenceEquals(dProv, res.Provider))
                                    {
                                        ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                            $"{dev.Name}.Resources[{resIdx}] references provider '{res.Provider.Symbol}', which is not included in main board {mainPlatform.BoardName} firmware.");
                                    }
                                }
                                resIdx++;
                            }
                        }

                        if (!firmwareRequiresDma && DeviceUsesDma(dev))
                        {
                            ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                $"{dev.Name} requires OS_DMA, which is not compiled into main board {mainPlatform.BoardName} firmware; add DMA support to Firmware.AlsoSupport or enable DMA on a main-board device.");
                        }

                        if (dev is IExtraConfigNode dExtra && dExtra.ExtraConfigSymbols is not null)
                        {
                            foreach (var extraSym in dExtra.ExtraConfigSymbols)
                            {
                                if (string.IsNullOrWhiteSpace(extraSym) || extraSym == "OS_DMA")
                                    continue;
                                if (!requiredSymbols.Contains(extraSym))
                                {
                                    ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                        $"{dev.Name} requires {extraSym}, which is not compiled into main board {mainPlatform.BoardName} firmware; add it via Firmware.AlsoSupport.");
                                }
                            }
                        }
                    }
                }

                var dDevicesByName = BuildSafeDeviceMap(dPlatform.Devices);
                var dAliasSrc = new SourceRef(dSource, nameof(BoardDefinition.Aliases));

                if (fwAliases is not null)
                {
                    var allowedDerivedAliases = new HashSet<string>(StringComparer.Ordinal);
                    foreach (var spec in fwAliases)
                    {
                        allowedDerivedAliases.Add(spec.AliasName);
                        bool hasDerived = dPlatform.Aliases.TryGetValue(spec.AliasName, out var dTarget);
                        if (!spec.Optional && !hasDerived)
                        {
                            ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                                $"Derived board '{dPlatform.BoardName}' is missing required alias '{spec.AliasName}' defined by main board '{mainPlatform.BoardName}'.");
                            continue;
                        }
                        if (hasDerived && dDevicesByName.TryGetValue(dTarget!, out var dDev))
                        {
                            string kind = spec.Optional ? "optional alias" : "alias";
                            if (dDev.Family != spec.Family)
                            {
                                ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                                    $"Derived board '{dPlatform.BoardName}' {kind} '{spec.AliasName}' maps to '{dTarget}' ({dDev.Family.Name}), expected family '{spec.Family.Name}'.");
                            }
                            else if (NoneFamily.IsNoneFamily(spec.Family) &&
                                     !string.IsNullOrWhiteSpace(spec.Compatible) &&
                                     !string.Equals(dDev.Driver.Compatible, spec.Compatible, StringComparison.Ordinal))
                            {
                                ctx.Error(dAliasSrc, "OSCFG_ALIAS",
                                    $"Derived board '{dPlatform.BoardName}' {kind} '{spec.AliasName}' maps to '{dTarget}' (compatible '{dDev.Driver.Compatible}'), expected compatible '{spec.Compatible}'.");
                            }
                        }
                    }

                    foreach (var dAlias in dPlatform.Aliases.Pairs
                                 .Where(static kv => !string.IsNullOrWhiteSpace(kv.Key))
                                 .Select(static kv => kv.Key)
                                 .Distinct(StringComparer.Ordinal)
                                 .OrderBy(static k => k, StringComparer.Ordinal))
                    {
                        if (!allowedDerivedAliases.Contains(dAlias))
                        {
                            ctx.Error(dAliasSrc, "OSCFG_CONFIG_MISSING",
                                $"Derived board '{dPlatform.BoardName}' declares extra alias '{dAlias}' that is not present in main board Aliases or Firmware.OptionalAliases.");
                        }
                    }
                }

                string dtbStem = SanitizeFileName(dPlatform.BoardName);
                if (!dtbNames.Add(dtbStem))
                {
                    ctx.Error(new SourceRef(dSource, nameof(BoardDefinition.Name)),
                        "OSCFG_TOPOLOGY",
                        $"Derived board DTB filename '{dtbStem}.dtb' collides with another board.");
                }

                dPlatform.IsValidated = true;
                loadedDerived.Add(new LoadedDerivedBoard(dBoard, dPlatform, dSource));
            }
        }

        {
            SourceRef fwObjSrc = mainPlatform.NormalizeSource(
                mainPlatform.Clock.Source ?? new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Clock)));
            try
            {
                var fwObjects = mainPlatform.Chip.BuildFirmwareObjects(mainPlatform, mainPlatform.Devices);
                var validDevices = new HashSet<IDeviceNode>(mainPlatform.Devices, ReferenceEqualityComparer.Instance);
                var validProviders = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
                foreach (var p in mainPlatform.Providers)
                    validProviders.TryAdd(p.Symbol, p);

                var seenFwObjSyms = new HashSet<string>(StringComparer.Ordinal);
                foreach (var obj in fwObjects)
                {
                    if (obj is null || obj.Value is null || !CValueValidation.IsValidIdentifier(obj.Symbol))
                    {
                        ctx.Error(fwObjSrc, "OSCFG_CONFIG_MISSING",
                            $"Invalid firmware C object symbol '{obj?.Symbol ?? "<null>"}'.");
                        continue;
                    }
                    if (!seenFwObjSyms.Add(obj.Symbol))
                    {
                        ctx.Error(fwObjSrc, "OSCFG_CONFIG_MISSING",
                            $"Duplicate firmware C object symbol '{obj.Symbol}'.");
                    }
                    CValueValidator.ValidateCValue(
                        obj.Value,
                        fwObjSrc,
                        obj.Symbol,
                        validDevices,
                        validProviders,
                        validStorage: null,
                        numericIdents,
                        ctx);
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                HardwareDiagnostics.NormalizeDiagnosticException(ex, fwObjSrc, sourceRootDirectory, ctx, "OSCFG_CLOCK_CONFLICT");
            }

            foreach (var derived in loadedDerived)
            {
                var dClockCtx = new ValidationContext();
                SourceRef dClockSrc = new SourceRef(derived.SourceFile, nameof(BoardDefinition.Devices));
                try
                {
                    mainPlatform.Chip.ValidateDerivedDevices(mainPlatform, derived.Platform.Devices, dClockCtx);
                }
                catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
                {
                    HardwareDiagnostics.NormalizeDiagnosticException(ex, dClockSrc, sourceRootDirectory, dClockCtx, "OSCFG_CLOCK_CONFLICT");
                }
                HardwareDiagnostics.ForwardNormalizedDiagnostics(dClockCtx, ctx, sourceRootDirectory, "OSCFG_CLOCK_CONFLICT");
            }
        }

        byte[]? computedFirmwareFp = null;
        if (!ctx.HasErrors && mainPlatform.Firmware.Dtb.Size > 0)
        {
            computedFirmwareFp = FirmwareFingerprintEmitter.ComputeBytes(
                mainPlatform, firmwareRequiresDma, extraFirmwareSymbols);
            byte[] mainClockHash = ClockHash.Compute(mainPlatform);
            ValidateDtbBudget(mainPlatform, mainPlatform.Firmware.Dtb, computedFirmwareFp, mainClockHash, effectiveMainSourceFile, sourceRootDirectory, ctx);
            foreach (var derived in loadedDerived)
                ValidateDtbBudget(derived.Platform, mainPlatform.Firmware.Dtb, computedFirmwareFp, mainClockHash, derived.SourceFile, sourceRootDirectory, ctx);
        }

        ctx.ThrowIfErrors();

        mainPlatform.IsValidated = true;

        var symbols = BuildConfigSymbols(mainBoard, mainPlatform)
            .ToDictionary(s => s.Name, s => s, StringComparer.Ordinal);
        if (symbols.Count == 0)
        {
            ctx.Error(new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Chip)),
                "OSCFG_CONFIG_MISSING",
                $"Platform hardware for {mainPlatform.BoardName} has no derived ConfigSymbols.");
            ctx.ThrowIfErrors();
        }

        var activeModules = BoardTreeLoader.CollectActiveModuleIds(
            mainBoard,
            loadedDerived.Select(static d => d.Board));
        bool hasDeclaredModules =
            (mainBoard.GetDeclaredModules()?.Count ?? 0) > 0 ||
            loadedDerived.Any(static d => (d.Board.GetDeclaredModules()?.Count ?? 0) > 0);

        return new HardwareProfile(
            mainBoard,
            mainPlatform,
            loadedDerived.OrderBy(d => d.Platform.BoardName, StringComparer.Ordinal).ToArray(),
            string.IsNullOrWhiteSpace(boardId) ? mainPlatform.BoardName : boardId,
            linkerScript,
            project,
            symbols,
            requirements,
            extraFirmwareSymbols,
            activeModules,
            hasDeclaredModules,
            selectedModuleRoots ?? [],
            sdkAssemblies ?? [],
            ctx.Warnings,
            computedFirmwareFp,
            isValidated: true);
    }

    private static IReadOnlyList<string> ExtractExtraFirmwareSymbols(
        IPlatform mainPlatform,
        IReadOnlySet<string> requiredSymbols)
    {
        var baseSymbols = new HashSet<string>(StringComparer.Ordinal)
        {
            "TYPED_DRIVER_FRAMEWORK",
            "OS_DMA"
        };
        foreach (var fam in mainPlatform.IncludedFamilies)
            baseSymbols.Add(fam.ConfigSymbol);
        foreach (var drv in mainPlatform.IncludedDrivers)
            baseSymbols.Add(drv.ConfigSymbol);

        return requiredSymbols
            .Where(s => !string.IsNullOrWhiteSpace(s) && !baseSymbols.Contains(s))
            .OrderBy(s => s, StringComparer.Ordinal)
            .ToArray();
    }

    public void Validate()
    {
        if (!isValidated)
            throw new InvalidOperationException("HardwareProfile was not validated.");
    }

    public string[] RequirementSources(string key) =>
        ConfigRequirements.FirstOrDefault(r => r.Symbol == key && r.Required)?.Sources ?? [];

    public string Fingerprint()
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        static void AppendText(IncrementalHash h, string text)
        {
            h.AppendData(Encoding.UTF8.GetBytes(text));
            h.AppendData([0]);
        }

        static void AppendInt32LE(IncrementalHash h, int value)
        {
            Span<byte> buf = stackalloc byte[4];
            BinaryPrimitives.WriteInt32LittleEndian(buf, value);
            h.AppendData(buf);
        }

        AppendText(sha, "CSConfig.HardwareProfile.v5");
        AppendText(sha, BoardId);
        AppendText(sha, LinkerScript ?? "");
        AppendText(sha, MainBoard.Firmware.Dtb.Address.ToString("X", CultureInfo.InvariantCulture));
        AppendText(sha, MainBoard.Firmware.Dtb.Size.ToString("X", CultureInfo.InvariantCulture));

        byte[] firmwareFp = FirmwareFingerprintEmitter.ComputeBytes(this);
        byte[] mainClockHash = ClockHash.Compute(MainPlatform);
        byte[] mainDtb = NuttXDtbEmitter.EmitDtb(MainPlatform, firmwareFp, mainClockHash);
        AppendInt32LE(sha, mainDtb.Length);
        sha.AppendData(mainDtb);

        foreach (var (k, v) in MainPlatform.Chip.Identity.OrderBy(kv => kv.Key, StringComparer.Ordinal))
        {
            AppendText(sha, k);
            AppendText(sha, v);
        }

        foreach (var sup in MainBoard.Firmware.AlsoSupport)
        {
            AppendText(sha, $"sup:{sup.Driver.Symbol}:{sup.Driver.Compatible}");
            if (sup.ExtraConfigSymbols is not null)
            {
                foreach (string extra in sup.ExtraConfigSymbols.OrderBy(s => s, StringComparer.Ordinal))
                    AppendText(sha, $"sup-extra:{extra}");
            }
            if (sup.RequestedTransports is not null)
            {
                foreach (var mode in sup.RequestedTransports.OrderBy(m => (int)m))
                    AppendText(sha, $"sup-transport:{(int)mode}");
            }
        }

        foreach (var optSpec in AliasCollector.CollectFirmwareAliases(MainPlatform).Where(static a => a.Optional))
        {
            AppendText(sha, $"opt-alias:{optSpec.AliasName}:{optSpec.Family.Name}");
        }

        foreach (var sym in ConfigSymbols.Values.OrderBy(s => s.Name, StringComparer.Ordinal))
        {
            AppendText(sha, $"sym:{sym.Name}:{sym.Type}:{sym.Value}");
        }

        foreach (var req in ConfigRequirements)
        {
            AppendText(sha, $"req:{req.Symbol}:{req.DefaultValue}:{req.Required}");
        }

        AppendText(sha, $"has-declared-modules:{HasDeclaredModules}");
        foreach (string modId in ActiveModules)
        {
            AppendText(sha, $"active-mod:{modId}");
        }

        foreach (var derived in DerivedBoards)
        {
            AppendText(sha, $"derived:{derived.Platform.BoardName}:{derived.SourceFile}");
            byte[] dDtb = NuttXDtbEmitter.EmitDtb(derived.Platform, firmwareFp, mainClockHash);
            AppendInt32LE(sha, dDtb.Length);
            sha.AppendData(dDtb);
        }

        return Convert.ToHexStringLower(sha.GetHashAndReset());
    }

    internal static string SanitizeFileName(string? name)
    {
        if (string.IsNullOrEmpty(name))
            return "derived";
        var sb = new StringBuilder(name.Length);
        foreach (char c in name)
        {
            sb.Append(char.IsAsciiLetterOrDigit(c) || c is '-' or '_' ? c : '_');
        }
        return sb.Length > 0 ? sb.ToString() : "derived";
    }

    private string IdentityValue(string key, string fallback = "") =>
        MainPlatform.Chip.Identity.TryGetValue(key, out var value) ? value : fallback;

    private static Dictionary<string, IDeviceNode> BuildSafeDeviceMap(IReadOnlyList<IDeviceNode> devices)
    {
        var map = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in devices)
            map.TryAdd(d.Name, d);
        return map;
    }

    private static string ResolveMainSourceFile(BoardDefinition mainBoard, string? mainSourceFile, string? sourceRootDirectory)
    {
        if (!string.IsNullOrWhiteSpace(mainSourceFile))
        {
            return new SourceRef(mainSourceFile, nameof(BoardDefinition))
                .Normalize(sourceRootDirectory).File;
        }

        try
        {
            if (mainBoard.Firmware.Dtb.Source is { File.Length: > 0 } dtbSrc)
                return dtbSrc.Normalize(sourceRootDirectory).File;
        }
        catch { }

        try
        {
            if (mainBoard.Clock.Source is { File.Length: > 0 } clkSrc)
                return clkSrc.Normalize(sourceRootDirectory).File;
        }
        catch { }

        try
        {
            var firstDev = mainBoard.GetDeclaredDevices()?.FirstOrDefault();
            if (firstDev?.Source is { File.Length: > 0 } devSrc)
                return devSrc.Normalize(sourceRootDirectory).File;
        }
        catch { }

        return "board.cs";
    }

    private static void ValidateDtbBudget(
        IPlatform platform,
        DtbPartition partition,
        ReadOnlySpan<byte> firmwareFingerprint,
        ReadOnlySpan<byte> clockHash,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        try
        {
            using var _ = FamilyDmaValidation.UsePlatformValidationScope(platform.Chip, platform.MemoryWindows);
            byte[] dtb = PlatformDtbWriter.Write(platform, firmwareFingerprint, clockHash);
            if ((ulong)dtb.Length > partition.Size)
            {
                SourceRef dtbSrc = (platform.IsDerived
                        ? new SourceRef(sourceFile, nameof(BoardDefinition.Devices))
                        : partition.Source ?? new SourceRef(sourceFile, nameof(FirmwareDecl.Dtb)))
                    .Normalize(sourceRootDirectory);
                ctx.Error(dtbSrc,
                    "OSCFG_CONFIG_MISSING",
                    $"DTB for '{platform.BoardName}' ({dtb.Length} bytes) exceeds Firmware.Dtb partition size ({partition.Size} bytes).");
            }
        }
        catch (InvalidDataException ex)
        {
            HardwareDiagnostics.NormalizeDiagnosticException(
                ex,
                new SourceRef(sourceFile, nameof(BoardDefinition)),
                sourceRootDirectory,
                ctx,
                "OSCFG_CONFIG_MISSING");
        }
    }

    private static IReadOnlyList<NuttXConfigSymbol> BuildConfigSymbols(BoardDefinition board, IPlatform platform)
    {
        List<NuttXConfigSymbol> list;
        if (board.Chip is INuttXChipSymbols chipSymbols)
        {
            list = new List<NuttXConfigSymbol>(chipSymbols.GetConfigSymbols(board));
        }
        else
        {
            string arch = platform.Chip.Architecture;
            string archSym = platform.Chip.ArchConfigSymbol;
            string boardSym = "ARCH_BOARD_" + platform.BoardName.ToUpperInvariant().Replace('-', '_');
            uint cpuHz = (uint)Math.Min(uint.MaxValue, platform.Clock.SystemClockHz);
            uint cpuKhz = Math.Max(1u, cpuHz / 1000u);
            uint loopsPerMsec = Math.Max(1u, cpuHz / 110_000u);

            list =
            [
                new("ARCH", NuttXSymbolType.String, arch, "board.cs"),
                new(archSym, NuttXSymbolType.Bool, "y", "board.cs"),
                new("ARCH_BOARD", NuttXSymbolType.String, platform.BoardName, "board.cs"),
                new(boardSym, NuttXSymbolType.Bool, "y", "board.cs"),
                new("ARCH_CPUINFO_FREQ_KHZ", NuttXSymbolType.Int, cpuKhz.ToString(CultureInfo.InvariantCulture), "board.cs"),
                new("BOARD_LOOPSPERMSEC", NuttXSymbolType.Int, loopsPerMsec.ToString(CultureInfo.InvariantCulture), "board.cs"),
            ];

            if (platform.Chip.Identity.TryGetValue("arch_family", out var archFam) && archFam.Length > 0)
                list.Add(new("ARCH_FAMILY", NuttXSymbolType.String, archFam, "board.cs"));
            if (platform.Chip.Identity.TryGetValue("chip_id", out var chipId) && chipId.Length > 0)
                list.Add(new("ARCH_CHIP", NuttXSymbolType.String, chipId, "board.cs"));
            if (platform.Chip.Identity.TryGetValue("nuttx_part", out var nuttxPart) && nuttxPart.Length > 0)
                list.Add(new("ARCH_CHIP_" + nuttxPart, NuttXSymbolType.Bool, "y", "board.cs"));
            if (platform.Chip.Identity.TryGetValue("flash_base", out var flashBase) &&
                platform.Chip.Identity.TryGetValue("flash_bytes", out var flashBytes))
            {
                list.Add(new("FLASH_START", NuttXSymbolType.Hex, flashBase, "board.cs"));
                list.Add(new("FLASH_SIZE", NuttXSymbolType.Int, flashBytes, "board.cs"));
            }
            if (platform.Chip.Identity.TryGetValue("ram_base", out var ramBase) &&
                platform.Chip.Identity.TryGetValue("ram_bytes", out var ramBytes))
            {
                list.Add(new("RAM_START", NuttXSymbolType.Hex, ramBase, "board.cs"));
                list.Add(new("RAM_SIZE", NuttXSymbolType.Int, ramBytes, "board.cs"));
            }
        }

        if (!list.Any(s => string.Equals(s.Name, "OS_DCACHE_LINE_BYTES", StringComparison.Ordinal)))
        {
            uint dcacheLineBytes = ChipCacheGeometry.ResolveDcacheLineBytes(platform.Chip, platform.MemoryWindows);
            list.Add(new("OS_DCACHE_LINE_BYTES", NuttXSymbolType.Int, dcacheLineBytes.ToString(CultureInfo.InvariantCulture), "board.cs"));
        }

        return list;
    }

    internal static bool DeviceUsesDma(IDeviceNode d) =>
        d is IDmaTransportNode { UsesDmaTransport: true } ||
        (d is IExtraConfigNode extra && extra.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true) ||
        d.Resources?.Any(r => r?.Provider?.Kind == ResourceKind.Dma) == true;

    internal static bool PlatformRequiresDma(IPlatform platform)
    {
        ArgumentNullException.ThrowIfNull(platform);
        foreach (var d in platform.Devices)
        {
            try
            {
                if (DeviceUsesDma(d))
                    return true;
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                // Malformed device diagnostics are emitted by BoardPlatform / ValidateBoardCValues.
            }
        }

        var alsoSupport = platform.Firmware?.AlsoSupport;
        if (alsoSupport is not null)
        {
            foreach (var sup in alsoSupport)
            {
                if (sup is null)
                    continue;
                if (sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true ||
                    sup.RequestedTransports?.Contains(TransportMode.Dma) == true)
                {
                    return true;
                }
            }
        }

        return false;
    }

    internal static List<ConfigRequirement> DeriveRequirements(BoardDefinition mainBoard, IPlatform mainPlatform)
    {
        var order = new List<string>();
        var merged = new Dictionary<string, (bool DefaultValue, bool Required, List<string> Sources)>(StringComparer.Ordinal);

        void Add(string symbol, bool defaultValue, bool required, string source)
        {
            if (string.IsNullOrWhiteSpace(symbol))
                return;
            if (!merged.TryGetValue(symbol, out var entry))
            {
                order.Add(symbol);
                entry = (false, false, []);
            }
            if (!string.IsNullOrWhiteSpace(source) && !entry.Sources.Contains(source, StringComparer.Ordinal))
                entry.Sources.Add(source);
            merged[symbol] = (entry.DefaultValue || defaultValue, entry.Required || required, entry.Sources);
        }

        Add("TYPED_DRIVER_FRAMEWORK", defaultValue: true, required: true, $"{mainPlatform.Source?.File ?? "board.cs"}:BoardDefinition");

        var dmaSources = new List<string>();
        foreach (var d in mainPlatform.Devices)
        {
            SourceRef src = d.Source ?? new SourceRef(mainPlatform.Source?.File ?? "board.cs", d.Name);
            string devSrc = $"{src.File}:{src.Member} ({d.Name})";
            Add(d.Family.ConfigSymbol, defaultValue: true, required: true, devSrc);
            Add(d.Driver.ConfigSymbol, defaultValue: true, required: true, devSrc);
            if (d is IExtraConfigNode extraNode && extraNode.ExtraConfigSymbols is not null)
            {
                foreach (var extra in extraNode.ExtraConfigSymbols)
                {
                    if (extra == "OS_DMA")
                        continue;
                    Add(extra, defaultValue: true, required: true, devSrc);
                }
            }
            if (DeviceUsesDma(d))
                dmaSources.Add($"{devSrc} DMA");
        }

        var alsoSupport = mainPlatform.Firmware?.AlsoSupport;
        if (alsoSupport is not null)
        {
            for (int i = 0; i < alsoSupport.Count; i++)
            {
                var sup = alsoSupport[i];
                string supSrc = $"board.cs: Firmware.AlsoSupport[{i}] ({sup.Driver.ConfigSymbol})";
                Add(sup.Driver.Family.ConfigSymbol, defaultValue: true, required: true, supSrc);
                Add(sup.Driver.ConfigSymbol, defaultValue: true, required: true, supSrc);
                if (sup.ExtraConfigSymbols != null)
                {
                    foreach (var extra in sup.ExtraConfigSymbols)
                    {
                        if (extra == "OS_DMA")
                            dmaSources.Add(supSrc);
                        else
                            Add(extra, defaultValue: true, required: true, supSrc);
                    }
                }
                if (sup.RequestedTransports?.Contains(TransportMode.Dma) == true)
                    dmaSources.Add(supSrc);
            }
        }

        if (dmaSources.Count > 0)
        {
            foreach (var src in dmaSources)
                Add("OS_DMA", defaultValue: true, required: true, src);
        }

        return order.Select(symbol =>
        {
            var (defaultValue, required, sources) = merged[symbol];
            return new ConfigRequirement(symbol, defaultValue, required, sources.ToArray());
        }).ToList();
    }
}
