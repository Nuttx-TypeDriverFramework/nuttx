using System.Numerics;
using System.Reflection;
using CSConfig.Codegen;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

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
                                ? policy.Source.Normalize(sourceRootDirectory)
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
                        ? dev.Source.Normalize(sourceRootDirectory)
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
        src.Normalize(sourceRootDirectory);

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
        using var _ = FamilyDmaValidation.UsePlatformValidationScope(Chip, MemoryWindows);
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
                d.Validate(localCtx);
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
