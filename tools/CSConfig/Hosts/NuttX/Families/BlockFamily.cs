using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum SdmmcBusWidth : byte
{
    Width1Bit = 1,
    Width4Bit = 4,
    Width8Bit = 8
}

public enum SdmmcMediaPolicy : byte
{
    Auto = 0,
    SdOnly = 1,
    EmmcOnly = 2
}

public sealed record BlockVfsBridge(
    string Target,
    string? Path = null,
    SourceRef? Source = null) : IChosenPolicy;

public static class PosixVfs
{
    /// <summary>
    /// Exposes a typed block device through the NuttX POSIX VFS bridge.
    /// <paramref name="target"/> accepts either a device name (e.g. "sd0") or board alias (e.g. "sdcard").
    /// When <paramref name="path"/> is null, defaults to <c>"/dev/" + device.Name</c>.
    /// </summary>
    public static BlockVfsBridge Block(
        string target,
        string? path = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(target, path, new SourceRef(file, member));
}

public sealed class BlockFamily : StoragePoolFamilyPackageBase
{
    public const string DevicesBudgetKey = "devices";
    public const string BounceBytesBudgetKey = "bounceBytes";

    public const uint SectorBytes = 512u;
    public const uint DefaultBounceSectors = 8u;
    public const uint MinBounceSectors = 2u;
    public const uint MaxBounceSectors = 128u;

    private static readonly CType FamilyConfigStructType =
        new("os_block_family_config_t", "<nuttx/typed/backend/block.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("vfs_path", new CStr(string.Empty)),
            new CField(
                "bounce_buf",
                new CRefStorage(new StorageRequest("proto_block_bounce", DefaultBounceSectors * SectorBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("bounce_bytes", new CInt(DefaultBounceSectors * SectorBytes, CIntKind.U32)),
            new CField("max_hz", new CInt(50_000_000u, CIntKind.U32)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "block",
        ConfigSymbol: "OS_BLOCK",
        DeviceType: new CType("os_block_dev", "<nuttx/typed/backend/block_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/block.h>",
        StorageHeader: "<nuttx/typed/backend/block_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static BlockFamily Package { get; } = new();

    private BlockFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_BLOCK";

    protected override string DisplayName => "Block";

    protected override string StorageBudgetKey => BounceBytesBudgetKey;

    protected override string StoragePoolSymbol => "g_os_block_bounce_pool";

    protected override string SubsetDeviceNoun => "block device(s)";

    protected override string SubsetStorageNoun => "block bounce byte(s)";

    protected override string ZeroDeviceNoun => "block devices";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_block_family_reset";

    public override string? PostBootFunction => "os_block_automount_boot";

    public override string? PosixBridgePathFunction => "os_block_posix_bridge_path";

    public override int TeardownOrder => 31;

    protected override uint GetDefaultStorageBytesPerDevice(uint effectiveAlign) =>
        DefaultBounceSectors * SectorBytes;

    protected override ulong GetAlsoSupportDefaultStorageBytes(
        DriverSupport support,
        ulong supDevices64,
        uint effectiveAlign) =>
        SupportUsesDma(support)
            ? SaturatingMul(supDevices64, DefaultBounceSectors * SectorBytes)
            : 0UL;

    protected override bool ShouldScaleStorageForExtraDevices(
        IReadOnlyList<IDeviceNode> mainDevices,
        IReadOnlyList<DriverSupport> alsoSupport,
        uint minStorageBytes) =>
        minStorageBytes > 0u ||
        mainDevices.Any(d => MatchesFamily(d.Family) && d is IDmaTransportNode { UsesDmaTransport: true }) ||
        alsoSupport.Any(sup => MatchesFamily(sup.Driver.Family) && SupportUsesDma(sup));

    protected override void ValidateAlsoSupportStorageBytes(
        DriverSupport support,
        ulong supDevices64,
        ulong supStorage64,
        uint effectiveAlign,
        SourceRef supSrc,
        ValidationContext ctx)
    {
        ulong maxPerEntryBounce64 = SaturatingMul(supDevices64, (ulong)MaxBounceSectors * SectorBytes);

        if (support.RequestedTransports is { Count: > 0 } reqModes &&
            !reqModes.Contains(TransportMode.Dma) &&
            supStorage64 > 0UL)
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.AlsoSupport bounceBytes ({supStorage64}) must be 0 when DMA transport is not requested.");
        }
        else if (supStorage64 > uint.MaxValue)
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.AlsoSupport bounceBytes ({supStorage64}) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }
        else if (supStorage64 > 0UL &&
                 (supStorage64 < (ulong)MinBounceSectors * SectorBytes || (supStorage64 % SectorBytes) != 0UL))
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.AlsoSupport bounceBytes ({supStorage64}) must be 0 or an integer multiple of {SectorBytes} bytes (>= {MinBounceSectors * SectorBytes} bytes).");
        }
        else if (supStorage64 > 0UL && effectiveAlign > SectorBytes && (supStorage64 % effectiveAlign) != 0UL)
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.AlsoSupport bounceBytes ({supStorage64}) must be a multiple of {effectiveAlign} bytes.");
        }
        else if (supDevices64 > 0UL && supStorage64 > maxPerEntryBounce64)
        {
            ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.AlsoSupport bounceBytes ({supStorage64}) exceeds {MaxBounceSectors} sectors ({MaxBounceSectors * SectorBytes} bytes) per device.");
        }
    }

    protected override bool ValidateExplicitCapacityStorageBytes(
        uint value,
        uint effectiveAlign,
        SourceRef src,
        ValidationContext ctx)
    {
        if (value > 0u && (value < MinBounceSectors * SectorBytes || (value % SectorBytes) != 0u))
        {
            ctx.Error(src, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.Capacity bounceBytes ({value}) must be 0 or an integer multiple of {SectorBytes} bytes (>= {MinBounceSectors * SectorBytes} bytes).");
            return false;
        }

        if (value > 0u && effectiveAlign > SectorBytes && (value % effectiveAlign) != 0u)
        {
            ctx.Error(src, "OSCFG_DMA_DOMAIN",
                $"Block Firmware.Capacity bounceBytes ({value}) must be a multiple of {effectiveAlign} bytes.");
            return false;
        }

        return true;
    }

    private static bool SupportUsesDma(DriverSupport sup) =>
        sup.ExtraConfigSymbols?.Contains("OS_DMA", StringComparer.Ordinal) == true ||
        sup.RequestedTransports?.Contains(TransportMode.Dma) == true;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is SdmmcSlotNodeBase sdmmc)
        {
            string mediaLabel = sdmmc.Media switch
            {
                SdmmcMediaPolicy.SdOnly => "SD",
                SdmmcMediaPolicy.EmmcOnly => "eMMC",
                _ => "SD/eMMC"
            };
            string vfsSuffix = string.IsNullOrEmpty(sdmmc.EffectiveVfsPath) ? string.Empty : $", {sdmmc.EffectiveVfsPath}";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{sdmmc.MaxHz / 1_000_000.0:0.##} MHz, {(int)sdmmc.BusWidth}-bit {mediaLabel}, {sdmmc.Transport}{vfsSuffix}");
        }

        if (node is BlockNodeBase blk)
        {
            string vfsSuffix = string.IsNullOrEmpty(blk.EffectiveVfsPath) ? string.Empty : $", {blk.EffectiveVfsPath}";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{blk.MaxHz / 1_000_000.0:0.##} MHz, {blk.Transport}{vfsSuffix}");
        }

        return null;
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Dma,
        uint? bounceSectors = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsBlockFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: maxDevices must be greater than 0.");
        }

        ulong effectiveSectors64 = bounceSectors is uint bs
            ? bs
            : (transport == TransportMode.Dma ? (ulong)maxDevices * DefaultBounceSectors : 0UL);
        ulong effectiveBounceBytes64 = effectiveSectors64 * SectorBytes;
        if (effectiveBounceBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                bounceSectors.HasValue ? nameof(bounceSectors) : nameof(maxDevices),
                $"OSCFG_DMA_DOMAIN: Computed bounce buffer size ({effectiveBounceBytes64} bytes) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }

        uint effectiveBounceBytes = (uint)effectiveBounceBytes64;
        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [BounceBytesBudgetKey] = effectiveBounceBytes
        };

        List<string>? resolvedExtras = null;
        if (extraConfigSymbols is { Count: > 0 })
        {
            resolvedExtras = new List<string>(extraConfigSymbols);
        }
        if (transport == TransportMode.Dma)
        {
            resolvedExtras ??= [];
            if (!resolvedExtras.Contains("OS_DMA", StringComparer.Ordinal))
                resolvedExtras.Add("OS_DMA");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            resolvedExtras,
            new SourceRef(file, member),
            [transport]);
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        uint? bounceBytes = null,
        uint? bounceSectors = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        uint? scaledFromSectors = null;
        if (bounceSectors is uint bs)
        {
            ulong scaled64 = (ulong)bs * SectorBytes;
            if (scaled64 > uint.MaxValue)
            {
                throw new ArgumentOutOfRangeException(
                    nameof(bounceSectors),
                    bs,
                    $"OSCFG_DMA_DOMAIN: bounceSectors ({bs} * {SectorBytes} = {scaled64}) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
            }
            scaledFromSectors = (uint)scaled64;
        }

        if (bounceBytes is uint bb && scaledFromSectors is uint sBytes && bb != sBytes)
        {
            throw new ArgumentException(
                $"Conflicting bounceBytes ({bb}) and bounceSectors ({bounceSectors!.Value} * {SectorBytes} = {sBytes}).",
                nameof(bounceBytes));
        }

        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        if (bounceBytes is uint bBytes)
            limits[BounceBytesBudgetKey] = bBytes;
        else if (scaledFromSectors is uint resolvedSectorsBytes)
            limits[BounceBytesBudgetKey] = resolvedSectorsBytes;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public override IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ArgumentNullException.ThrowIfNull(compileCtx);
        ArgumentNullException.ThrowIfNull(ctx);

        var policies = compileCtx.Chosen.Policies;
        if (policies is null || policies.Count == 0)
            return devices;

        var bridges = new List<BlockVfsBridge>();
        foreach (var policy in policies)
        {
            if (policy is BlockVfsBridge bridge)
                bridges.Add(bridge);
        }

        if (bridges.Count == 0)
            return devices;

        var resolver = new ChosenPolicyTargetResolver(devices, compileCtx);
        var bridgedIndices = new HashSet<int>();
        var boardVfsCtx = new ValidationContext();
        var result = devices.ToArray();

        foreach (var bridge in bridges)
        {
            compileCtx.MarkPolicyHandled(bridge);
            var diagSrc = resolver.ResolveSource(bridge.Source);

            if (!resolver.TryResolveTarget(bridge.Target, diagSrc, "Block VFS bridge", boardVfsCtx, out int targetIndex))
                continue;

            if (devices[targetIndex] is not BlockNodeBase blockDev)
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge target '{bridge.Target}' (device '{devices[targetIndex].Name}', family '{devices[targetIndex].Family.Name}') is not a block device.");
                continue;
            }

            if (!bridgedIndices.Add(targetIndex))
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block device '{blockDev.Name}' is bridged to POSIX VFS more than once.");
                continue;
            }

            if (bridge.Path is not null && bridge.Path.Length == 0)
            {
                boardVfsCtx.Error(diagSrc, "OSCFG_TOPOLOGY",
                    $"Block VFS bridge path on '{blockDev.Name}' must not be empty; omit PosixVfs.Block(...) to leave it as raw /dev/typed/{blockDev.Name}.");
                continue;
            }

            string resolvedPath = bridge.Path ?? $"/dev/{blockDev.Name}";
            int errsBefore = boardVfsCtx.Errors.Count;
            BlockNodeBase.ValidateVfsPath(resolvedPath, blockDev.Name, diagSrc, boardVfsCtx);
            if (boardVfsCtx.Errors.Count > errsBefore)
                continue;

            var updated = blockDev.WithCompiledVfsPath(resolvedPath);
            compileCtx.RecordReplacement(blockDev, updated);
            result[targetIndex] = updated;
        }

        ChosenPolicyTargetResolver.CopyDiagnostics(boardVfsCtx, ctx);
        return result;
    }

    public static bool IsBlockFamily(FamilyRef? f) =>
        IsFamilyName(f, "block");
}

public abstract record BlockNodeBase : DeviceNode, IBindableDeviceNode, IDmaTransportNode, IValidatedStorageNode
{
    // Per-segment inode name ceiling matching NuttX default CONFIG_NAME_MAX (32 chars).
    private const int MaxVfsSegmentChars = 31;
    private IChip? boundChip;
    private StorageRequest? bounceStorage;
    private (DeviceNode Owner, StorageRequest Request)? lastValidatedStorage;

    protected BlockNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => BlockFamily.Ref;
    public override IEnumerable<StorageRequest> Storage =>
        BounceStorage is { } s ? [s] : [];

    public uint MaxHz { get; init; } = 50_000_000u;
    public abstract TransportMode Transport { get; }
    public uint? BounceSectors { get; init; }
    protected virtual uint DefaultBounceSectorsForTransport => 0u;
    public uint EffectiveBounceSectors => BounceSectors ?? DefaultBounceSectorsForTransport;

    internal string? CompiledVfsPath { get; init; }
    public string EffectiveVfsPath => string.IsNullOrEmpty(CompiledVfsPath) ? string.Empty : CompiledVfsPath;

    internal BlockNodeBase WithCompiledVfsPath(string? vfsPath) =>
        this with { CompiledVfsPath = vfsPath };

    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    public uint EffectiveBounceBytes =>
        Transport == TransportMode.Dma &&
        AllowBounce &&
        EffectiveBounceSectors >= BlockFamily.MinBounceSectors &&
        EffectiveBounceSectors <= BlockFamily.MaxBounceSectors
            ? checked(EffectiveBounceSectors * BlockFamily.SectorBytes)
            : 0u;

    protected virtual IChip? Chip => boundChip;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    public virtual string? BounceMemoryDomain { get; init; }
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 4;
    protected virtual ushort RxDmaAlignBytes => 4;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    public uint EffectiveCacheLineBytes => FamilyDmaValidation.ResolveDcacheLineBytes(Chip, MemoryWindows);

    private StorageRequest? BounceStorage
    {
        get
        {
            uint bytes = EffectiveBounceBytes;
            if (bytes == 0u)
                return null;
            return StorageRequest.GetOrRebuild(
                ref bounceStorage,
                $"{Name}_bounce",
                bytes,
                EffectiveCacheLineBytes,
                BounceMemoryDomain);
        }
    }

    public bool IsStorageValidated(StorageRequest request) =>
        lastValidatedStorage is { } s && ReferenceEquals(s.Owner, this) && Equals(s.Request, request);

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        var clone = ctx.IsRemapOnly ? this with { } : this with { CompiledVfsPath = null };
        if (ctx.Chip is not null)
            clone.boundChip = ctx.Chip;
        if (!ctx.IsRemapOnly)
            clone.lastValidatedStorage = null;
        return clone;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public bool AllowBounce { get; init; } = true;

    public FamilyDmaCaps DmaCaps
    {
        get
        {
            bool useTxDma = Transport == TransportMode.Dma && TxDmaMasterId is < 64u;
            bool useRxDma = Transport == TransportMode.Dma && RxDmaMasterId is < 64u;
            return new FamilyDmaCaps(
                TxMode: Transport,
                TxMasterId: (byte)(useTxDma ? TxDmaMasterId!.Value : 0u),
                TxAlignBytes: TxDmaAlignBytes,
                TxMaxStepBytes: useTxDma ? TxDmaMaxStepBytes : 0u,
                RxMode: Transport,
                RxMasterId: (byte)(useRxDma ? RxDmaMasterId!.Value : 0u),
                RxAlignBytes: RxDmaAlignBytes,
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u,
                AllowBounce: AllowBounce);
        }
    }

    public override CValue FamilyConfig => new CStruct(
        BlockFamily.Ref.FamilyConfigType,
        [
            new CField("vfs_path", new CStr(EffectiveVfsPath)),
            new CField("bounce_buf", BounceStorage is { } s ? new CRefStorage(s) : CNull.Value),
            new CField("bounce_bytes", new CInt(EffectiveBounceBytes, CIntKind.U32)),
            new CField("max_hz", new CInt(MaxHz, CIntKind.U32)),
            new CField("dma", DmaCaps.ToCStruct())
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        lastValidatedStorage = null;

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (MaxHz == 0u)
        {
            ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                $"Block device '{Name}' MaxHz must be greater than 0.");
        }

        ValidateVfsPath(CompiledVfsPath, Name, Source, ctx);

        if (!Enum.IsDefined(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"Block device '{Name}' transport ({Transport}) is not a valid TransportMode value.");
            return;
        }

        if (!Driver.SupportsTransport(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"Block device '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}' (Supports{Transport}=false).");
        }

        uint effectiveBounceSectors = EffectiveBounceSectors;
        if (Transport == TransportMode.Dma)
        {
            if (!AllowBounce && effectiveBounceSectors != 0u)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' sets AllowBounce=false and must have BounceSectors=0 (got {effectiveBounceSectors}).");
            }
            else if (effectiveBounceSectors != 0u &&
                     (effectiveBounceSectors < BlockFamily.MinBounceSectors || effectiveBounceSectors > BlockFamily.MaxBounceSectors))
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' BounceSectors ({effectiveBounceSectors}) in DMA mode must be 0 or within {BlockFamily.MinBounceSectors}..{BlockFamily.MaxBounceSectors} sectors.");
            }

            if (TxDmaMaxStepBytes > 0u && TxDmaMaxStepBytes < BlockFamily.SectorBytes)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' TX DMA MaxStepBytes ({TxDmaMaxStepBytes}) must be 0 or at least {BlockFamily.SectorBytes} bytes.");
            }

            if (RxDmaMaxStepBytes > 0u && RxDmaMaxStepBytes < BlockFamily.SectorBytes)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' RX DMA MaxStepBytes ({RxDmaMaxStepBytes}) must be 0 or at least {BlockFamily.SectorBytes} bytes.");
            }

            if (TxDmaMasterId is null || RxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' uses TransportMode.Dma and requires both TX and RX DMA master IDs.");
            }
            else
            {
                string devLabel = $"Block device '{Name}'";
                uint txMid = TxDmaMasterId.Value;
                uint rxMid = RxDmaMasterId.Value;
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "TX", Driver, MemoryWindows, txMid, TxDmaAlignBytes);
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "RX", Driver, MemoryWindows, rxMid, RxDmaAlignBytes);
                if (EffectiveBounceBytes > 0u && txMid < 64u && rxMid < 64u)
                {
                    ulong mask = (1UL << (int)txMid) | (1UL << (int)rxMid);
                    string masterDesc = txMid == rxMid ? $"DMA master ID {txMid}" : $"DMA master mask 0x{mask:X}";
                    lastValidatedStorage = BounceStorage is { } req ? (this, req) : null;
                    FamilyDmaValidation.ValidateBufferPoolReachability(
                        ctx, Source, devLabel, "bounce", Chip, MemoryWindows, BounceMemoryDomain, mask, masterDesc, EffectiveBounceBytes);
                }
            }
        }
        else
        {
            if (effectiveBounceSectors != 0u)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"Block device '{Name}' uses TransportMode.{Transport} and must have BounceSectors=0 (got {effectiveBounceSectors}).");
            }

            if (TxDmaMasterId is not null || RxDmaMasterId is not null)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"Block device '{Name}' uses TransportMode.{Transport} and must not bind DMA master IDs.");
            }
        }
    }

    /// <summary>
    /// Validates VFS block node path in lockstep with kernel nuttx/drivers/typed/block/block_core.c:block_is_valid_vfs_path
    /// ('/dev/' prefix, non-empty relative path, reserved '/dev/typed' exclusion, no empty '//' or trailing '/',
    /// no '.' or '..' traversal segments) plus safe ASCII device-name characters [A-Za-z0-9._-] and NuttX
    /// per-inode component length <= 31 (default CONFIG_NAME_MAX = 32).
    /// </summary>
    internal static void ValidateVfsPath(string? vfsPath, string deviceName, SourceRef source, ValidationContext ctx)
    {
        if (string.IsNullOrEmpty(vfsPath))
            return;

        if (!vfsPath.StartsWith("/dev/", StringComparison.Ordinal))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must start with '/dev/'.");
            return;
        }

        if (vfsPath.Length == "/dev/".Length)
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must specify a non-empty path after '/dev/'.");
            return;
        }

        if (string.Equals(vfsPath, "/dev/typed", StringComparison.Ordinal) ||
            vfsPath.StartsWith("/dev/typed/", StringComparison.Ordinal))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must not reside under reserved '/dev/typed' namespace.");
            return;
        }

        if (vfsPath.EndsWith('/'))
        {
            ctx.Error(source, "OSCFG_TOPOLOGY",
                $"Block VFS path '{vfsPath}' on '{deviceName}' must not end with '/'.");
            return;
        }

        string[] segments = vfsPath["/dev/".Length..].Split('/', StringSplitOptions.None);
        foreach (string seg in segments)
        {
            if (seg.Length == 0)
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' must not contain empty '//' path segments.");
                return;
            }

            if (seg is "." or "..")
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' must not contain '.' or '..' segments.");
                return;
            }

            if (seg.Length > MaxVfsSegmentChars)
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path segment '{seg}' on '{deviceName}' ({seg.Length} chars) exceeds NuttX per-inode component limit ({MaxVfsSegmentChars} chars).");
                return;
            }

            if (!seg.All(static c => char.IsAsciiLetterOrDigit(c) || c is '_' or '.' or '-'))
            {
                ctx.Error(source, "OSCFG_TOPOLOGY",
                    $"Block VFS path '{vfsPath}' on '{deviceName}' contains invalid character(s) in segment '{seg}'; only [A-Za-z0-9_.-] are permitted.");
                return;
            }
        }

        ctx.Claim(new ResourceKey("vfs-path", vfsPath), source, deviceName, "OSCFG_TOPOLOGY");
        for (int i = 1; i < segments.Length; i++)
        {
            string prefix = "/dev/" + string.Join('/', segments[..i]);
            ctx.CheckConsistentValue(new ResourceKey("vfs-inode-kind", prefix), "dir", source, deviceName, "OSCFG_TOPOLOGY");
        }
        ctx.CheckConsistentValue(new ResourceKey("vfs-inode-kind", vfsPath), "block", source, deviceName, "OSCFG_TOPOLOGY");
    }
}

public abstract record SdmmcSlotNodeBase : BlockNodeBase, IExtraConfigNode
{
    public const uint MaxSd3v3HighSpeedHz = 50_000_000u;
    public const uint MaxEmmc3v3HighSpeedHz = 52_000_000u;

    private static readonly string[] DmaExtraConfigSymbols = ["OS_SDMMC", "OS_DMA"];
    private static readonly string[] NonDmaExtraConfigSymbols = ["OS_SDMMC"];

    protected SdmmcSlotNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, source, callerFile, callerMember)
    {
    }

    public abstract SdmmcBusWidth BusWidth { get; }
    public SdmmcMediaPolicy Media { get; init; } = SdmmcMediaPolicy.Auto;
    public bool Removable { get; init; } = true;
    public bool Supports1v8Signaling { get; init; } = false;

    protected override uint DefaultBounceSectorsForTransport =>
        Transport == TransportMode.Dma && AllowBounce ? BlockFamily.DefaultBounceSectors : 0u;

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public virtual IReadOnlyList<string> ExtraConfigSymbols =>
        Transport == TransportMode.Dma ? DmaExtraConfigSymbols : NonDmaExtraConfigSymbols;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Dma,
        uint? bounceSectors = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        BlockFamily.Support(
            driver,
            maxDevices,
            transport,
            bounceSectors,
            extraConfigSymbols: transport == TransportMode.Dma ? DmaExtraConfigSymbols : NonDmaExtraConfigSymbols,
            file: file,
            member: member);

    public static CIdent MapBusWidth(SdmmcBusWidth width) => width switch
    {
        SdmmcBusWidth.Width1Bit => new CIdent("OS_SDMMC_BUS_WIDTH_1B", "<nuttx/typed/backend/sdmmc.h>", 1UL, CIntKind.U8),
        SdmmcBusWidth.Width8Bit => new CIdent("OS_SDMMC_BUS_WIDTH_8B", "<nuttx/typed/backend/sdmmc.h>", 8UL, CIntKind.U8),
        _ => new CIdent("OS_SDMMC_BUS_WIDTH_4B", "<nuttx/typed/backend/sdmmc.h>", 4UL, CIntKind.U8)
    };

    public static CIdent MapMediaPolicy(SdmmcMediaPolicy policy) => policy switch
    {
        SdmmcMediaPolicy.SdOnly => new CIdent("OS_SDMMC_MEDIA_SD_ONLY", "<nuttx/typed/backend/sdmmc.h>", 1UL, CIntKind.U8),
        SdmmcMediaPolicy.EmmcOnly => new CIdent("OS_SDMMC_MEDIA_EMMC_ONLY", "<nuttx/typed/backend/sdmmc.h>", 2UL, CIntKind.U8),
        _ => new CIdent("OS_SDMMC_MEDIA_AUTO", "<nuttx/typed/backend/sdmmc.h>", 0UL, CIntKind.U8)
    };

    public override void Validate(ValidationContext ctx)
    {
        base.Validate(ctx);

        if (!Enum.IsDefined(BusWidth))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SDMMC slot '{Name}' BusWidth ({BusWidth}) is not a valid SdmmcBusWidth value (expected 1, 4, or 8).");
        }

        if (!Enum.IsDefined(Media))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SDMMC slot '{Name}' Media ({Media}) is not a valid SdmmcMediaPolicy value.");
        }

        if (Media == SdmmcMediaPolicy.SdOnly && BusWidth == SdmmcBusWidth.Width8Bit)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"SDMMC slot '{Name}' configures SdmmcMediaPolicy.SdOnly with 8-bit bus width; physical SD cards only support 1-bit or 4-bit data buses.");
        }

        if (!Supports1v8Signaling && MaxHz > 0u)
        {
            if (Media == SdmmcMediaPolicy.SdOnly && MaxHz > MaxSd3v3HighSpeedHz)
            {
                ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                    $"SDMMC slot '{Name}' MaxHz ({MaxHz} Hz) exceeds 3.3V SD High-Speed ceiling ({MaxSd3v3HighSpeedHz} Hz) without 1.8V signaling support.");
            }
            else if (MaxHz > MaxEmmc3v3HighSpeedHz)
            {
                ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                    $"SDMMC slot '{Name}' MaxHz ({MaxHz} Hz) exceeds 3.3V SD/eMMC High-Speed ceiling ({MaxEmmc3v3HighSpeedHz} Hz) without 1.8V signaling support.");
            }
        }
    }
}
