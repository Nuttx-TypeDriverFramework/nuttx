using System.Numerics;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

internal sealed class NuttXPlatform : IPlatform
{
    private readonly BoardPlatform inner;

    public string BoardName => inner.BoardName;
    public bool IsDerived => inner.IsDerived;
    public bool IsCompiled => inner.IsCompiled;
    public string SourceFile => inner.SourceFile;
    public SourceRef? Source => inner.Source;
    internal bool IsValidated { get; set; }
    internal bool HasAliasErrors { get; private set; }
    public IChip Chip => inner.Chip;
    public IClockPlan Clock => inner.Clock;
    public FirmwareDecl Firmware => inner.Firmware;
    public IReadOnlyList<IDeviceNode> Devices => inner.Devices;
    public IReadOnlyList<IProviderNode> Providers => inner.Providers;
    public IReadOnlyList<MemoryWindow> MemoryWindows => inner.MemoryWindows;
    public Aliases Aliases => inner.Aliases;
    public Chosen Chosen => inner.Chosen;
    public IReadOnlyList<DriverRef> IncludedDrivers => inner.IncludedDrivers;
    public IReadOnlyList<FamilyRef> IncludedFamilies => inner.IncludedFamilies;
    internal IReadOnlyList<DriverRef> UsedDrivers => inner.UsedDrivers;
    internal IReadOnlyDictionary<IDeviceNode, IDeviceNode> OriginalToBoundMap => inner.OriginalToBoundMap;

    private NuttXPlatform(BoardPlatform inner)
    {
        this.inner = inner;
    }

    internal static NuttXPlatform? TryCreate(
        BoardDefinition board,
        bool isDerived,
        string sourceFile,
        string? sourceRootDirectory,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(board);
        ArgumentNullException.ThrowIfNull(ctx);

        BoardPlatform? core = BoardPlatform.TryCreate(
            board,
            isDerived,
            sourceFile,
            sourceRootDirectory,
            ctx,
            RunPhaseB3FamilyCompilation);

        return core is null ? null : new NuttXPlatform(core);
    }

    internal static IReadOnlyList<IDeviceNode> RunFamilyDeviceCompilers(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        Func<IReadOnlyList<IDeviceNode>, IReadOnlyDictionary<IDeviceNode, IDeviceNode>, ValidationContext, IReadOnlyList<IDeviceNode>> remap,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(compileCtx);
        ArgumentNullException.ThrowIfNull(remap);
        ArgumentNullException.ThrowIfNull(ctx);

        IReadOnlyList<IDeviceNode> current = devices;
        foreach (var pkg in NuttXFamilyRegistry.All)
        {
            int errorsBefore = ctx.Errors.Count;
            IReadOnlyList<IDeviceNode> compiledDevices = pkg.CompilePlatformDevices(
                current,
                compileCtx,
                ctx);
            if (!ReferenceEquals(compiledDevices, current))
                current = compiledDevices.ToArray();
            if (ctx.Errors.Count > errorsBefore)
                return current;

            if (compileCtx.HasPendingReplacements)
            {
                var replacements = compileCtx.ConsumeReplacements();
                IReadOnlyList<IDeviceNode> remapped = remap(current, replacements, ctx);
                if (!ReferenceEquals(remapped, current))
                    current = remapped.ToArray();
                if (ctx.Errors.Count > errorsBefore)
                    return current;
            }
        }

        return current;
    }

    private static IReadOnlyList<IDeviceNode> RunPhaseB3FamilyCompilation(
        IReadOnlyList<IDeviceNode> devices,
        PlatformTransformContext transformCtx,
        ValidationContext ctx)
    {
        var compileCtx = new PlatformCompileContext(
            transformCtx.Chosen,
            transformCtx.Aliases,
            transformCtx.BoardName,
            transformCtx.IsDerived,
            transformCtx.SourceFile,
            transformCtx.SourceRootDirectory);

        int errorsBefore = ctx.Errors.Count;
        IReadOnlyList<IDeviceNode> current = RunFamilyDeviceCompilers(
            devices,
            compileCtx,
            transformCtx.Remap,
            ctx);
        if (ctx.Errors.Count > errorsBefore)
            return current;

        if (transformCtx.Chosen.Policies is { Count: > 0 } policies)
        {
            var chosenSrc = new SourceRef(transformCtx.SourceFile, nameof(BoardDefinition.Chosen))
                .Normalize(transformCtx.SourceRootDirectory);
            foreach (var policy in policies)
            {
                if (!compileCtx.IsPolicyHandled(policy))
                {
                    SourceRef polSrc = policy.Source is { File.Length: > 0 }
                        ? policy.Source.Normalize(transformCtx.SourceRootDirectory)
                        : chosenSrc;
                    ctx.Error(polSrc, "OSCFG_TOPOLOGY",
                        $"Unrecognized Chosen policy of type '{policy.GetType().Name}'.");
                }
            }
        }

        return current;
    }

    internal SourceRef NormalizeSource(SourceRef src) => inner.NormalizeSource(src);

    internal SourceRef NormalizeDeviceSource(IDeviceNode device) => inner.NormalizeDeviceSource(device);

    public void Validate(ValidationContext ctx) =>
        ValidateCore(ctx, preserveClaims: false, firmwareRequiresDmaOverride: null, manualHeapWindowsOverride: null);

    internal void Validate(ValidationContext ctx, bool firmwareRequiresDma, IReadOnlyList<string>? manualHeapWindows = null) =>
        ValidateCore(ctx, preserveClaims: false, firmwareRequiresDmaOverride: firmwareRequiresDma, manualHeapWindowsOverride: manualHeapWindows);

    internal void ValidateInto(ValidationContext ctx) =>
        ValidateCore(ctx, preserveClaims: true, firmwareRequiresDmaOverride: null, manualHeapWindowsOverride: null);

    private void ValidateCore(
        ValidationContext ctx,
        bool preserveClaims,
        bool? firmwareRequiresDmaOverride,
        IReadOnlyList<string>? manualHeapWindowsOverride)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        HasAliasErrors = false;

        var boardCtx = new ValidationContext();
        if (preserveClaims)
            boardCtx.ImportClaimsFrom(ctx);

        var boardSource = new SourceRef(SourceFile, nameof(BoardDefinition));
        var chipSource = new SourceRef(SourceFile, nameof(BoardDefinition.Chip));
        bool effectiveFirmwareRequiresDma = firmwareRequiresDmaOverride ?? HardwareProfile.PlatformRequiresDma(this);
        IReadOnlyList<string> effectiveManualHeapWindows = manualHeapWindowsOverride ?? Firmware.ManualHeapWindows;

        using (FamilyDmaValidation.UsePlatformValidationScope(Chip, MemoryWindows))
        {
            inner.ValidateInto(boardCtx, checkAliasTargetSupport: false);
            HasAliasErrors = inner.HasAliasErrors;

            foreach (var fam in IncludedFamilies)
            {
                if (!AliasCollector.IsSupportedFamilyName(fam.Name))
                {
                    boardCtx.Error(new SourceRef(SourceFile, nameof(BoardDefinition.Devices)), "OSCFG_TOPOLOGY",
                        $"Unsupported peripheral family '{fam.Name}'.");
                }
            }

            try
            {
                foreach (var pkg in NuttXFamilyRegistry.All)
                {
                    pkg.ValidateBoard(this, boardCtx);
                }
            }
            catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
            {
                HardwareDiagnostics.NormalizeDiagnosticException(ex, boardSource, inner.SourceRootDirectory, boardCtx);
            }

            ValidateStorageDomainHeapBacking(
                this,
                inner.GetDevicesInValidationOrder(),
                effectiveFirmwareRequiresDma,
                isOverlay: false,
                effectiveManualHeapWindows,
                boardCtx,
                SourceFile,
                inner.SourceRootDirectory);

            ValidateDmaRegionBudgets(this, boardCtx, chipSource, inner.SourceRootDirectory, effectiveManualHeapWindows);
        }

        var byName = new Dictionary<string, IDeviceNode>(StringComparer.Ordinal);
        foreach (var d in inner.GetDevicesInValidationOrder())
        {
            if (CValueValidation.IsValidIdentifier(d.Name))
                byName.TryAdd(d.Name, d);
        }

        var aliasSource = new SourceRef(SourceFile, nameof(BoardDefinition.Aliases));
        var seenRawAliases = new HashSet<string>(StringComparer.Ordinal);
        var seenSnakeAliases = new Dictionary<string, string>(StringComparer.Ordinal);
        int aliasErrorsBefore = boardCtx.Errors.Count;
        foreach (var entry in Aliases)
        {
            if (entry is null || string.IsNullOrWhiteSpace(entry.Name) || !seenRawAliases.Add(entry.Name))
                continue;

            SourceRef entrySrc = entry.Source is { File.Length: > 0 } ? NormalizeSource(entry.Source) : aliasSource;
            string alias = entry.Name;
            string target = entry.Target;

            if (HardwareDiagnostics.IsValidAliasName(alias))
            {
                string snake = AliasCollector.ToSnakeIdentifier(alias);
                if (!CValueValidation.IsValidIdentifier(snake))
                {
                    boardCtx.Error(entrySrc, "OSCFG_TOPOLOGY",
                        $"Alias '{alias}' produces invalid C identifier '{snake}'.");
                }
                else if (!seenSnakeAliases.TryAdd(snake, alias))
                {
                    boardCtx.Error(entrySrc, "OSCFG_TOPOLOGY",
                        $"Alias '{alias}' collides with alias '{seenSnakeAliases[snake]}' on C identifier 'g_os_alias_{snake}'.");
                }
            }

            if (!string.IsNullOrWhiteSpace(target) &&
                byName.TryGetValue(target, out var aliasTargetDev) &&
                !aliasTargetDev.SupportsAlias)
            {
                string famNote = NoneFamily.IsNoneFamily(aliasTargetDev.Family)
                    ? $"family '{NoneFamily.Ref.Name}' (OS_FAMILY_NONE, SupportsAlias=false)"
                    : $"family '{aliasTargetDev.Family.Name}' (SupportsAlias=false)";
                boardCtx.Error(entrySrc, "OSCFG_ALIAS",
                    $"Alias '{alias}' cannot bind to device '{target}' with {famNote}.");
            }
        }
        if (boardCtx.Errors.Count > aliasErrorsBefore)
            HasAliasErrors = true;

        var chosenSource = NormalizeSource(Chosen.Source ?? new SourceRef(SourceFile, nameof(BoardDefinition.Chosen)));
        if (!string.IsNullOrWhiteSpace(Chosen.Console) &&
            byName.TryGetValue(Chosen.Console, out var consoleDev) &&
            (!NuttXFamilyRegistry.TryGetPackage(consoleDev.Family, out var consolePkg) ||
             !consolePkg.SupportsConsole ||
             string.IsNullOrWhiteSpace(consolePkg.ConsoleOpsSymbol)))
        {
            boardCtx.Error(chosenSource, "OSCFG_TOPOLOGY",
                $"Chosen console device '{Chosen.Console}' on board '{BoardName}' has family '{consoleDev.Family.Name}', which does not support /dev/console transport.");
        }

        if (!IsDerived)
        {
            ValidateMainBoardFirmwareDecl(byName, seenSnakeAliases, boardCtx);
        }

        HardwareDiagnostics.ForwardNormalizedDiagnostics(boardCtx, ctx, inner.SourceRootDirectory);

        if (preserveClaims)
            ctx.ImportClaimsFrom(boardCtx);
    }

    private void ValidateMainBoardFirmwareDecl(
        IReadOnlyDictionary<string, IDeviceNode> byName,
        Dictionary<string, string> seenSnakeAliases,
        ValidationContext ctx)
    {
        var normalizedPartition = Firmware.Dtb with
        {
            Source = NormalizeSource(Firmware.Dtb.Source ?? new SourceRef(SourceFile, nameof(FirmwareDecl.Dtb)))
        };
        FlashLayoutValidator.ValidateDtbPartition(Chip, normalizedPartition, SourceFile, ctx);

        var usedSet = new HashSet<DriverRef>(UsedDrivers);
        foreach (var sup in Firmware.AlsoSupport)
        {
            var supSrc = NormalizeSource(sup.Source ?? new SourceRef(SourceFile, nameof(FirmwareDecl.AlsoSupport)));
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
        int optAliasErrorsBefore = ctx.Errors.Count;
        foreach (var (optAlias, optFamily) in Firmware.OptionalAliases)
        {
            if (string.IsNullOrWhiteSpace(optAlias))
            {
                ctx.Error(optSrc, "OSCFG_TOPOLOGY", "Optional alias name must not be empty.");
                continue;
            }
            if (!HardwareDiagnostics.IsValidAliasName(optAlias))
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
            else if (byName.ContainsKey(optAlias))
            {
                ctx.Error(optSrc, "OSCFG_CONFLICT",
                    $"Optional alias '{optAlias}' collides with base board device '{optAlias}'; use Alias.Optional(\"{optAlias}\", \"{optAlias}\") in Aliases or rename the device/alias.");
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
        if (ctx.Errors.Count > optAliasErrorsBefore)
            HasAliasErrors = true;

        var manualHeapSrc = new SourceRef(SourceFile, nameof(FirmwareDecl.ManualHeapWindows));
        MemoryWindow? defaultRamWin = StorageLayoutBuilder.ResolveDefaultRamWindow(Chip, Chip.MemoryWindows);
        var seenManualHeaps = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var rawName in Firmware.ManualHeapWindows)
        {
            if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(rawName, out string? trimmed, out string? utf8Err) ||
                trimmed is null)
            {
                ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                    utf8Err is not null
                        ? $"Firmware.ManualHeapWindows entry {utf8Err}"
                        : "Firmware.ManualHeapWindows entries must not be null or empty.");
                continue;
            }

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
            else if (StorageLayoutBuilder.OverlapsDefaultRamRange(Chip, match, defaultRamWin))
            {
                ctx.Error(manualHeapSrc, "OSCFG_DMA_DOMAIN",
                    $"Firmware.ManualHeapWindows entry '{trimmed}' cannot reference default kernel RAM window '{match.Name}' (always managed by KRN_HEAP).");
            }
        }
    }

    internal static string[] ResolveCanonicalManualHeapWindows(IPlatform platform)
    {
        ArgumentNullException.ThrowIfNull(platform);
        var rawEntries = platform.Firmware?.ManualHeapWindows;
        if (rawEntries is null || rawEntries.Count == 0)
            return [];

        var windowsByName = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        if (platform.MemoryWindows is not null)
        {
            foreach (var w in platform.MemoryWindows)
            {
                if (w is not null &&
                    CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(w.Name, out string? winName, out _) &&
                    winName is not null)
                {
                    windowsByName.TryAdd(winName, winName);
                }
            }
        }
        if (platform.Chip?.MemoryWindows is not null)
        {
            foreach (var w in platform.Chip.MemoryWindows)
            {
                if (w is not null &&
                    CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(w.Name, out string? winName, out _) &&
                    winName is not null)
                {
                    windowsByName.TryAdd(winName, winName);
                }
            }
        }

        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var resolved = new List<string>(rawEntries.Count);
        foreach (var raw in rawEntries)
        {
            if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(raw, out string? trimmed, out string? utf8Err))
                throw new InvalidDataException($"OSCFG_DMA_DOMAIN: Firmware.ManualHeapWindows entry {utf8Err}");
            if (trimmed is null)
                throw new InvalidDataException("OSCFG_DMA_DOMAIN: Firmware.ManualHeapWindows entries must not be null or empty.");
            string canonical = windowsByName.TryGetValue(trimmed, out string? knownName)
                ? knownName
                : trimmed;
            if (seen.Add(canonical))
                resolved.Add(canonical);
        }

        resolved.Sort(StringComparer.Ordinal);
        return [.. resolved];
    }

    internal static ulong ComputeBudgetCostBytes(
        ulong reqBytes,
        ulong reqAlign,
        uint cacheLineBytes,
        int addressBits)
    {
        const ulong HeapChunkHeaderOverhead = 32UL;
        ulong ptrAlign = (ulong)Math.Max(4, addressBits / 8);
        ulong effAlign = Math.Max(ptrAlign, Math.Max(cacheLineBytes, reqAlign));
        if (!BitOperations.IsPow2(effAlign))
            effAlign = BitOperations.RoundUpToPowerOf2(effAlign);
        ulong alignedBytes = checked(((reqBytes + effAlign - 1UL) / effAlign) * effAlign);
        return checked(alignedBytes + HeapChunkHeaderOverhead);
    }

    internal static HashSet<string> BuildValidManualHeapWindowSet(IEnumerable<string>? manualHeapWindows)
    {
        var set = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (manualHeapWindows is null)
            return set;

        foreach (var raw in manualHeapWindows)
        {
            if (CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(raw, out string? trimmed, out _) &&
                trimmed is not null)
            {
                set.Add(trimmed);
            }
        }

        return set;
    }

    internal static (
        List<(int OriginalIndex, MemoryWindow Window)> AutoWindows,
        Dictionary<string, int> AutoIndexByName,
        List<MemoryWindow> ManualWindows) ClassifyOnChipDmaWindows(
        IChip? chip,
        IReadOnlyList<string>? manualHeapWindows)
    {
        var autoWindows = new List<(int OriginalIndex, MemoryWindow Window)>();
        var autoIndexByName = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        var manualWindows = new List<MemoryWindow>();
        if (chip?.MemoryWindows is not { Count: > 0 } chipWindows)
            return (autoWindows, autoIndexByName, manualWindows);

        MemoryWindow? defaultRamWindow = StorageLayoutBuilder.ResolveDefaultRamWindow(chip, chipWindows);
        var manualWindowNames = BuildValidManualHeapWindowSet(manualHeapWindows);

        for (int i = 0; i < chipWindows.Count; i++)
        {
            var w = chipWindows[i];
            if (w is null ||
                w.Size == 0UL ||
                (w.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite ||
                w.MasterMask == 0UL)
            {
                continue;
            }

            if (StorageLayoutBuilder.OverlapsDefaultRamRange(chip, w, defaultRamWindow))
                continue;

            if (manualWindowNames.Contains(w.Name.Trim()))
            {
                manualWindows.Add(w);
            }
            else
            {
                autoIndexByName.TryAdd(w.Name.Trim(), autoWindows.Count);
                autoWindows.Add((i, w));
            }
        }

        return (autoWindows, autoIndexByName, manualWindows);
    }

    internal static void ValidateStorageDomainHeapBacking(
        IPlatform contextPlatform,
        IEnumerable<IDeviceNode> devices,
        bool firmwareRequiresDma,
        bool isOverlay,
        IReadOnlyList<string> manualHeapWindows,
        ValidationContext ctx,
        string fallbackSourceFile,
        string? sourceRootDirectory)
    {
        ArgumentNullException.ThrowIfNull(contextPlatform);
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(ctx);

        if (contextPlatform.MemoryWindows.Count == 0)
            return;

        MemoryWindow? defaultRamWin = StorageLayoutBuilder.ResolveDefaultRamWindow(
            contextPlatform.Chip,
            contextPlatform.MemoryWindows);

        var allByName = new Dictionary<string, MemoryWindow>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in contextPlatform.MemoryWindows)
            allByName.TryAdd(w.Name.Trim(), w);

        var onChipNames = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var w in contextPlatform.Chip.MemoryWindows)
            onChipNames.Add(w.Name.Trim());

        var manualNames = BuildValidManualHeapWindowSet(manualHeapWindows);

        foreach (var dev in devices)
        {
            if (dev is null)
                continue;

            SourceRef devSrc = (dev.Source ?? new SourceRef(fallbackSourceFile, dev.Name)).Normalize(sourceRootDirectory);
            bool reportedDefaultRamRo = false;
            var reportedDomains = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            var storages = StorageLayoutBuilder.CollectUniqueDeviceCRefStorages(dev);
            foreach (var st in storages)
            {
                if (st is null ||
                    string.IsNullOrWhiteSpace(st.Name) ||
                    !CValueValidation.TryValidateSingleLineStrictUtf8(st.Name, out _) ||
                    st.Bytes == 0u)
                {
                    continue;
                }

                uint align = st.Align == 0u ? 1u : st.Align;
                if (!BitOperations.IsPow2(align))
                    continue;

                if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(st.MemoryDomain, out string? reqDomain, out _))
                    continue; // Already reported as OSCFG_CONFIG_MISSING by BoardPlatform.ValidateDeviceValues.

                if (reqDomain is null)
                {
                    if (defaultRamWin is not null &&
                        (defaultRamWin.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite &&
                        !reportedDefaultRamRo)
                    {
                        reportedDefaultRamRo = true;
                        bool alreadyReportedDefault = ctx.Errors.Any(e =>
                            e.Category == "OSCFG_DMA_DOMAIN" &&
                            e.Description.Contains($"'{dev.Name}'", StringComparison.Ordinal) &&
                            e.Description.Contains($"'{defaultRamWin.Name}'", StringComparison.Ordinal));
                        if (!alreadyReportedDefault)
                        {
                            ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                                $"Device '{dev.Name}' storage '{st.Name}' default RAM window '{defaultRamWin.Name}' (0x{defaultRamWin.CpuBase:x8}) is not read-write ({defaultRamWin.Access}).");
                        }
                    }
                    continue;
                }

                if (!allByName.TryGetValue(reqDomain, out var win))
                    continue; // Already reported by BoardPlatform.ValidateDeviceValues.

                string winName = win.Name.Trim();
                if (!isOverlay && !onChipNames.Contains(winName))
                    continue; // External-window rejection already reported by BoardPlatform.ValidateDeviceValues.

                if ((win.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                    continue; // Non-RW rejection already reported by BoardPlatform.ValidateDeviceValues.

                bool isDefaultRam = StorageLayoutBuilder.OverlapsDefaultRamRange(
                    contextPlatform.Chip, win, defaultRamWin);
                if (isDefaultRam)
                    continue;

                if (!reportedDomains.Add(winName))
                    continue;

                bool alreadyReportedForDev = ctx.Errors.Any(e =>
                    e.Category == "OSCFG_DMA_DOMAIN" &&
                    e.Description.Contains($"'{dev.Name}'", StringComparison.Ordinal) &&
                    e.Description.Contains($"'{winName}'", StringComparison.Ordinal));
                if (alreadyReportedForDev)
                    continue;

                if (win.MasterMask == 0UL)
                {
                    ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                        $"Device '{dev.Name}' storage '{st.Name}' memory domain '{win.Name}' is CPU-only (MasterMask=0x0) and has no dynamic heap backing.");
                    continue;
                }

                if (!firmwareRequiresDma)
                {
                    ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                        $"Device '{dev.Name}' storage '{st.Name}' memory domain '{win.Name}' requires OS_DMA (non-default memory domains are only heap-backed when OS_DMA is enabled).");
                    continue;
                }

                if (!isOverlay && manualNames.Contains(winName))
                {
                    ctx.Error(devSrc, "OSCFG_DMA_DOMAIN",
                        $"Device '{dev.Name}' storage '{st.Name}' memory domain '{win.Name}' is listed in Firmware.ManualHeapWindows and is not heap-backed during base/derived DTB decode.");
                }
            }
        }
    }

    internal static void ValidateDmaRegionBudgets(
        IPlatform platform,
        ValidationContext ctx,
        SourceRef chipSource,
        string? sourceRootDirectory,
        IReadOnlyList<string>? manualHeapWindowsOverride = null)
    {
        var budgets = new List<(SourceRef Source, string Owner, DmaRegionBudget Budget)>();
        if (platform.Chip.PlatformDmaBudgets is { Count: > 0 } platformBudgets)
        {
            foreach (var b in platformBudgets)
                budgets.Add((chipSource, platform.Chip.Name, b));
        }

        foreach (var d in platform.Devices)
        {
            if (d is IDmaRegionConsumer consumer)
            {
                SourceRef devSrc = d.Source is null
                    ? new SourceRef(chipSource.File, nameof(BoardDefinition.Devices)).Normalize(sourceRootDirectory)
                    : d.Source.Normalize(sourceRootDirectory);
                try
                {
                    if (consumer.DmaRegionBudgets is { Count: > 0 } devBudgets)
                    {
                        foreach (var b in devBudgets)
                            budgets.Add((devSrc, d.Name, b));
                    }
                }
                catch (Exception ex) when (ex is InvalidDataException or KeyNotFoundException or ArgumentException)
                {
                    HardwareDiagnostics.NormalizeDiagnosticException(ex, devSrc, sourceRootDirectory, ctx);
                }
            }
        }

        IReadOnlyList<string> effectiveManualWindows = manualHeapWindowsOverride ?? platform.Firmware.ManualHeapWindows;
        var (autoWindows, autoIndexByName, manualWindows) = ClassifyOnChipDmaWindows(platform.Chip, effectiveManualWindows);
        int addressBits = platform.Chip.AddressBits;
        var usedBytes = new ulong[autoWindows.Count];

        // Pre-charge explicit non-default on-chip CRefStorage slices BEFORE DmaRegionBudgets
        // (matches runtime causality: DTB decode allocates CRefStorage before Stage 10..60 probe).
        foreach (var d in platform.Devices)
        {
            SourceRef devSrc = d.Source is null
                ? new SourceRef(chipSource.File, nameof(BoardDefinition.Devices)).Normalize(sourceRootDirectory)
                : d.Source.Normalize(sourceRootDirectory);
            var storages = StorageLayoutBuilder.CollectUniqueDeviceCRefStorages(d);
            foreach (var st in storages)
            {
                if (st is null ||
                    string.IsNullOrWhiteSpace(st.Name) ||
                    !CValueValidation.TryValidateSingleLineStrictUtf8(st.Name, out _) ||
                    st.Bytes == 0u)
                {
                    continue;
                }
                if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(st.MemoryDomain, out string? reqDomain, out _) ||
                    reqDomain is null)
                {
                    continue;
                }

                uint align = st.Align == 0u ? 1u : st.Align;
                if (!BitOperations.IsPow2(align))
                    continue;

                if (!autoIndexByName.TryGetValue(reqDomain, out int poolIdx))
                    continue;

                MemoryWindow win = autoWindows[poolIdx].Window;
                if (st.Bytes > win.Size)
                    continue; // Single-slice size overflow already reported by BoardPlatform.ValidateDeviceValues.

                ulong cost = ComputeBudgetCostBytes(st.Bytes, align, win.CacheLineBytes, addressBits);
                if (usedBytes[poolIdx] <= win.Size && cost <= win.Size - usedBytes[poolIdx])
                {
                    usedBytes[poolIdx] += cost;
                }
                else
                {
                    ctx.Error(devSrc, "OSCFG_MEMORY_BUDGET",
                        $"Storage slice '{st.Name}' ({st.Bytes} B, aligned+overhead={cost} B) for '{d.Name}' exceeds on-chip window '{win.Name}' capacity ({usedBytes[poolIdx]} / {win.Size} B used).");
                }
            }
        }

        if (budgets.Count == 0)
            return;

        foreach (var (src, owner, budget) in budgets)
        {
            if (!CValueValidation.TryNormalizeOptionalSingleLineStrictUtf8(budget.Purpose, out string? normalizedPurpose, out string? purposeErr))
            {
                ctx.Error(src, "OSCFG_CONFIG_MISSING",
                    $"DMA budget purpose for '{owner}' {purposeErr}");
                continue;
            }
            if (budget.Bytes == 0u)
                continue;

            string purpose = normalizedPurpose ?? "DMA buffer";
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
                ulong cost = ComputeBudgetCostBytes(budget.Bytes, budget.AlignBytes, cand.Window.CacheLineBytes, addressBits);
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
                ulong cost = ComputeBudgetCostBytes(budget.Bytes, budget.AlignBytes, primary.Window.CacheLineBytes, addressBits);
                ctx.Error(src, "OSCFG_MEMORY_BUDGET",
                    $"DMA budget '{purpose}' ({budget.Bytes} B, aligned+overhead={cost} B) for '{owner}' (master ID {budget.MasterId}) exceeds on-chip window '{primary.Window.Name}' capacity ({usedBytes[primary.PoolIndex]} / {primary.Window.Size} B used).");
            }
        }
    }
}
