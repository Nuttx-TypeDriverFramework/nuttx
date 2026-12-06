using System.Buffers.Binary;
using System.Globalization;
using System.Numerics;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed record PackageVersion(string Id, string Version);

public sealed record SelectedProject(string BoardId, string Profile, PackageVersion[] Packages);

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

internal sealed class NuttXPlatform : IPlatform
{
    private readonly IReadOnlyList<DriverRef> usedDrivers;
    private readonly IReadOnlyList<IDeviceNode> cyclicDevices;
    private readonly string? sourceRootDirectory;
    private readonly Dictionary<string, IProviderNode> chipProvidersBySymbol;
    private readonly List<string> chipProviderErrors = [];
    private readonly List<string> externalMemoryWindowErrors = [];

    public string BoardName { get; }
    public bool IsDerived { get; }
    public string SourceFile { get; }
    public SourceRef? Source => new(SourceFile, nameof(BoardDefinition));
    internal bool IsValidated { get; set; }
    public IChip Chip { get; }
    public IClockPlan Clock { get; }
    public FirmwareDecl Firmware { get; }
    public IReadOnlyList<IDeviceNode> Devices { get; }
    public IReadOnlyList<IProviderNode> Providers { get; }
    public IReadOnlyList<MemoryWindow> MemoryWindows { get; }
    public Aliases Aliases { get; }
    public Chosen Chosen { get; }
    public IReadOnlyList<DriverRef> IncludedDrivers { get; }
    public IReadOnlyList<FamilyRef> IncludedFamilies { get; }
    internal IReadOnlyList<DriverRef> UsedDrivers => usedDrivers;

    internal static NuttXPlatform? TryCreate(
        BoardDefinition board,
        bool isDerived,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(board);
        ArgumentNullException.ThrowIfNull(ctx);

        bool hasFatalError = false;
        string effectiveSourceFile = string.IsNullOrWhiteSpace(sourceFile) ? "board.cs" : sourceFile;

        string boardName = string.Empty;
        try
        {
            boardName = board.Name ?? string.Empty;
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Name)), sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        IChip? chip = null;
        var chipSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Chip));
        try
        {
            chip = board.Chip;
            if (chip is null)
            {
                ctx.Error(chipSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Chip must not be null.");
                hasFatalError = true;
            }
            else
            {
                if (string.IsNullOrWhiteSpace(chip.Name))
                {
                    ctx.Error(chipSrc, "OSCFG_TOPOLOGY", "Chip.Name must not be null or empty.");
                    hasFatalError = true;
                }
                if (chip.Architecture is null || chip.Identity is null || chip.MemoryWindows is null || chip.Providers is null || chip.SocCompileDefinitions is null)
                {
                    ctx.Error(chipSrc, "OSCFG_TOPOLOGY",
                        $"Chip '{chip.Name ?? "<null>"}' must not have null Architecture, Identity, MemoryWindows, Providers, or SocCompileDefinitions.");
                    hasFatalError = true;
                }
                if (chip.AddressBits is not (32 or 64))
                {
                    ctx.Error(chipSrc, "OSCFG_TOPOLOGY",
                        $"Chip '{chip.Name ?? "<null>"}' AddressBits must be 32 or 64, got {chip.AddressBits}.");
                    hasFatalError = true;
                }
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, chipSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        IClockPlan? clock = null;
        var clockSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Clock));
        try
        {
            clock = board.Clock;
            if (clock is null)
            {
                ctx.Error(clockSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Clock must not be null.");
                hasFatalError = true;
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, clockSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        FirmwareDecl? firmware = null;
        var firmwareSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Firmware));
        try
        {
            firmware = board.Firmware;
            if (firmware is null)
            {
                ctx.Error(firmwareSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Firmware must not be null.");
                hasFatalError = true;
            }
            else
            {
                if (firmware.Dtb is null)
                {
                    ctx.Error(firmwareSrc, "OSCFG_CONFIG_MISSING", "Firmware.Dtb must not be null.");
                    hasFatalError = true;
                }
                if (firmware.AlsoSupport is null)
                {
                    ctx.Error(firmwareSrc, "OSCFG_TOPOLOGY", "Firmware.AlsoSupport must not be null.");
                    hasFatalError = true;
                }
                else
                {
                    foreach (var sup in firmware.AlsoSupport)
                    {
                        if (sup is null || sup.Driver is null || sup.Driver.Family is null)
                        {
                            ctx.Error(firmwareSrc, "OSCFG_TOPOLOGY",
                                "Firmware.AlsoSupport entries and their Driver/Family must not be null.");
                            hasFatalError = true;
                            break;
                        }
                    }
                }
                if (firmware.OptionalAliases is null)
                {
                    ctx.Error(firmwareSrc, "OSCFG_TOPOLOGY", "Firmware.OptionalAliases must not be null.");
                    hasFatalError = true;
                }
                if (firmware.Capacity is null)
                {
                    ctx.Error(firmwareSrc, "OSCFG_CONFIG_MISSING", "Firmware.Capacity must not be null.");
                    hasFatalError = true;
                }
                else
                {
                    foreach (var cap in firmware.Capacity)
                    {
                        if (cap is null || cap.Family is null)
                        {
                            ctx.Error(firmwareSrc, "OSCFG_CONFIG_MISSING",
                                "Firmware.Capacity entries and their Family must not be null.");
                            hasFatalError = true;
                            break;
                        }
                    }
                }
                if (firmware.DriverCapacity is null)
                {
                    ctx.Error(firmwareSrc, "OSCFG_CONFIG_MISSING", "Firmware.DriverCapacity must not be null.");
                    hasFatalError = true;
                }
                else
                {
                    foreach (var dcap in firmware.DriverCapacity)
                    {
                        if (dcap is null || dcap.Driver is null || dcap.Driver.Family is null)
                        {
                            ctx.Error(firmwareSrc, "OSCFG_CONFIG_MISSING",
                                "Firmware.DriverCapacity entries and their Driver/Family must not be null.");
                            hasFatalError = true;
                            break;
                        }
                    }
                }
                if (firmware.ManualHeapWindows is null)
                {
                    ctx.Error(new SourceRef(effectiveSourceFile, nameof(FirmwareDecl.ManualHeapWindows)), "OSCFG_DMA_DOMAIN",
                        "Firmware.ManualHeapWindows must not be null.");
                    hasFatalError = true;
                }
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, firmwareSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        Aliases? aliases = null;
        var aliasesSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Aliases));
        try
        {
            var rawAliases = board.Aliases;
            if (rawAliases is null)
            {
                ctx.Error(aliasesSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Aliases must not be null.");
                hasFatalError = true;
            }
            else
            {
                aliases = rawAliases;
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, aliasesSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        Chosen? chosen = null;
        var chosenSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Chosen));
        try
        {
            chosen = board.Chosen;
            if (chosen is null)
            {
                ctx.Error(chosenSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Chosen must not be null.");
                hasFatalError = true;
            }
            else if (chosen.Policies is null)
            {
                ctx.Error(chosenSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Chosen.Policies must not be null.");
                hasFatalError = true;
            }
            else if (chosen.Policies.Any(static p => p is null))
            {
                ctx.Error(chosenSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Chosen.Policies must not contain null entries.");
                hasFatalError = true;
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, chosenSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        MemoryWindow[]? externalMemoryWindows = null;
        var extMemSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.ExternalMemoryWindows));
        try
        {
            var rawExtMem = board.ExternalMemoryWindows;
            if (rawExtMem is null)
            {
                ctx.Error(extMemSrc, "OSCFG_DMA_DOMAIN", "BoardDefinition.ExternalMemoryWindows must not be null.");
                hasFatalError = true;
            }
            else
            {
                externalMemoryWindows = rawExtMem.ToArray();
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, extMemSrc, sourceRootDirectory, ctx, "OSCFG_DMA_DOMAIN");
            hasFatalError = true;
        }

        IReadOnlyList<IDeviceNode>? declaredDevices = null;
        IDeviceNode[]? devices = null;
        var devicesSrc = new SourceRef(effectiveSourceFile, nameof(BoardDefinition.Devices));
        try
        {
            var rawDevices = board.GetDeclaredDevices();
            if (rawDevices is null)
            {
                ctx.Error(devicesSrc, "OSCFG_TOPOLOGY", "BoardDefinition.Devices must not be null.");
                hasFatalError = true;
            }
            else
            {
                declaredDevices = rawDevices;
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, devicesSrc, sourceRootDirectory, ctx);
            hasFatalError = true;
        }

        if (declaredDevices is not null && chip is not null)
        {
            // Phase B2: flatten nested children, validate metadata, and bind immutable per-board clones in Kahn order.
            int errorsBeforeBind = ctx.Errors.Count;
            IReadOnlyList<IDeviceNode>? boundDevices = PlatformGraphBinder.Bind(
                declaredDevices,
                chip,
                clock,
                effectiveSourceFile,
                sourceRootDirectory,
                ctx);
            if (boundDevices is null || ctx.Errors.Count > errorsBeforeBind)
            {
                hasFatalError = true;
            }
            else
            {
                devices = boundDevices.ToArray();
            }

            // Phase B3: immutable per-board family-level compilation hooks (e.g. Block VFS bridge, USB composite;
            // zero mutation of shared Base.Device(...) nodes; zero-overhead pass-through otherwise).
            if (!hasFatalError && devices is not null && aliases is not null && chosen is not null)
            {
                var compileCtx = new PlatformCompileContext(
                    chosen,
                    aliases,
                    boardName,
                    isDerived,
                    effectiveSourceFile,
                    sourceRootDirectory);

                foreach (var pkg in NuttXFamilyRegistry.All)
                {
                    int errorsBefore = ctx.Errors.Count;
                    IReadOnlyList<IDeviceNode> compiledDevices = pkg.CompilePlatformDevices(
                        devices,
                        compileCtx,
                        ctx);
                    if (!ReferenceEquals(compiledDevices, devices))
                        devices = compiledDevices.ToArray();
                    if (ctx.Errors.Count > errorsBefore)
                    {
                        hasFatalError = true;
                        break;
                    }
                    if (compileCtx.HasPendingReplacements)
                    {
                        var replacements = compileCtx.ConsumeReplacements();
                        IReadOnlyList<IDeviceNode> remapped = PlatformGraphBinder.RemapOnly(
                            devices,
                            replacements,
                            chip,
                            clock,
                            ctx);
                        if (!ReferenceEquals(remapped, devices))
                            devices = remapped.ToArray();
                        if (ctx.Errors.Count > errorsBefore)
                        {
                            hasFatalError = true;
                            break;
                        }
                    }
                }

                if (!hasFatalError && chosen.Policies is not null)
                {
                    foreach (var policy in chosen.Policies)
                    {
                        if (!compileCtx.IsPolicyHandled(policy))
                        {
                            SourceRef polSrc = policy.Source is { File.Length: > 0 }
                                ? DiagnosticFormatter.NormalizeSourceRef(policy.Source, sourceRootDirectory)
                                : chosenSrc;
                            ctx.Error(polSrc, "OSCFG_TOPOLOGY",
                                $"Unrecognized Chosen policy of type '{policy.GetType().Name}'.");
                            hasFatalError = true;
                        }
                    }
                }
            }

            // Phase B4 (Pass 2): validate compiled Resources, Storage, HwConfig, and FamilyConfig.
            if (!hasFatalError && devices is not null)
            {
                var contributedWindows = new List<MemoryWindow>();
                foreach (var dev in devices)
                {
                    SourceRef devErrSrc = dev.Source is not null
                        ? DiagnosticFormatter.NormalizeSourceRef(dev.Source, sourceRootDirectory)
                        : devicesSrc;
                    string label = string.IsNullOrWhiteSpace(dev.Name) ? "<unnamed>" : dev.Name;
                    try
                    {
                        if (dev.Resources is null)
                        {
                            ctx.Error(devErrSrc, "OSCFG_TOPOLOGY", $"Device '{label}' Resources must not be null.");
                            hasFatalError = true;
                        }
                        else
                        {
                            _ = dev.Resources.ToArray();
                        }

                        if (dev.Storage is null)
                        {
                            ctx.Error(devErrSrc, "OSCFG_TOPOLOGY", $"Device '{label}' Storage must not be null.");
                            hasFatalError = true;
                        }
                        else
                        {
                            var storageArr = dev.Storage.ToArray();
                            if (storageArr.Any(static s => s is null))
                            {
                                ctx.Error(devErrSrc, "OSCFG_TOPOLOGY", $"Device '{label}' Storage must not contain null entries.");
                                hasFatalError = true;
                            }
                        }

                        if (dev.HwConfig is null)
                        {
                            ctx.Error(devErrSrc, "OSCFG_CONFIG_MISSING", $"Device '{label}' HwConfig must not be null.");
                            hasFatalError = true;
                        }

                        if (dev.FamilyConfig is null)
                        {
                            ctx.Error(devErrSrc, "OSCFG_CONFIG_MISSING", $"Device '{label}' FamilyConfig must not be null.");
                            hasFatalError = true;
                        }

                        if (dev is IMemoryWindowContributor memContributor)
                        {
                            var rawContributed = memContributor.MemoryWindows;
                            if (rawContributed is null)
                            {
                                ctx.Error(devErrSrc, "OSCFG_DMA_DOMAIN", $"Device '{label}' MemoryWindows must not be null.");
                                hasFatalError = true;
                            }
                            else
                            {
                                contributedWindows.AddRange(rawContributed);
                            }
                        }
                    }
                    catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException or TargetInvocationException or TypeInitializationException)
                    {
                        DiagnosticFormatter.NormalizeDiagnosticException(ex, devErrSrc, sourceRootDirectory, ctx);
                        hasFatalError = true;
                    }
                }

                if (!hasFatalError && externalMemoryWindows is not null && contributedWindows.Count > 0)
                {
                    externalMemoryWindows = [..externalMemoryWindows, ..contributedWindows];
                }
            }
        }

        if (hasFatalError || chip is null || clock is null || firmware is null || aliases is null || chosen is null || externalMemoryWindows is null || devices is null)
            return null;

        return new NuttXPlatform(
            boardName,
            isDerived,
            effectiveSourceFile,
            sourceRootDirectory,
            chip,
            clock,
            firmware,
            aliases,
            chosen,
            externalMemoryWindows,
            devices);
    }

    private NuttXPlatform(
        string boardName,
        bool isDerived,
        string sourceFile,
        string? sourceRootDirectory,
        IChip chip,
        IClockPlan clock,
        FirmwareDecl firmware,
        Aliases aliases,
        Chosen chosen,
        MemoryWindow[] externalMemoryWindows,
        IDeviceNode[] rawDevices)
    {
        BoardName = boardName;
        IsDerived = isDerived;
        SourceFile = sourceFile;
        this.sourceRootDirectory = sourceRootDirectory;
        Chip = chip;
        Clock = clock;
        Firmware = firmware;
        Aliases = aliases;
        Chosen = chosen;
        MemoryWindows = BuildMergedMemoryWindows(chip, externalMemoryWindows, externalMemoryWindowErrors);

        Devices = StorageLayoutBuilder.OrderDevicesForDtb(rawDevices, out cyclicDevices).ToArray();

        chipProvidersBySymbol = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
        foreach (var p in Chip.Providers)
        {
            if (p is null)
            {
                chipProviderErrors.Add($"Chip '{Chip.Name}' declares a null provider in Chip.Providers.");
                continue;
            }
            if (string.IsNullOrEmpty(p.Symbol) || p.Symbol.Contains('/') || p.Symbol.Contains('\0'))
            {
                chipProviderErrors.Add($"Chip '{Chip.Name}' provider symbol '{p.Symbol}' is invalid for FDT node naming.");
                continue;
            }
            if (!chipProvidersBySymbol.TryAdd(p.Symbol, p))
            {
                chipProviderErrors.Add($"Chip '{Chip.Name}' declares duplicate provider symbol '{p.Symbol}'.");
            }
        }
        Providers = chipProvidersBySymbol.Values.OrderBy(p => p.Symbol, StringComparer.Ordinal).ToArray();

        usedDrivers = Devices
            .Select(d => d.Driver)
            .Distinct()
            .OrderBy(d => d.Compatible, StringComparer.Ordinal)
            .ToArray();

        IncludedDrivers = usedDrivers
            .Concat(Firmware.AlsoSupport.Select(s => s.Driver))
            .Distinct()
            .OrderBy(d => d.Compatible, StringComparer.Ordinal)
            .ToArray();

        IncludedFamilies = IncludedDrivers
            .Select(d => d.Family)
            .Distinct()
            .OrderBy(f => f.Name, StringComparer.Ordinal)
            .ToArray();
    }

    internal SourceRef NormalizeSource(SourceRef src) =>
        DiagnosticFormatter.NormalizeSourceRef(src, sourceRootDirectory);

    internal SourceRef NormalizeDeviceSource(IDeviceNode device) =>
        device.Source is null
            ? new SourceRef(SourceFile, nameof(BoardDefinition.Devices))
            : NormalizeSource(device.Source);

    internal bool IsOwnedByBoardFile(SourceRef? src)
    {
        if (src is null)
            return true;
        string normSrcFile = NormalizeSource(src).File;
        string normBoardFile = NormalizeSource(new SourceRef(SourceFile, nameof(BoardDefinition))).File;
        var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        return string.Equals(normSrcFile, normBoardFile, pathCmp);
    }

    internal IReadOnlyList<IDeviceNode> GetDevicesInValidationOrder()
    {
        if (!IsDerived || Devices.Count <= 1)
            return Devices;

        var inherited = new List<IDeviceNode>(Devices.Count);
        var owned = new List<IDeviceNode>(Devices.Count);
        foreach (var d in Devices)
        {
            if (IsOwnedByBoardFile(d.Source))
                owned.Add(d);
            else
                inherited.Add(d);
        }

        if (inherited.Count == 0 || owned.Count == 0)
            return Devices;

        inherited.AddRange(owned);
        return inherited;
    }

    public void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        var boardSource = new SourceRef(SourceFile, nameof(BoardDefinition));
        if (string.IsNullOrWhiteSpace(BoardName))
            ctx.Error(boardSource, "OSCFG_TOPOLOGY", "BoardDefinition.Name must not be empty.");

        var chipSource = new SourceRef(SourceFile, nameof(BoardDefinition.Chip));
        foreach (string err in chipProviderErrors)
            ctx.Error(chipSource, "OSCFG_TOPOLOGY", err);

        var extMemSource = new SourceRef(SourceFile, nameof(BoardDefinition.ExternalMemoryWindows));
        foreach (string err in externalMemoryWindowErrors)
            ctx.Error(extMemSource, "OSCFG_DMA_DOMAIN", err);

        const uint validMemoryAccessMask = (uint)MemoryAccess.ReadWriteExecute;
        foreach (var w in MemoryWindows)
        {
            uint accessBits = (uint)w.Access;
            if (w.Access == MemoryAccess.None || (accessBits & ~validMemoryAccessMask) != 0u)
            {
                ctx.Error(chipSource, "OSCFG_DMA_DOMAIN",
                    $"Memory window '{w.Name}' has invalid MemoryAccess flags (0x{accessBits:X}).");
            }
        }

        var localCtx = new ValidationContext();
        SourceRef clockSource = NormalizeSource(Clock.Source ?? new SourceRef(SourceFile, nameof(BoardDefinition.Clock)));
        try
        {
            Clock.Validate(localCtx, Chip);
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, clockSource, sourceRootDirectory, localCtx, "OSCFG_CLOCK_CONFLICT");
        }

        foreach (var fam in IncludedFamilies)
        {
            if (!AliasCollector.IsSupportedFamilyName(fam.Name))
            {
                localCtx.Error(new SourceRef(SourceFile, nameof(BoardDefinition.Devices)), "OSCFG_TOPOLOGY",
                    $"Unsupported peripheral family '{fam.Name}'.");
            }
        }

        var validationDevices = GetDevicesInValidationOrder();
        var byName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        var validSet = new HashSet<IDeviceNode>(Devices, ReferenceEqualityComparer.Instance);
        foreach (var d in validationDevices)
        {
            SourceRef devSrc = NormalizeDeviceSource(d);
            if (!CValueValidation.IsValidIdentifier(d.Name))
            {
                localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"Device name '{d.Name}' must be a valid C identifier fragment.");
            }
            else if (!byName.TryAdd(d.Name, d))
            {
                localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"Duplicate device name '{d.Name}' on board '{BoardName}'.");
            }
        }

        foreach (var d in validationDevices)
        {
            SourceRef devSrc = NormalizeDeviceSource(d);
            if (d.Driver.Family != d.Family)
            {
                localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                    $"Device '{d.Name}' driver '{d.Driver.Symbol}' belongs to family '{d.Driver.Family.Name}', expected '{d.Family.Name}'.");
            }

            if (d.Parent is { } parent)
            {
                if (!validSet.Contains(parent))
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' references parent '{parent.Name}' which is not present on board '{BoardName}'.");
                }
                else if ((int)d.Level < (int)parent.Level)
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' InitLevel '{d.Level}' cannot precede parent '{parent.Name}' InitLevel '{parent.Level}'.");
                }
            }

            foreach (var refDev in PlatformDtbWriter.CollectReferencedDevices(d))
            {
                if (!validSet.Contains(refDev))
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' CRefNode references unknown device '{refDev.Name}' on board '{BoardName}'.");
                }
                else if ((int)d.Level < (int)refDev.Level)
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' InitLevel '{d.Level}' cannot precede referenced device '{refDev.Name}' InitLevel '{refDev.Level}'.");
                }
            }

            foreach (var r in d.Resources)
            {
                if (r is null || r.Provider is null ||
                    string.IsNullOrWhiteSpace(r.Provider.Symbol) ||
                    !chipProvidersBySymbol.TryGetValue(r.Provider.Symbol, out var registered) ||
                    !ReferenceEquals(registered, r.Provider))
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' resource references unknown or unregistered provider '{r?.Provider?.Symbol ?? "<null>"}' on chip '{Chip.Name}'.");
                    continue;
                }

                if (r.Claims is null)
                {
                    localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                        $"Device '{d.Name}' resource '{r.Provider.Symbol}' has null Claims.");
                    continue;
                }

                foreach (var key in r.Claims)
                {
                    if (key is null)
                    {
                        localCtx.Error(devSrc, "OSCFG_TOPOLOGY",
                            $"Device '{d.Name}' resource '{r.Provider.Symbol}' contains null ResourceKey.");
                        continue;
                    }

                    if (key.Domain.Equals("clock-gate", StringComparison.OrdinalIgnoreCase))
                    {
                        localCtx.CheckConsistentValue(key, "enabled", devSrc, d.Name, "OSCFG_CLOCK_CONFLICT");
                        continue;
                    }

                    string claimCat = r.Provider.Kind switch
                    {
                        ResourceKind.Pin => "OSCFG_PIN_CONFLICT",
                        ResourceKind.Clock or ResourceKind.Irq => "OSCFG_CLOCK_CONFLICT",
                        ResourceKind.Dma => key.Domain.Equals("irq", StringComparison.OrdinalIgnoreCase)
                            ? "OSCFG_CLOCK_CONFLICT"
                            : "OSCFG_DMA_EXHAUSTED",
                        _ => "OSCFG_TOPOLOGY"
                    };
                    localCtx.Claim(key, devSrc, d.Name, claimCat);
                }
            }

            try
            {
                using (FamilyDmaValidation.UsePlatformValidationScope(Chip, MemoryWindows))
                {
                    d.Validate(localCtx);
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                DiagnosticFormatter.NormalizeDiagnosticException(ex, devSrc, sourceRootDirectory, localCtx);
            }
        }

        if (cyclicDevices.Count > 0)
        {
            SourceRef cycleSrc = NormalizeDeviceSource(cyclicDevices[0]);
            string cycleNames = string.Join(", ", cyclicDevices.Select(d => d.Name).OrderBy(n => n, StringComparer.Ordinal));
            localCtx.Error(cycleSrc, "OSCFG_TOPOLOGY",
                $"Cyclic device dependency detected involving: {cycleNames}.");
        }

        try
        {
            Chip.CompileBoardDevices(this, localCtx);
            foreach (var pkg in NuttXFamilyRegistry.All)
            {
                pkg.ValidateBoard(this, localCtx);
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, boardSource, sourceRootDirectory, localCtx);
        }

        foreach (var diag in localCtx.Diagnostics)
        {
            SourceRef normSrc = NormalizeSource(diag.Source);
            string cleanDesc = DiagnosticFormatter.StripOscfgPrefix(diag.Description);
            string cat = DiagnosticFormatter.NormalizeDiagnosticCategory(diag.Category);
            if (diag.Severity == DiagnosticSeverity.Error)
                ctx.Error(normSrc, cat, cleanDesc);
            else
                ctx.Warning(normSrc, cat, cleanDesc);
        }

        ValidateDmaRegionBudgets(ctx, chipSource);

        var aliasSource = new SourceRef(SourceFile, nameof(BoardDefinition.Aliases));
        var seenRawAliases = new HashSet<string>(StringComparer.Ordinal);
        var seenSnakeAliases = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var entry in Aliases)
        {
            if (entry is null)
            {
                ctx.Error(aliasSource, "OSCFG_TOPOLOGY", $"Alias entry on board '{BoardName}' must not be null.");
                continue;
            }

            SourceRef entrySrc = entry.Source is { File.Length: > 0 } ? NormalizeSource(entry.Source) : aliasSource;
            string alias = entry.Name;
            string target = entry.Target;

            if (IsDerived && entry.Optionality != AliasOptionality.Unspecified)
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                    $"Derived board '{BoardName}' must not alter optionality of alias '{alias}'; use Alias.Bind.");
            }
            else if (!IsDerived && entry.Optionality == AliasOptionality.Unspecified)
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                    $"Main board alias '{alias}' must use Alias.Required or Alias.Optional.");
            }

            if (string.IsNullOrWhiteSpace(alias))
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY", "Alias name must not be empty.");
                continue;
            }

            if (!seenRawAliases.Add(alias))
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                    $"Duplicate alias '{alias}' on board '{BoardName}'.");
                continue;
            }

            if (!AliasCollector.IsValidAliasName(alias))
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                    $"Alias name '{alias}' must be non-empty printable ASCII without whitespace or '/'.");
            }
            else
            {
                string snake = AliasCollector.ToSnakeIdentifier(alias);
                if (!CValueValidation.IsValidIdentifier(snake))
                {
                    ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                        $"Alias '{alias}' produces invalid C identifier '{snake}'.");
                }
                else if (!seenSnakeAliases.TryAdd(snake, alias))
                {
                    ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                        $"Alias '{alias}' collides with alias '{seenSnakeAliases[snake]}' on C identifier 'g_os_alias_{snake}'.");
                }
            }

            if (string.IsNullOrWhiteSpace(target) || !byName.TryGetValue(target, out var aliasTargetDev))
            {
                ctx.Error(entrySrc, "OSCFG_TOPOLOGY",
                    $"Alias '{alias}' points to missing device '{target}' on board '{BoardName}'.");
            }
            else if (!aliasTargetDev.SupportsAlias)
            {
                string famNote = NoneFamily.IsNoneFamily(aliasTargetDev.Family)
                    ? $"family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE, SupportsAlias=false)"
                    : $"family '{aliasTargetDev.Family.Name}' (SupportsAlias=false)";
                ctx.Error(entrySrc, "OSCFG_ALIAS",
                    $"Alias '{alias}' cannot bind to device '{target}' with {famNote}.");
            }
        }

        var chosenSource = NormalizeSource(Chosen.Source ?? new SourceRef(SourceFile, nameof(BoardDefinition.Chosen)));
        if (!string.IsNullOrWhiteSpace(Chosen.Console))
        {
            if (!byName.TryGetValue(Chosen.Console, out var consoleDev))
            {
                ctx.Error(chosenSource, "OSCFG_TOPOLOGY",
                    $"Chosen console device '{Chosen.Console}' was not found on board '{BoardName}'.");
            }
            else if (!NuttXFamilyRegistry.TryGetPackage(consoleDev.Family, out var consolePkg) ||
                     !consolePkg.SupportsConsole ||
                     string.IsNullOrWhiteSpace(consolePkg.ConsoleOpsSymbol))
            {
                ctx.Error(chosenSource, "OSCFG_TOPOLOGY",
                    $"Chosen console device '{Chosen.Console}' on board '{BoardName}' has family '{consoleDev.Family.Name}', which does not support /dev/console transport.");
            }
        }

        if (!IsDerived)
        {
            var normalizedPartition = Firmware.Dtb with
            {
                Source = NormalizeSource(Firmware.Dtb.Source ?? new SourceRef(SourceFile, nameof(FirmwareDecl.Dtb)))
            };
            FlashLayoutValidator.ValidateDtbPartition(Chip, normalizedPartition, SourceFile, ctx);

            var usedSet = new HashSet<DriverRef>(usedDrivers);
            foreach (var sup in Firmware.AlsoSupport)
            {
                var supSrc = NormalizeSource(sup.Source ?? new SourceRef(SourceFile, nameof(FirmwareDecl.AlsoSupport)));
                if (sup.MaxDevices == 0u)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
                }
                bool supRequestsDma = sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true;
                if (sup.RequestedTransports is { Count: > 0 } reqModes)
                {
                    foreach (var mode in reqModes)
                    {
                        if (!Enum.IsDefined(mode))
                        {
                            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                                $"Firmware.AlsoSupport specifies invalid TransportMode '{mode}' for driver '{sup.Driver.Symbol}'.");
                        }
                        else if (!sup.Driver.SupportsTransport(mode))
                        {
                            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                                $"Firmware.AlsoSupport requests TransportMode.{mode} for driver '{sup.Driver.Symbol}', which does not support {mode} (Supports{mode}=false).");
                        }
                    }
                }
                else if (supRequestsDma && !sup.Driver.SupportsDma)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Firmware.AlsoSupport requests DMA for driver '{sup.Driver.Symbol}', which does not support DMA operations (SupportsDma=false).");
                }
                else if (!supRequestsDma && !sup.Driver.SupportsPoll && !sup.Driver.SupportsIrq)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"Firmware.AlsoSupport configures non-DMA mode for driver '{sup.Driver.Symbol}', which is DMA-only (SupportsPoll=false, SupportsIrq=false).");
                }

                if (usedSet.Contains(sup.Driver))
                {
                    ctx.Warning(supSrc,
                        "OSCFG_TOPOLOGY",
                        $"Driver '{sup.Driver.Symbol}' is already used by main board devices and does not need to be repeated in Firmware.AlsoSupport.");
                }
            }

            var seenOptionalAliases = new HashSet<string>(StringComparer.Ordinal);
            var optSrc = new SourceRef(SourceFile, nameof(FirmwareDecl.OptionalAliases));
            foreach (var (optAlias, optFamily) in Firmware.OptionalAliases)
            {
                if (string.IsNullOrWhiteSpace(optAlias))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY", "Optional alias name must not be empty.");
                    continue;
                }
                if (!AliasCollector.IsValidAliasName(optAlias))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY",
                        $"Optional alias name '{optAlias}' must be non-empty printable ASCII without whitespace or '/'.");
                    continue;
                }
                if (optFamily is null)
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY", $"Optional alias '{optAlias}' must specify a FamilyRef.");
                }
                else if (NoneFamily.IsNoneFamily(optFamily))
                {
                    ctx.Error(optSrc, "OSCFG_ALIAS",
                        $"Optional alias '{optAlias}' cannot bind to family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE, SupportsAlias=false).");
                }
                else if (!AliasCollector.IsSupportedFamilyName(optFamily.Name))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY",
                        $"Optional alias '{optAlias}' references unsupported family '{optFamily.Name}'.");
                }
                if (!seenOptionalAliases.Add(optAlias))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY", $"Duplicate optional alias '{optAlias}' in Firmware.OptionalAliases.");
                }
                if (Aliases.TryGetEntry(optAlias, out var mainAliasEntry))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY",
                        $"Alias '{optAlias}' is already bound on main board; use Alias.Optional(\"{optAlias}\", \"{mainAliasEntry.Target}\") in Aliases instead of repeating it in Firmware.OptionalAliases.");
                }
                string optSnake = AliasCollector.ToSnakeIdentifier(optAlias);
                if (!CValueValidation.IsValidIdentifier(optSnake))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY",
                        $"Optional alias '{optAlias}' produces invalid C identifier '{optSnake}'.");
                }
                else if (!Aliases.ContainsKey(optAlias) && !seenSnakeAliases.TryAdd(optSnake, optAlias))
                {
                    ctx.Error(optSrc, "OSCFG_TOPOLOGY",
                        $"Optional alias '{optAlias}' collides with alias '{seenSnakeAliases[optSnake]}' on C identifier 'g_os_alias_{optSnake}'.");
                }
            }

            var manualHeapSrc = new SourceRef(SourceFile, nameof(FirmwareDecl.ManualHeapWindows));
            var seenManualHeaps = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var rawName in Firmware.ManualHeapWindows)
            {
                if (string.IsNullOrWhiteSpace(rawName))
                {
                    ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                        "Firmware.ManualHeapWindows entries must not be null or empty.");
                    continue;
                }

                string trimmed = rawName.Trim();
                if (!seenManualHeaps.Add(trimmed))
                {
                    ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                        $"Duplicate window '{trimmed}' in Firmware.ManualHeapWindows.");
                    continue;
                }

                var match = Chip.MemoryWindows.FirstOrDefault(
                    w => string.Equals(w.Name.Trim(), trimmed, StringComparison.OrdinalIgnoreCase));
                if (match is null)
                {
                    ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                        $"Firmware.ManualHeapWindows entry '{trimmed}' does not match any on-chip memory window on chip '{Chip.Name}'.");
                    continue;
                }

                if ((match.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite || match.MasterMask == 0UL)
                {
                    ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                        $"Firmware.ManualHeapWindows entry '{trimmed}' must reference a DMA-reachable ReadWrite on-chip window (Access={match.Access}, MasterMask=0x{match.MasterMask:X}).");
                }
            }
        }
    }

    private void ValidateDmaRegionBudgets(ValidationContext ctx, SourceRef chipSource)
    {
        const ulong HeapChunkHeaderOverhead = 32UL;

        var budgets = new List<(SourceRef Source, string Owner, DmaRegionBudget Budget)>();
        if (Chip.PlatformDmaBudgets is { Count: > 0 } platformBudgets)
        {
            foreach (var b in platformBudgets)
                budgets.Add((chipSource, Chip.Name, b));
        }

        foreach (var d in Devices)
        {
            if (d is IDmaRegionConsumer consumer && consumer.DmaRegionBudgets is { Count: > 0 } devBudgets)
            {
                SourceRef devSrc = NormalizeDeviceSource(d);
                foreach (var b in devBudgets)
                    budgets.Add((devSrc, d.Name, b));
            }
        }

        if (budgets.Count == 0)
            return;

        MemoryWindow? defaultRamWindow = StorageLayoutBuilder.ResolveDefaultRamWindow(Chip, Chip.MemoryWindows);
        var manualWindowNames = new HashSet<string>(
            Firmware.ManualHeapWindows
                .Where(static s => !string.IsNullOrWhiteSpace(s))
                .Select(static s => s.Trim()),
            StringComparer.OrdinalIgnoreCase);

        var autoWindows = new List<(int OriginalIndex, MemoryWindow Window)>();
        var manualWindows = new List<MemoryWindow>();
        for (int i = 0; i < Chip.MemoryWindows.Count; i++)
        {
            var w = Chip.MemoryWindows[i];
            if (w.Size == 0UL ||
                (w.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite ||
                w.MasterMask == 0UL)
            {
                continue;
            }

            if (defaultRamWindow is not null && ReferenceEquals(w, defaultRamWindow))
                continue;

            if (manualWindowNames.Contains(w.Name.Trim()))
                manualWindows.Add(w);
            else
                autoWindows.Add((i, w));
        }

        var usedBytes = new ulong[autoWindows.Count];

        foreach (var (src, owner, budget) in budgets)
        {
            if (budget.Bytes == 0u)
                continue;

            string purpose = string.IsNullOrWhiteSpace(budget.Purpose) ? "DMA buffer" : budget.Purpose;
            if (budget.MasterId >= 64u)
            {
                ctx.Error(src, "OSCFG_DMA_DOMAIN",
                    $"DMA budget '{purpose}' for '{owner}' has invalid master ID {budget.MasterId} (must be 0..63).");
                continue;
            }

            if (budget.AlignBytes != 0u && !BitOperations.IsPow2(budget.AlignBytes))
            {
                ctx.Error(src, "OSCFG_DMA_DOMAIN",
                    $"DMA budget '{purpose}' for '{owner}' alignment ({budget.AlignBytes}) must be 0 or a power of two.");
                continue;
            }

            ulong masterBit = 1UL << (int)budget.MasterId;
            var candidates = new List<(int PoolIndex, int PopCount, ulong Size, int OriginalIndex, MemoryWindow Window)>();
            for (int p = 0; p < autoWindows.Count; p++)
            {
                var (origIdx, w) = autoWindows[p];
                if ((w.MasterMask & masterBit) != 0UL)
                {
                    candidates.Add((p, BitOperations.PopCount(w.MasterMask), w.Size, origIdx, w));
                }
            }

            if (candidates.Count == 0)
            {
                // Window is explicitly exempted via Firmware.ManualHeapWindows -> runtime managed, skip build-time check.
                if (manualWindows.Any(w => (w.MasterMask & masterBit) != 0UL))
                    continue;

                ctx.Error(src, "OSCFG_MEMORY_BUDGET",
                    $"DMA budget '{purpose}' ({budget.Bytes} B) for '{owner}' (master ID {budget.MasterId}) has no reachable auto-managed on-chip SRAM window.");
                continue;
            }

            candidates.Sort((a, b) =>
            {
                int cmp = a.PopCount.CompareTo(b.PopCount);
                if (cmp != 0) return cmp;
                cmp = b.Size.CompareTo(a.Size);
                if (cmp != 0) return cmp;
                return a.OriginalIndex.CompareTo(b.OriginalIndex);
            });

            bool placed = false;
            foreach (var cand in candidates)
            {
                ulong effAlign = Math.Max((ulong)ChipCacheGeometry.MinDmaAlignBytes, Math.Max(cand.Window.CacheLineBytes, (ulong)budget.AlignBytes));
                ulong alignedBytes = ((ulong)budget.Bytes + effAlign - 1UL) / effAlign * effAlign;
                ulong cost = alignedBytes + HeapChunkHeaderOverhead;
                if (usedBytes[cand.PoolIndex] <= cand.Window.Size &&
                    cost <= cand.Window.Size - usedBytes[cand.PoolIndex])
                {
                    usedBytes[cand.PoolIndex] += cost;
                    placed = true;
                    break;
                }
            }

            if (!placed)
            {
                var primary = candidates[0];
                ulong effAlign = Math.Max((ulong)ChipCacheGeometry.MinDmaAlignBytes, Math.Max(primary.Window.CacheLineBytes, (ulong)budget.AlignBytes));
                ulong alignedBytes = ((ulong)budget.Bytes + effAlign - 1UL) / effAlign * effAlign;
                ulong cost = alignedBytes + HeapChunkHeaderOverhead;
                ctx.Error(src, "OSCFG_MEMORY_BUDGET",
                    $"DMA budget '{purpose}' ({budget.Bytes} B, aligned+overhead={cost} B) for '{owner}' (master ID {budget.MasterId}) exceeds on-chip window '{primary.Window.Name}' capacity ({usedBytes[primary.PoolIndex]} / {primary.Window.Size} B used).");
            }
        }
    }

    private static IReadOnlyList<MemoryWindow> BuildMergedMemoryWindows(
        IChip chip,
        MemoryWindow[] externalMemoryWindows,
        List<string> errors)
    {
        if (externalMemoryWindows.Length == 0)
            return chip.MemoryWindows;

        bool is32Bit = chip.AddressBits == 32;
        ulong maxAddr = is32Bit ? uint.MaxValue : ulong.MaxValue;
        var merged = new List<MemoryWindow>(chip.MemoryWindows.Count + externalMemoryWindows.Length);
        merged.AddRange(chip.MemoryWindows);

        foreach (var w in externalMemoryWindows)
        {
            if (w is null)
            {
                errors.Add("ExternalMemoryWindows must not contain null entries.");
                continue;
            }
            if (string.IsNullOrWhiteSpace(w.Name))
            {
                errors.Add("External memory window Name must not be empty.");
                continue;
            }
            if (w.Size == 0UL)
            {
                errors.Add($"External memory window '{w.Name}' Size must be greater than 0.");
                continue;
            }
            if (w.Size > maxAddr ||
                w.CpuBase > maxAddr || (w.Size - 1UL) > maxAddr - w.CpuBase ||
                w.DmaBase > maxAddr || (w.Size - 1UL) > maxAddr - w.DmaBase)
            {
                errors.Add($"External memory window '{w.Name}' (CpuBase=0x{w.CpuBase:X}, Size=0x{w.Size:X}) exceeds addressable space.");
                continue;
            }
            const uint validAccessMask = (uint)MemoryAccess.ReadWriteExecute;
            if (w.Access == MemoryAccess.None || ((uint)w.Access & ~validAccessMask) != 0u)
            {
                errors.Add($"External memory window '{w.Name}' must declare valid non-zero MemoryAccess.");
                continue;
            }
            if (!Enum.IsDefined(w.CachePolicy) || w.CacheLineBytes > ushort.MaxValue)
            {
                errors.Add($"External memory window '{w.Name}' has invalid CachePolicy or CacheLineBytes.");
                continue;
            }
            if (w.CachePolicy != CachePolicy.None)
            {
                if (w.CacheLineBytes == 0u || !BitOperations.IsPow2(w.CacheLineBytes))
                {
                    errors.Add($"External memory window '{w.Name}' with CachePolicy.{w.CachePolicy} requires power-of-two CacheLineBytes.");
                    continue;
                }
                ulong cacheMask = (ulong)w.CacheLineBytes - 1UL;
                if (w.Size > maxAddr - w.CpuBase ||
                    (w.CpuBase + w.Size) > maxAddr - cacheMask)
                {
                    errors.Add($"External memory window '{w.Name}' cached span overflows {(is32Bit ? "32-bit" : "64-bit")} cache-line alignment.");
                    continue;
                }
            }
            else if (w.CacheLineBytes != 0u && !BitOperations.IsPow2(w.CacheLineBytes))
            {
                errors.Add($"External memory window '{w.Name}' CacheLineBytes ({w.CacheLineBytes}) must be 0 or a power of two.");
                continue;
            }

            ulong curEnd = w.CpuBase + (w.Size - 1UL);
            bool hasConflict = false;
            foreach (var prev in merged)
            {
                if (string.Equals(prev.Name.Trim(), w.Name.Trim(), StringComparison.OrdinalIgnoreCase))
                {
                    errors.Add($"External memory window '{w.Name}' duplicates existing memory window '{prev.Name}'.");
                    hasConflict = true;
                    break;
                }
                if (prev.Size > 0UL)
                {
                    ulong prevEnd = prev.CpuBase + (prev.Size - 1UL);
                    if (prev.CpuBase <= curEnd && w.CpuBase <= prevEnd)
                    {
                        errors.Add(
                            $"External memory window '{w.Name}' [0x{w.CpuBase:X8}, 0x{curEnd:X8}] overlaps memory window '{prev.Name}' [0x{prev.CpuBase:X8}, 0x{prevEnd:X8}].");
                        hasConflict = true;
                        break;
                    }
                }
            }

            if (!hasConflict)
                merged.Add(w);
        }

        if (merged.Count > 256)
        {
            errors.Add($"Total merged memory windows ({merged.Count}) exceed sanity limit (256).");
        }

        return merged.ToArray();
    }
}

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
    public IReadOnlyList<ValidationDiagnostic> Warnings { get; }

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
        IReadOnlyList<ValidationDiagnostic> warnings,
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
        Warnings = warnings;
        this.isValidated = isValidated;
    }

    public static HardwareProfile From(
        BoardDefinition mainBoard,
        IReadOnlyList<(BoardDefinition Board, string SourceFile)>? derivedBoards = null,
        string? boardId = null,
        string? linkerScript = null,
        SelectedProject? project = null,
        string? mainSourceFile = null,
        string? sourceRootDirectory = null)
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

        uint dcacheLineBytes = ChipCacheGeometry.ResolveDcacheLineBytes(mainPlatform.Chip, mainPlatform.MemoryWindows);
        var familyCapacities = new Dictionary<string, IReadOnlyDictionary<string, uint>>(StringComparer.OrdinalIgnoreCase);
        var defaultCapSrc = new SourceRef(effectiveMainSourceFile, nameof(FirmwareDecl.Capacity));
        var mainDevicesSrc = new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices));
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
        ValidateFirmwareSchemaCValues(mainPlatform, effectiveMainSourceFile, numericIdents, ctx);
        ValidateBoardCValues(mainPlatform, sourceRootDirectory, numericIdents, ctx);

        Dictionary<DriverRef, StructSchema?>? driverSchemas = null;
        Dictionary<FamilyRef, StructSchema?>? familySchemas = null;
        Dictionary<string, StructSchema?>? providerSchemas = null;
        try
        {
            driverSchemas = SchemaExtractor.BuildFirmwareDriverSchemas(mainPlatform);
            familySchemas = SchemaExtractor.BuildFirmwareFamilySchemas(mainPlatform);
            providerSchemas = SchemaExtractor.BuildFirmwareProviderSchemas(mainPlatform);
        }
        catch (InvalidDataException ex)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(
                ex,
                new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Devices)),
                sourceRootDirectory,
                ctx,
                "OSCFG_CONFIG_MISSING");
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
            DiagnosticFormatter.NormalizeDiagnosticException(
                ex,
                new SourceRef(effectiveMainSourceFile, nameof(BoardDefinition.Aliases)),
                sourceRootDirectory,
                ctx,
                "OSCFG_TOPOLOGY");
        }

        var requirements = DeriveRequirements(mainBoard, mainPlatform);
        var requiredSymbols = requirements
            .Where(r => r.Required)
            .Select(r => r.Symbol)
            .ToHashSet(StringComparer.Ordinal);
        bool firmwareRequiresDma = requiredSymbols.Contains("OS_DMA");
        var extraFirmwareSymbols = ExtractExtraFirmwareSymbols(mainPlatform, requiredSymbols);

        StorageLayoutBuilder.ValidateBoardDomainBudgets(
            mainPlatform,
            ctx,
            sourceRootDirectory,
            effectiveMainSourceFile);

        IReadOnlyDictionary<string, uint> GetCap(FamilyRef fam) =>
            familyCapacities.TryGetValue(fam.Name, out var cap) ? cap : EmptyCapacity;

        var storageLayout = StorageLayoutBuilder.BuildFirmwareStorageLayout(
            mainPlatform,
            GetCap);
        uint fwDeviceCapacity = ArenaBudgetEstimator.ComputeFirmwareDeviceCapacity(
            mainPlatform,
            GetCap);
        uint fwResourceCapacity = ArenaBudgetEstimator.ComputeFirmwareResourceCapacity(
            mainPlatform,
            fwDeviceCapacity);
        uint fwConfigArenaBytes = ArenaBudgetEstimator.ComputeFirmwareConfigArenaBytes(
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

        var loadedDerived = new List<LoadedDerivedBoard>();
        var dtbNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase) { "board" };

        if (derivedBoards != null)
        {
            foreach (var (dBoard, rawDerivedSource) in derivedBoards)
            {
                string dSource = DiagnosticFormatter.NormalizeSourceRef(
                    new SourceRef(rawDerivedSource ?? "derived.cs", nameof(BoardDefinition)),
                    sourceRootDirectory).File;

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
                ValidateBoardCValues(
                    dPlatform,
                    sourceRootDirectory,
                    numericIdents,
                    ctx);

                foreach (var dev in dPlatform.Devices)
                {
                    SourceRef devSrc = dPlatform.NormalizeSource(dev.Source);
                    if (!includedDrivers.Contains(dev.Driver))
                    {
                        ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                            $"{dev.Name} requires driver {dev.Driver.ConfigSymbol} ({dev.Driver.Compatible}), which is not included in main board {mainPlatform.BoardName}; add it to Firmware.AlsoSupport.");
                    }
                    else if (driverSchemas != null && driverSchemas.TryGetValue(dev.Driver, out var drvSchema))
                    {
                        SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                            drvSchema,
                            dev.HwConfig,
                            dev.Driver.ConfigType.Name,
                            devSrc,
                            $"{dev.Name}.HwConfig",
                            ctx);
                    }

                    if (familySchemas != null && familySchemas.TryGetValue(dev.Family, out var famSchema))
                    {
                        SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                            famSchema,
                            dev.FamilyConfig,
                            dev.Family.FamilyConfigType.Name,
                            devSrc,
                            $"{dev.Name}.FamilyConfig",
                            ctx);
                    }

                    int resIdx = 0;
                    foreach (var res in dev.Resources)
                    {
                        if (res is null || res.Provider is null)
                        {
                            resIdx++;
                            continue;
                        }
                        if (providerSchemas != null)
                        {
                            if (!providerSchemas.TryGetValue(res.Provider.Symbol, out var provSchema))
                            {
                                ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                                    $"{dev.Name}.Resources[{resIdx}] references provider '{res.Provider.Symbol}', which is not included in main board {mainPlatform.BoardName} firmware.");
                            }
                            else
                            {
                                SchemaExtractor.ValidateDerivedConfigAgainstSchema(
                                    provSchema,
                                    res.Config,
                                    res.Provider.ConfigType.Name,
                                    devSrc,
                                    $"{dev.Name}.Resources[{resIdx}]({res.Provider.Symbol})",
                                    ctx);
                            }
                        }
                        resIdx++;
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
                DiagnosticFormatter.NormalizeDiagnosticException(ex, fwObjSrc, sourceRootDirectory, ctx, "OSCFG_CLOCK_CONFLICT");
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
                    DiagnosticFormatter.NormalizeDiagnosticException(ex, dClockSrc, sourceRootDirectory, dClockCtx, "OSCFG_CLOCK_CONFLICT");
                }
                foreach (var diag in dClockCtx.Diagnostics)
                {
                    SourceRef normSrc = DiagnosticFormatter.NormalizeSourceRef(diag.Source, sourceRootDirectory);
                    string cleanDesc = DiagnosticFormatter.StripOscfgPrefix(diag.Description);
                    string cat = DiagnosticFormatter.NormalizeDiagnosticCategory(diag.Category, "OSCFG_CLOCK_CONFLICT");
                    if (diag.Severity == DiagnosticSeverity.Error)
                        ctx.Error(normSrc, cat, cleanDesc);
                    else
                        ctx.Warning(normSrc, cat, cleanDesc);
                }
            }
        }

        if (!ctx.HasErrors && mainPlatform.Firmware.Dtb.Size > 0)
        {
            byte[] firmwareFp = FirmwareFingerprintEmitter.ComputeBytes(
                mainPlatform, familyCapacities, driverCapacities, firmwareRequiresDma, extraFirmwareSymbols);
            ValidateDtbBudget(mainPlatform, mainPlatform.Firmware.Dtb, firmwareFp, effectiveMainSourceFile, sourceRootDirectory, ctx);
            foreach (var derived in loadedDerived)
                ValidateDtbBudget(derived.Platform, mainPlatform.Firmware.Dtb, firmwareFp, derived.SourceFile, sourceRootDirectory, ctx);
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
            ctx.Warnings,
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
            usedResources += (ulong)dev.Resources.Count();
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
                {
                    ctx.Error(devSrc, "OSCFG_CONFIG_MISSING",
                        $"Device '{dev.Name}' CRefStorage '{st.Name ?? "<empty>"}' must specify a non-empty name and non-zero byte length.");
                    continue;
                }

                uint align = st.Align == 0u ? 1u : st.Align;
                if (!BitOperations.IsPow2(align))
                {
                    ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                        $"Device '{dev.Name}' storage '{st.Name}' alignment ({st.Align}) must be a power of two.");
                    continue;
                }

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
                        if (win is null)
                        {
                            if (!validatedByBase)
                            {
                                ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                    $"Device '{dev.Name}' storage '{st.Name}' memory domain '{reqDomain}' was not found in chip/board memory windows.");
                            }
                        }
                        else if ((win.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                        {
                            if (!validatedByBase)
                            {
                                ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                    $"Device '{dev.Name}' storage '{st.Name}' memory domain '{win.Name}' is not read-write ({win.Access}).");
                            }
                        }
                        else if (defaultRamWin is not null &&
                                 !string.Equals(win.Name.Trim(), defaultRamWin.Name.Trim(), StringComparison.OrdinalIgnoreCase))
                        {
                            if (!validatedByBase)
                            {
                                ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                    $"Device '{dev.Name}' storage '{st.Name}' declares memory domain '{win.Name}', but static firmware storage pools reside in default .bss RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) without custom linker section placement.");
                            }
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
        ConfigRequirements.FirstOrDefault(r => r.Symbol == key)?.Sources ?? [];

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
        byte[] mainDtb = NuttXDtbEmitter.EmitDtb(MainPlatform, firmwareFp);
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
            byte[] dDtb = NuttXDtbEmitter.EmitDtb(derived.Platform, firmwareFp);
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
            return DiagnosticFormatter.NormalizeSourceRef(
                new SourceRef(mainSourceFile, nameof(BoardDefinition)),
                sourceRootDirectory).File;
        }

        try
        {
            if (mainBoard.Firmware.Dtb.Source is { File.Length: > 0 } dtbSrc)
                return DiagnosticFormatter.NormalizeSourceRef(dtbSrc, sourceRootDirectory).File;
        }
        catch { }

        try
        {
            if (mainBoard.Clock.Source is { File.Length: > 0 } clkSrc)
                return DiagnosticFormatter.NormalizeSourceRef(clkSrc, sourceRootDirectory).File;
        }
        catch { }

        try
        {
            var firstDev = mainBoard.GetDeclaredDevices()?.FirstOrDefault();
            if (firstDev?.Source is { File.Length: > 0 } devSrc)
                return DiagnosticFormatter.NormalizeSourceRef(devSrc, sourceRootDirectory).File;
        }
        catch { }

        return "board.cs";
    }

    private static void ValidateFirmwareSchemaCValues(
        NuttXPlatform mainPlatform,
        string mainSourceFile,
        Dictionary<string, (ulong Value, CIntKind Kind)> numericIdents,
        ValidationContext ctx)
    {
        var schemaSrc = new SourceRef(mainSourceFile, nameof(BoardDefinition.Firmware));
        foreach (var fam in mainPlatform.IncludedFamilies)
        {
            if (fam.ConfigSchema is { } famProto)
            {
                CValueValidator.ValidateCValue(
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
        foreach (var drv in mainPlatform.IncludedDrivers)
        {
            if (drv.ConfigSchema is { } drvProto)
            {
                CValueValidator.ValidateCValue(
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
        foreach (var prov in mainPlatform.Providers)
        {
            if (prov.ConfigSchema is { } provProto)
            {
                CValueValidator.ValidateCValue(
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

    private static void ValidateBoardCValues(
        NuttXPlatform platform,
        string? sourceRootDirectory,
        Dictionary<string, (ulong Value, CIntKind Kind)>? numericIdents,
        ValidationContext ctx)
    {
        var validDevices = new HashSet<IDeviceNode>(platform.Devices, ReferenceEqualityComparer.Instance);
        var validProviders = new Dictionary<string, IProviderNode>(StringComparer.Ordinal);
        foreach (var p in platform.Providers)
            validProviders.TryAdd(p.Symbol, p);

        SourceRef clkSrc = platform.NormalizeSource(
            platform.Clock.Source ?? new SourceRef(platform.SourceFile, nameof(BoardDefinition.Clock)));
        try
        {
            if (platform.Clock.Config is { } clkCfg)
            {
                CValueValidator.ValidateCValue(
                    clkCfg,
                    clkSrc,
                    "Clock.Config",
                    validDevices,
                    validProviders,
                    validStorage: null,
                    numericIdents,
                    ctx);
            }
        }
        catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(ex, clkSrc, sourceRootDirectory, ctx, "OSCFG_CONFIG_MISSING");
        }

        foreach (var dev in platform.Devices)
        {
            SourceRef devSrc = platform.NormalizeSource(dev.Source);
            var validStorage = new HashSet<StorageRequest>(dev.Storage, ReferenceEqualityComparer.Instance);
            try
            {
                CValueValidator.ValidateCValue(
                    dev.HwConfig,
                    devSrc,
                    $"{dev.Name}.HwConfig",
                    validDevices,
                    validProviders,
                    validStorage,
                    numericIdents,
                    ctx);
                CValueValidator.ValidateCValue(
                    dev.FamilyConfig,
                    devSrc,
                    $"{dev.Name}.FamilyConfig",
                    validDevices,
                    validProviders,
                    validStorage,
                    numericIdents,
                    ctx);
                int resIdx = 0;
                foreach (var res in dev.Resources)
                {
                    if (res is not null)
                    {
                        CValueValidator.ValidateCValue(
                            res.Config,
                            devSrc,
                            $"{dev.Name}.Resources[{resIdx}]",
                            validDevices,
                            validProviders,
                            validStorage,
                            numericIdents,
                            ctx);
                    }
                    resIdx++;
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException)
            {
                DiagnosticFormatter.NormalizeDiagnosticException(ex, devSrc, sourceRootDirectory, ctx, "OSCFG_CONFIG_MISSING");
            }
        }
    }

    private static void ValidateDtbBudget(
        IPlatform platform,
        DtbPartition partition,
        ReadOnlySpan<byte> firmwareFingerprint,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        try
        {
            byte[] dtb = PlatformDtbWriter.Write(platform, firmwareFingerprint);
            if ((ulong)dtb.Length > partition.Size)
            {
                SourceRef dtbSrc = DiagnosticFormatter.NormalizeSourceRef(
                    platform.IsDerived
                        ? new SourceRef(sourceFile, nameof(BoardDefinition.Devices))
                        : partition.Source ?? new SourceRef(sourceFile, nameof(FirmwareDecl.Dtb)),
                    sourceRootDirectory);
                ctx.Error(dtbSrc,
                    "OSCFG_CONFIG_MISSING",
                    $"DTB for '{platform.BoardName}' ({dtb.Length} bytes) exceeds Firmware.Dtb partition size ({partition.Size} bytes).");
            }
        }
        catch (InvalidDataException ex)
        {
            DiagnosticFormatter.NormalizeDiagnosticException(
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

    private static bool DeviceUsesDma(IDeviceNode d) =>
        d is IDmaTransportNode { UsesDmaTransport: true } ||
        (d is IExtraConfigNode extra && extra.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true) ||
        d.Resources.Any(r => r?.Provider?.Kind == ResourceKind.Dma);

    private static List<ConfigRequirement> DeriveRequirements(BoardDefinition mainBoard, IPlatform mainPlatform)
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
            string devSrc = $"{d.Source.File}:{d.Source.Member} ({d.Name})";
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

        for (int i = 0; i < mainBoard.Firmware.AlsoSupport.Count; i++)
        {
            var sup = mainBoard.Firmware.AlsoSupport[i];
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

public static class BoardProfiles
{
    private const string BoardSummarySource = "nuttx/tools/CSConfig/Hosts/NuttX/BoardProfiles.cs";
    private const string HardwareSymbolsSource = "nuttx/tools/CSConfig/Hosts/NuttX/DeviceTreeSymbols.cs";

    public static IReadOnlyList<(string Symbol, string LogicalSource)> DiscoverPromptlessDriverSymbols(
        string? repoRoot,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null) =>
        NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(repoRoot, selectedModuleRoots);

    public static ConvertedConfig LoadBoard(
        string sourceRoot,
        string boardConfig,
        HardwareProfile? hardware = null,
        ConfigModule[]? selected = null,
        string? baseline = null) =>
        LoadBoard(sourceRoot, boardConfig, selected, baseline, hardware, extraModuleRoots: null);

    internal static ConvertedConfig LoadBoard(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        string? baselinePath,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots = null)
    {
        if (profile != null)
        {
            LoadedBaseline? loadedBaseline = null;
            if (baselinePath != null)
            {
                ConvertedConfig.ValidateUserFilePath(baselinePath);
                loadedBaseline = NuttXConfigExporter.Instance.ReadBaseline(baselinePath, normalizeHostBaseline: true);
            }
            return LoadBoardCore(sourceRoot, boardConfig, selected, profile, extraModuleRoots, loadedBaseline);
        }

        // sim configs share the same compiled architecture and board declarations.
        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Select a board with a device-tree author or sim:<config>.");
        string path = baselinePath ?? Path.Combine(sourceRoot, "boards", "sim", "sim", "sim", "configs", parts[1], "defconfig");
        if (!File.Exists(path)) throw new FileNotFoundException($"No defconfig for {boardConfig}: {path}");

        var simBaseline = NuttXConfigExporter.Instance.ReadBaseline(path, normalizeHostBaseline: false);
        return LoadBoardCore(sourceRoot, boardConfig, selected, profile: null, extraModuleRoots, simBaseline);
    }

    internal static ConvertedConfig LoadBoardWithInMemoryBaseline(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots,
        IReadOnlyDictionary<string, System.Text.Json.JsonElement>? baselineValues,
        IReadOnlyDictionary<string, string>? baselineChoices)
    {
        var values = new Dictionary<string, System.Text.Json.JsonElement>(StringComparer.Ordinal);
        if (baselineValues != null)
        {
            foreach (var (k, v) in baselineValues)
                values[k] = v;
        }
        if (profile != null)
            NuttXConfigExporter.NormalizeHostBaselineJson(values);

        var loaded = new LoadedBaseline(
            Values: null,
            RawSettings: null,
            Choices: baselineChoices,
            JsonValues: values,
            ValuesAreDecoded: true,
            EnforceHardwareLocks: profile != null);
        return LoadBoardCore(sourceRoot, boardConfig, selected, profile, extraModuleRoots, loaded);
    }

    private static ConvertedConfig LoadBoardCore(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots,
        LoadedBaseline? loadedBaseline)
    {
        var mountPrefixes = new Dictionary<ConfigMount, string>
        {
            [ConfigMount.Applications] = "apps/"
        };
        var mountFallbackSources = new Dictionary<ConfigMount, string>
        {
            [ConfigMount.ExternalKernel] = "nuttx/dummy/CSConfig.cs",
            [ConfigMount.ExternalApplications] = "nuttx/dummy/CSConfig.cs"
        };

        if (profile != null)
        {
            if (!boardConfig.StartsWith(profile.BoardId + ":", StringComparison.Ordinal))
                throw new InvalidDataException($"Board {profile.BoardId} does not match configuration {boardConfig}.");

            string boardIdentity = boardConfig.Replace(':', '/');
            var boardModule = CreateHardwareModule(profile);
            string candidateRepoRoot = Path.GetFullPath(Path.Combine(sourceRoot, ".."));
            string? scanRepoRoot = Directory.Exists(Path.Combine(candidateRepoRoot, "nuttx")) ? candidateRepoRoot : sourceRoot;
            var promptlessDrivers = NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(scanRepoRoot, extraModuleRoots);
            var facts = NuttXHardwareLoader.CreateFacts(profile, promptlessDrivers);

            if (selected != null)
            {
                return ConvertedConfig.Load(new SidecarLoadOptions
                {
                    EntrySource = "nuttx/CSConfig.cs",
                    PrecompiledModules = selected,
                    BaselineSettings = loadedBaseline?.Values,
                    BaselineRawSettings = loadedBaseline?.RawSettings,
                    BaselineJsonValues = loadedBaseline?.JsonValues,
                    BaselineChoices = loadedBaseline?.Choices,
                    BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
                    EnforceHardwareLocksOnBaseline = loadedBaseline?.EnforceHardwareLocks ?? false,
                    ProfileIdentity = boardIdentity,
                    CaptureDefaultsAsBaselineIfEmpty = loadedBaseline == null,
                    HardwareFacts = facts,
                    SymbolFormat = NuttXSymbolFormat.Instance,
                    OriginResolver = NuttXSourceOriginMapper.Instance,
                    MountPrefixes = mountPrefixes,
                    MountFallbackSources = mountFallbackSources,
                    AdditionalModules = [boardModule],
                    AdditionalRootSources = [BoardSummarySource],
                    AdditionalRootPrefixes = ["modules/"],
                    HardwareSummarySource = BoardSummarySource,
                    HardwareSymbolsSource = HardwareSymbolsSource
                });
            }

            string repoRoot = Path.GetFullPath(Path.Combine(sourceRoot, ".."));
            return ConvertedConfig.Load(new SidecarLoadOptions
            {
                EntrySource = "nuttx/CSConfig.cs",
                Roots = NuttXSidecarProvider.CreateRepoRoots(repoRoot),
                ExternalSymbolsPath = NuttXSidecarProvider.GetExternalSymbolsPath(repoRoot),
                BaselineSettings = loadedBaseline?.Values,
                BaselineRawSettings = loadedBaseline?.RawSettings,
                BaselineJsonValues = loadedBaseline?.JsonValues,
                BaselineChoices = loadedBaseline?.Choices,
                BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
                EnforceHardwareLocksOnBaseline = loadedBaseline?.EnforceHardwareLocks ?? false,
                ProfileIdentity = boardIdentity,
                CaptureDefaultsAsBaselineIfEmpty = loadedBaseline == null,
                HardwareFacts = facts,
                SymbolFormat = NuttXSymbolFormat.Instance,
                OriginResolver = NuttXSourceOriginMapper.Instance,
                MountPrefixes = mountPrefixes,
                MountFallbackSources = mountFallbackSources,
                DirectoryMenuTitles = NuttXSourceOriginMapper.Instance.GetDirectoryMenuTitles(),
                DirectoryMenuSource = NuttXSourceOriginMapper.Instance.DirectoryMenuSource,
                AdditionalModules = [boardModule],
                AdditionalRootSources = [BoardSummarySource],
                AdditionalRootPrefixes = ["modules/"],
                HardwareSummarySource = BoardSummarySource,
                HardwareSymbolsSource = HardwareSymbolsSource
            });
        }

        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Select a board with a device-tree author or sim:<config>.");

        string simIdentity = "sim/" + parts[1];
        void ValidateSimInvariants(Func<string, string> readSymbol)
        {
            if (readSymbol("ARCH") != "sim" || readSymbol("ARCH_CHIP") != "sim" ||
                readSymbol("ARCH_BOARD") != "sim" || readSymbol("BASE_DEFCONFIG") != simIdentity)
                throw new ArgumentException($"This workspace is configured for {simIdentity}.");
        }

        if (selected != null)
        {
            return ConvertedConfig.Load(new SidecarLoadOptions
            {
                EntrySource = "nuttx/CSConfig.cs",
                PrecompiledModules = selected,
                BaselineSettings = loadedBaseline?.Values,
                BaselineRawSettings = loadedBaseline?.RawSettings,
                BaselineJsonValues = loadedBaseline?.JsonValues,
                BaselineChoices = loadedBaseline?.Choices,
                BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
                EnforceHardwareLocksOnBaseline = false,
                ProfileIdentity = simIdentity,
                SymbolFormat = NuttXSymbolFormat.Instance,
                OriginResolver = NuttXSourceOriginMapper.Instance,
                MountPrefixes = mountPrefixes,
                MountFallbackSources = mountFallbackSources,
                AdditionalRootPrefixes = ["modules/"],
                ValidateInvariants = ValidateSimInvariants
            });
        }

        string simRepoRoot = Path.GetFullPath(Path.Combine(sourceRoot, ".."));
        return ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = "nuttx/CSConfig.cs",
            Roots = NuttXSidecarProvider.CreateRepoRoots(simRepoRoot),
            ExternalSymbolsPath = NuttXSidecarProvider.GetExternalSymbolsPath(simRepoRoot),
            BaselineSettings = loadedBaseline?.Values,
            BaselineRawSettings = loadedBaseline?.RawSettings,
            BaselineJsonValues = loadedBaseline?.JsonValues,
            BaselineChoices = loadedBaseline?.Choices,
            BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
            EnforceHardwareLocksOnBaseline = false,
            ProfileIdentity = simIdentity,
            SymbolFormat = NuttXSymbolFormat.Instance,
            OriginResolver = NuttXSourceOriginMapper.Instance,
            MountPrefixes = mountPrefixes,
            MountFallbackSources = mountFallbackSources,
            DirectoryMenuTitles = NuttXSourceOriginMapper.Instance.GetDirectoryMenuTitles(),
            DirectoryMenuSource = NuttXSourceOriginMapper.Instance.DirectoryMenuSource,
            AdditionalRootPrefixes = ["modules/"],
            ValidateInvariants = ValidateSimInvariants
        });
    }

    internal static ConfigModule CreateHardwareModule(HardwareProfile profile)
    {
        return new ConfigModule(BoardSummarySource, menu =>
        {
            menu.Menu($"{profile.BoardId} hardware and boot configuration", section =>
            {
                foreach (var node in profile.MainPlatform.Devices)
                    section.Comment($"{node.Name} ({node.Driver.Compatible}) — {node.Family.Name}");

                foreach (var req in profile.ConfigRequirements)
                {
                    if (!req.Required)
                        continue;
                    string sym = req.Symbol;
                    section.Config<bool>(sym);
                    AuthorBranches.Run(section, () => new Symbol<bool>(sym).Value = true);
                }
            });
        });
    }
}
