using System.Buffers.Binary;
using System.Globalization;
using System.Numerics;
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
    private static readonly IReadOnlyDictionary<string, uint> EmptyCapacity =
        new Dictionary<string, uint>(StringComparer.Ordinal);
    private readonly bool isValidated;

    public BoardDefinition MainBoard { get; }
    public IPlatform MainPlatform { get; }
    public IReadOnlyList<LoadedDerivedBoard> DerivedBoards { get; }
    public IReadOnlyDictionary<string, IReadOnlyDictionary<string, uint>> FamilyCapacities { get; }
    public IReadOnlyDictionary<string, uint> DriverCapacities { get; }
    public string BoardId { get; }
    public string? LinkerScript { get; }
    public SelectedProject? Project { get; }
    public IReadOnlyDictionary<string, NuttXConfigSymbol> ConfigSymbols { get; }
    public IReadOnlyList<ConfigRequirement> ConfigRequirements { get; }
    internal IReadOnlyList<string> ExtraFirmwareSymbols { get; }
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

    public IReadOnlyDictionary<string, uint> GetFamilyCapacity(FamilyRef family)
    {
        ArgumentNullException.ThrowIfNull(family);
        return GetFamilyCapacity(family.Name);
    }

    public IReadOnlyDictionary<string, uint> GetFamilyCapacity(string familyName) =>
        !string.IsNullOrWhiteSpace(familyName) && FamilyCapacities.TryGetValue(familyName, out var cap)
            ? cap
            : EmptyCapacity;

    private HardwareProfile(
        BoardDefinition mainBoard,
        IPlatform mainPlatform,
        IReadOnlyList<LoadedDerivedBoard> derivedBoards,
        IReadOnlyDictionary<string, IReadOnlyDictionary<string, uint>> familyCapacities,
        IReadOnlyDictionary<string, uint> driverCapacities,
        string boardId,
        string? linkerScript,
        SelectedProject? project,
        IReadOnlyDictionary<string, NuttXConfigSymbol> configSymbols,
        IReadOnlyList<ConfigRequirement> configRequirements,
        IReadOnlyList<string> extraFirmwareSymbols,
        IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> selectedModuleRoots,
        IReadOnlyList<SdkAssemblyArtifact> sdkAssemblies,
        IReadOnlyList<ValidationDiagnostic> warnings,
        byte[]? cachedFirmwareFingerprint,
        bool isValidated)
    {
        MainBoard = mainBoard;
        MainPlatform = mainPlatform;
        DerivedBoards = derivedBoards;
        FamilyCapacities = familyCapacities;
        DriverCapacities = driverCapacities;
        BoardId = boardId;
        LinkerScript = linkerScript;
        Project = project;
        ConfigSymbols = configSymbols;
        ConfigRequirements = configRequirements;
        ExtraFirmwareSymbols = extraFirmwareSymbols;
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
        uint dcacheLineBytes = ChipCacheGeometry.ResolveDcacheLineBytes(mainPlatform.Chip, mainPlatform.MemoryWindows);
        var familyCapacities = new Dictionary<string, IReadOnlyDictionary<string, uint>>(StringComparer.OrdinalIgnoreCase);
        var defaultCapSrc = new SourceRef(effectiveMainSourceFile, nameof(FirmwareDecl.Capacity));
        var mainDevicesSrc = new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices));
        using (FamilyDmaValidation.UsePlatformValidationScope(mainPlatform.Chip, mainPlatform.MemoryWindows))
        {
            foreach (var pkg in NuttXFamilyRegistry.All)
            {
                var mergedCap = pkg.MergeCapacity(
                    mainPlatform.Devices,
                    mainPlatform.Firmware.AlsoSupport,
                    mainPlatform.Firmware.Capacity,
                    ctx,
                    defaultCapSrc,
                    dcacheLineBytes);
                familyCapacities[pkg.Family.Name] = mergedCap;
                pkg.CheckSubset(mainPlatform.Devices, mergedCap, ctx, mainDevicesSrc, dcacheLineBytes);
            }
        }

        foreach (var cap in mainPlatform.Firmware.Capacity)
        {
            if (!NuttXFamilyRegistry.TryGetPackage(cap.Family, out _))
            {
                var capSrc = cap.Source is { } cs
                    ? mainPlatform.NormalizeSource(cs)
                    : defaultCapSrc;
                ctx.Error(capSrc, "OSCFG_TOPOLOGY",
                    $"Firmware.Capacity references unsupported or unpackaged family '{cap.Family.Name}'.");
            }
        }

        var includedDrivers = new HashSet<DriverRef>(mainPlatform.IncludedDrivers);
        var mainCountByDriver = new Dictionary<string, uint>(StringComparer.Ordinal);
        foreach (var dev in mainPlatform.Devices)
            mainCountByDriver[dev.Driver.Symbol] = mainCountByDriver.GetValueOrDefault(dev.Driver.Symbol, 0u) + 1u;

        var baseCountByDriver64 = new Dictionary<string, ulong>(StringComparer.Ordinal);
        var minFamilyDevsByFamily64 = new Dictionary<string, ulong>(StringComparer.OrdinalIgnoreCase);
        foreach (var drv in mainPlatform.IncludedDrivers)
        {
            ulong baseCount64 = mainCountByDriver.GetValueOrDefault(drv.Symbol, 0u);
            foreach (var sup in mainPlatform.Firmware.AlsoSupport)
            {
                if (string.Equals(sup.Driver.Symbol, drv.Symbol, StringComparison.Ordinal))
                    baseCount64 += sup.MaxDevices;
            }
            baseCountByDriver64[drv.Symbol] = baseCount64;

            if (NuttXFamilyRegistry.TryGetPackage(drv.Family, out var pkg))
            {
                minFamilyDevsByFamily64[pkg.Family.Name] =
                    minFamilyDevsByFamily64.GetValueOrDefault(pkg.Family.Name, 0UL) + baseCount64;
            }
        }

        var driverCapacities = new Dictionary<string, uint>(StringComparer.Ordinal);
        foreach (var drv in mainPlatform.IncludedDrivers)
        {
            ulong baseCount64 = baseCountByDriver64.GetValueOrDefault(drv.Symbol, 0UL);
            if (NuttXFamilyRegistry.TryGetPackage(drv.Family, out var pkg))
            {
                ulong famDevs64 = familyCapacities[pkg.Family.Name].GetValueOrDefault("devices", 0u);
                ulong minFamDevs64 = minFamilyDevsByFamily64.GetValueOrDefault(pkg.Family.Name, 0UL);
                ulong extraHeadroom64 = famDevs64 > minFamDevs64 ? (famDevs64 - minFamDevs64) : 0UL;
                uint drvCap = (uint)Math.Min(baseCount64 + extraHeadroom64, uint.MaxValue);
                if (drvCap > 0u)
                    driverCapacities[drv.Symbol] = drvCap;
            }
            else
            {
                driverCapacities[drv.Symbol] = (uint)Math.Min(baseCount64, uint.MaxValue);
            }
        }

        var defaultDrvCapSrc = new SourceRef(effectiveMainSourceFile, nameof(FirmwareDecl.DriverCapacity));
        var seenDrvCapSymbols = new HashSet<string>(StringComparer.Ordinal);
        foreach (var dcap in mainPlatform.Firmware.DriverCapacity)
        {
            var dcapSrc = dcap.Source is { } ds
                ? mainPlatform.NormalizeSource(ds)
                : defaultDrvCapSrc;
            if (!seenDrvCapSymbols.Add(dcap.Driver.Symbol))
            {
                ctx.Error(dcapSrc, "OSCFG_TOPOLOGY",
                    $"Duplicate Firmware.DriverCapacity entry for driver '{dcap.Driver.Symbol}'.");
                continue;
            }
            if (NuttXFamilyRegistry.TryGetPackage(dcap.Driver.Family, out _))
            {
                ctx.Error(dcapSrc, "OSCFG_TOPOLOGY",
                    $"Firmware.DriverCapacity only governs unpackaged (OS_FAMILY_NONE) drivers; driver '{dcap.Driver.Symbol}' belongs to packaged family '{dcap.Driver.Family.Name}', use Firmware.Capacity instead.");
                continue;
            }
            if (dcap.MaxDevices <= 0)
            {
                ctx.Error(dcapSrc, "OSCFG_CONFIG_MISSING",
                    $"Firmware.DriverCapacity MaxDevices ({dcap.MaxDevices}) for driver '{dcap.Driver.Symbol}' must be greater than 0.");
                continue;
            }
            if (!includedDrivers.Contains(dcap.Driver))
            {
                ctx.Error(dcapSrc, "OSCFG_CONFIG_MISSING",
                    $"Firmware.DriverCapacity references driver '{dcap.Driver.Symbol}' ({dcap.Driver.Compatible}), which is not included in main board '{mainPlatform.BoardName}'; add a device using it or include it in Firmware.AlsoSupport.");
                continue;
            }
            uint mainUsed = mainCountByDriver.GetValueOrDefault(dcap.Driver.Symbol, 0u);
            if ((uint)dcap.MaxDevices < mainUsed)
            {
                ctx.Error(dcapSrc, "OSCFG_CONFIG_MISSING",
                    $"Firmware.DriverCapacity MaxDevices ({dcap.MaxDevices}) for driver '{dcap.Driver.Symbol}' cannot be less than main board instance count ({mainUsed}).");
                continue;
            }
            uint cur = driverCapacities.GetValueOrDefault(dcap.Driver.Symbol, mainUsed);
            driverCapacities[dcap.Driver.Symbol] = Math.Max(cur, (uint)dcap.MaxDevices);
        }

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

        FirmwareStorageLayout storageLayout;
        uint fwDeviceCapacity;
        uint fwResourceCapacity;
        uint fwConfigArenaBytes;
        using (FamilyDmaValidation.UsePlatformValidationScope(mainPlatform.Chip, mainPlatform.MemoryWindows))
        {
            StorageLayoutBuilder.ValidateBoardDomainBudgets(
                mainPlatform,
                ctx,
                sourceRootDirectory,
                effectiveMainSourceFile);

            IReadOnlyDictionary<string, uint> GetCap(FamilyRef fam) =>
                familyCapacities.TryGetValue(fam.Name, out var cap) ? cap : EmptyCapacity;

            storageLayout = StorageLayoutBuilder.BuildFirmwareStorageLayout(
                mainPlatform,
                GetCap);
            fwDeviceCapacity = ArenaBudgetEstimator.ComputeFirmwareDeviceCapacity(
                mainPlatform,
                GetCap);
            fwResourceCapacity = ArenaBudgetEstimator.ComputeFirmwareResourceCapacity(
                mainPlatform,
                fwDeviceCapacity);
            fwConfigArenaBytes = ArenaBudgetEstimator.ComputeFirmwareConfigArenaBytes(
                mainPlatform,
                fwDeviceCapacity,
                fwResourceCapacity,
                GetCap);

            ValidatePlatformFitsFirmwarePools(
                mainPlatform,
                fwDeviceCapacity,
                fwResourceCapacity,
                fwConfigArenaBytes,
                new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices)),
                ctx);
            ValidateStorageSliceAllocation(
                mainPlatform,
                mainPlatform,
                storageLayout.GlobalStoragePools,
                ctx);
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

                dPlatform.Validate(ctx);

                var dDevicesSrc = new SourceRef(dSource, nameof(BoardDefinition.Devices));
                using (FamilyDmaValidation.UsePlatformValidationScope(dPlatform.Chip, dPlatform.MemoryWindows))
                {
                    foreach (var pkg in NuttXFamilyRegistry.All)
                    {
                        pkg.CheckSubset(
                            dPlatform.Devices,
                            familyCapacities[pkg.Family.Name],
                            ctx,
                            dDevicesSrc,
                            dcacheLineBytes);
                    }
                    {
                        var derivedDriverCounts = new Dictionary<string, (uint Count, string? PackagedFamily)>(StringComparer.Ordinal);
                        foreach (var dev in dPlatform.Devices)
                        {
                            string? pkgFam = NuttXFamilyRegistry.TryGetPackage(dev.Family, out var pkg) ? pkg.Family.Name : null;
                            uint nextCount = derivedDriverCounts.TryGetValue(dev.Driver.Symbol, out var prev) ? prev.Count + 1u : 1u;
                            derivedDriverCounts[dev.Driver.Symbol] = (nextCount, pkgFam);
                        }

                        foreach (var (drvSym, info) in derivedDriverCounts.OrderBy(kv => kv.Key, StringComparer.Ordinal))
                        {
                            if (!driverCapacities.TryGetValue(drvSym, out uint fwMax) || info.Count <= fwMax)
                                continue;

                            if (info.PackagedFamily is not null)
                            {
                                uint famMax = familyCapacities.TryGetValue(info.PackagedFamily, out var fCap)
                                    ? fCap.GetValueOrDefault("devices", 0u)
                                    : 0u;
                                if (info.Count > famMax)
                                    continue;

                                ctx.Error(dDevicesSrc, "OSCFG_CONFIG_MISSING",
                                    $"Derived board '{dPlatform.BoardName}' declares {info.Count} device(s) for driver '{drvSym}', exceeding firmware driver capacity ({fwMax}); raise Firmware.Capacity or Firmware.AlsoSupport.");
                            }
                            else
                            {
                                ctx.Error(dDevicesSrc, "OSCFG_CONFIG_MISSING",
                                    $"Derived board '{dPlatform.BoardName}' declares {info.Count} device(s) for driver '{drvSym}', exceeding firmware capacity ({fwMax}); raise Firmware.DriverCapacity or Firmware.AlsoSupport.");
                            }
                        }
                    }
                    ValidatePlatformFitsFirmwarePools(
                        dPlatform,
                        fwDeviceCapacity,
                        fwResourceCapacity,
                        fwConfigArenaBytes,
                        dDevicesSrc,
                        ctx);
                    ValidateStorageSliceAllocation(
                        mainPlatform,
                        dPlatform,
                        storageLayout.GlobalStoragePools,
                        ctx);

                    StorageLayoutBuilder.ValidateBoardDomainBudgets(dPlatform, ctx, sourceRootDirectory, dSource);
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
                mainPlatform, familyCapacities, driverCapacities, firmwareRequiresDma, extraFirmwareSymbols);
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

        return new HardwareProfile(
            mainBoard,
            mainPlatform,
            loadedDerived.OrderBy(d => d.Platform.BoardName, StringComparer.Ordinal).ToArray(),
            familyCapacities,
            driverCapacities,
            string.IsNullOrWhiteSpace(boardId) ? mainPlatform.BoardName : boardId,
            linkerScript,
            project,
            symbols,
            requirements,
            extraFirmwareSymbols,
            selectedModuleRoots ?? [],
            sdkAssemblies ?? [],
            ctx.Warnings,
            computedFirmwareFp,
            isValidated: true);
    }

    private static void ValidatePlatformFitsFirmwarePools(
        NuttXPlatform boardPlatform,
        uint fwDeviceCapacity,
        uint fwResourceCapacity,
        uint fwConfigArenaBytes,
        SourceRef boardDevicesSource,
        ValidationContext ctx)
    {
        ulong usedDevices = (ulong)boardPlatform.Devices.Count;
        if (usedDevices > fwDeviceCapacity)
        {
            ctx.Error(boardDevicesSource, "OSCFG_CONFIG_MISSING",
                $"Board '{boardPlatform.BoardName}' declares {usedDevices} device(s), exceeding firmware device_capacity ({fwDeviceCapacity}).");
        }

        ulong usedResources = 0UL;
        foreach (var dev in boardPlatform.Devices)
            usedResources += (ulong)(dev.Resources?.Count() ?? 0);
        if (usedResources > fwResourceCapacity)
        {
            ctx.Error(boardDevicesSource, "OSCFG_CONFIG_MISSING",
                $"Board '{boardPlatform.BoardName}' uses {usedResources} provider resource binding(s), exceeding firmware g_os_resource_pool capacity ({fwResourceCapacity}).");
        }

        ulong estArenaBytes = ArenaBudgetEstimator.EstimatePlatformConfigArenaBytes(boardPlatform);
        if (estArenaBytes > fwConfigArenaBytes)
        {
            string hint = boardPlatform.IsDerived
                ? " Raise Firmware.Capacity, Firmware.DriverCapacity, or Firmware.AlsoSupport on the main board to reserve additional g_os_config_arena headroom."
                : string.Empty;
            ctx.Error(boardDevicesSource, "OSCFG_CONFIG_MISSING",
                $"Board '{boardPlatform.BoardName}' requires up to {estArenaBytes} bytes in g_os_config_arena, exceeding firmware config_arena_bytes ({fwConfigArenaBytes}).{hint}");
        }
    }

    private static void ValidateStorageSliceAllocation(
        IPlatform mainPlatform,
        NuttXPlatform boardPlatform,
        IReadOnlyList<FamilyStoragePool> fwPools,
        ValidationContext ctx)
    {
        using var scope = FamilyDmaValidation.UsePlatformValidationScope(boardPlatform.Chip, boardPlatform.MemoryWindows);

        int poolCount = fwPools.Count;
        var poolUsed = new ulong[poolCount];
        var guaranteedAlign = new uint[poolCount];
        var offsetFromGuaranteed = new ulong[poolCount];
        for (int p = 0; p < poolCount; p++)
        {
            uint rawPoolAlign = fwPools[p].Align == 0u ? 1u : fwPools[p].Align;
            guaranteedAlign[p] = BitOperations.IsPow2(rawPoolAlign) ? rawPoolAlign : 1u;
        }

        bool isDerived = !ReferenceEquals(boardPlatform, mainPlatform);

        foreach (var dev in StorageLayoutBuilder.OrderDevicesForDtb(boardPlatform.Devices, out _))
        {
            SourceRef devSrc = boardPlatform.NormalizeSource(dev.Source);
            string devFamilyName = dev.Family?.Name ?? string.Empty;
            var storages = StorageLayoutBuilder.CollectDeviceCRefStoragesInDtbOrder(dev);

            foreach (var st in storages)
            {
                if (st is null)
                    continue;

                if (string.IsNullOrEmpty(st.Name) || st.Bytes == 0u)
                    continue;

                uint align = st.Align == 0u ? 1u : st.Align;
                if (!BitOperations.IsPow2(align))
                    continue;

                bool hasDomain = !string.IsNullOrWhiteSpace(st.MemoryDomain);
                string? reqDomain = hasDomain ? st.MemoryDomain!.Trim() : null;
                if (boardPlatform.MemoryWindows.Count > 0)
                {
                    bool validatedByBase = dev is IValidatedStorageNode validatedNode && validatedNode.IsStorageValidated(st);
                    var defaultRamWin = StorageLayoutBuilder.ResolveDefaultRamWindow(boardPlatform.Chip, boardPlatform.MemoryWindows);
                    if (hasDomain)
                    {
                        var win = boardPlatform.MemoryWindows.FirstOrDefault(
                            w => string.Equals(w.Name.Trim(), reqDomain, StringComparison.OrdinalIgnoreCase));
                        if (win is not null &&
                            (win.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite &&
                            defaultRamWin is not null &&
                            !string.Equals(win.Name.Trim(), defaultRamWin.Name.Trim(), StringComparison.OrdinalIgnoreCase) &&
                            !validatedByBase)
                        {
                            ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                $"Device '{dev.Name}' storage '{st.Name}' declares memory domain '{win.Name}', but static firmware storage pools reside in default .bss RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) without custom linker section placement.");
                        }
                    }
                    else if (defaultRamWin is not null &&
                             (defaultRamWin.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                    {
                        if (!validatedByBase)
                        {
                            ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                $"Device '{dev.Name}' default RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) is not read-write ({defaultRamWin.Access}).");
                        }
                    }
                }

                ulong bytes = st.Bytes;
                bool allocated = false;

                for (int pass = 0; pass < (hasDomain ? 1 : 2) && !allocated; pass++)
                {
                    for (int p = 0; p < poolCount; p++)
                    {
                        var pool = fwPools[p];
                        if (pool.Count == 0u)
                            continue;

                        if (!string.IsNullOrEmpty(pool.FamilyName) &&
                            !string.Equals(pool.FamilyName, devFamilyName, StringComparison.OrdinalIgnoreCase))
                        {
                            continue;
                        }

                        bool poolHasDomain = !string.IsNullOrWhiteSpace(pool.MemoryDomain);
                        if (hasDomain)
                        {
                            if (!poolHasDomain ||
                                !string.Equals(pool.MemoryDomain!.Trim(), reqDomain, StringComparison.OrdinalIgnoreCase))
                            {
                                continue;
                            }
                        }
                        else if (pass == 0 && poolHasDomain)
                        {
                            continue;
                        }

                        uint g = guaranteedAlign[p];
                        ulong off = offsetFromGuaranteed[p];
                        ulong pad;
                        if (align <= g)
                        {
                            pad = ((ulong)align - (off % align)) % align;
                        }
                        else
                        {
                            ulong r = off % g;
                            pad = r == 0UL ? ((ulong)align - g) : ((ulong)align - r);
                        }

                        ulong remaining = (ulong)pool.Count - poolUsed[p];
                        if (pad <= remaining && bytes <= remaining - pad)
                        {
                            poolUsed[p] += pad + bytes;
                            if (align <= g)
                            {
                                offsetFromGuaranteed[p] = off + pad + bytes;
                            }
                            else
                            {
                                guaranteedAlign[p] = align;
                                offsetFromGuaranteed[p] = bytes;
                            }
                            allocated = true;
                            break;
                        }
                    }
                }

                if (!allocated)
                {
                    string domainDesc = hasDomain ? $" in memory domain '{reqDomain}'" : string.Empty;
                    string msg = isDerived
                        ? $"Derived board '{boardPlatform.BoardName}' device '{dev.Name}' storage '{st.Name}' ({st.Bytes} bytes, align={align}{domainDesc}) exceeds or lacks matching storage pool in main board '{mainPlatform.BoardName}' firmware."
                        : $"Main board '{boardPlatform.BoardName}' device '{dev.Name}' storage '{st.Name}' ({st.Bytes} bytes, align={align}{domainDesc}) exceeds or lacks matching storage pool in firmware.";
                    ctx.Error(devSrc, "OSCFG_CONFIG_MISSING", msg);
                }
            }
        }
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

        AppendText(sha, "CSConfig.HardwareProfile.v4");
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

        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            var cap = GetFamilyCapacity(pkg.Family);
            foreach (var (k, v) in cap.OrderBy(kv => kv.Key, StringComparer.Ordinal))
                AppendText(sha, $"cap:{pkg.Family.Name}:{k}={v}");
        }

        foreach (var sup in MainBoard.Firmware.AlsoSupport)
        {
            AppendText(sha, $"sup:{sup.Driver.Symbol}:{sup.Driver.Compatible}:{sup.MaxDevices}");
        }

        foreach (var dcap in MainBoard.Firmware.DriverCapacity)
        {
            AppendText(sha, $"drv-cap:{dcap.Driver.Symbol}:{dcap.Driver.Compatible}:{dcap.MaxDevices}");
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
