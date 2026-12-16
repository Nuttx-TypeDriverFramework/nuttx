using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum CanMode : uint
{
    Normal = 0,
    ListenOnly = 1,
    InternalLoopback = 2,
    ExternalLoopback = 3
}

public enum CanTxMode : uint
{
    Fifo = 0,
    PriorityQueue = 1
}

public abstract record CanBitRate
{
    private CanBitRate(
        uint nominalBps,
        uint dataBps,
        uint nominalSamplePointPermille,
        uint dataSamplePointPermille,
        byte maxPayloadBytes,
        bool fdEnabled,
        bool brsEnabled)
    {
        NominalBps = nominalBps;
        DataBps = dataBps;
        NominalSamplePointPermille = nominalSamplePointPermille;
        DataSamplePointPermille = dataSamplePointPermille;
        MaxPayloadBytes = maxPayloadBytes;
        FdEnabled = fdEnabled;
        BrsEnabled = brsEnabled;
    }

    public uint NominalBps { get; }
    public uint DataBps { get; }
    public uint NominalSamplePointPermille { get; }
    public uint DataSamplePointPermille { get; }
    public byte MaxPayloadBytes { get; }
    public bool FdEnabled { get; }
    public bool BrsEnabled { get; }

    public sealed record ClassicRate : CanBitRate
    {
        public ClassicRate(uint nominalBps, uint samplePointPermille = 800)
            : base(nominalBps, nominalBps, samplePointPermille, 750, 8, fdEnabled: false, brsEnabled: false) { }
    }

    public sealed record FdRate : CanBitRate
    {
        public FdRate(uint nominalBps, byte maxPayloadBytes = 64, uint samplePointPermille = 800)
            : base(nominalBps, nominalBps, samplePointPermille, 750, maxPayloadBytes, fdEnabled: true, brsEnabled: false) { }
    }

    public sealed record FdBrsRate : CanBitRate
    {
        public FdBrsRate(
            uint nominalBps,
            uint dataBps,
            byte maxPayloadBytes = 64,
            uint nominalSamplePointPermille = 800,
            uint dataSamplePointPermille = 750)
            : base(nominalBps, dataBps, nominalSamplePointPermille, dataSamplePointPermille, maxPayloadBytes, fdEnabled: true, brsEnabled: true) { }
    }

    public static CanBitRate Classic(uint bps, uint samplePointPermille = 800) =>
        new ClassicRate(bps, samplePointPermille);

    public static CanBitRate Fd(uint nominalBps, byte maxPayloadBytes = 64, uint samplePointPermille = 800) =>
        new FdRate(nominalBps, maxPayloadBytes, samplePointPermille);

    public static CanBitRate FdBrs(
        uint nominalBps,
        uint dataBps,
        byte maxPayloadBytes = 64,
        uint nominalSamplePointPermille = 800,
        uint dataSamplePointPermille = 750) =>
        new FdBrsRate(nominalBps, dataBps, maxPayloadBytes, nominalSamplePointPermille, dataSamplePointPermille);
}

public interface ICanBusNode : IDeviceNode
{
    uint NominalBps { get; }
    uint DataBps { get; }
    ushort StdFilters { get; }
    ushort ExtFilters { get; }
    ushort SwRxRingFrames { get; }
    byte MaxPayloadBytes { get; }
    CanMode Mode { get; }
    CanTxMode TxMode { get; }
    bool FdEnabled { get; }
    bool BrsEnabled { get; }
    TransportMode Transport { get; }
}

public sealed class CanFamily : FamilyPackageBase
{
    public const uint FrameBytes = 88u;
    public const uint FrameAlign = 8u;
    public const ushort DefaultSwRxRingFrames = 64;
    public const uint DefaultRxRingBytes = DefaultSwRxRingFrames * FrameBytes;

    private const string CanPublicHeader = "<nuttx/typed/can.h>";
    private const string CanBackendHeader = "<nuttx/typed/backend/can.h>";
    private const string CanStorageHeader = "<nuttx/typed/backend/can_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_can_family_config_t", CanBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("rx_ring_buf", new CRefStorage(new StorageRequest("proto_can_rx_ring", DefaultRxRingBytes, FrameAlign))),
            new CField("nominal_bps", new CInt(500_000u, CIntKind.U32)),
            new CField("data_bps", new CInt(5_000_000u, CIntKind.U32)),
            new CField("std_filter_capacity", new CInt(32u, CIntKind.U16)),
            new CField("ext_filter_capacity", new CInt(16u, CIntKind.U16)),
            new CField("sw_rx_ring_frames", new CInt(DefaultSwRxRingFrames, CIntKind.U16)),
            new CField("max_payload_bytes", new CInt(64u, CIntKind.U8)),
            new CField("initial_mode", MapCanMode(CanMode.Normal)),
            new CField("fd_enabled", new CBool(true)),
            new CField("brs_enabled", new CBool(true))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "can",
        ConfigSymbol: "OS_CAN",
        DeviceType: new CType("os_can_dev", CanStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: CanPublicHeader,
        StorageHeader: CanStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static CanFamily Package { get; } = new();

    private CanFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_CAN";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_can_family_reset";

    public override int TeardownOrder => 23;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is not ICanBusNode can)
            return null;

        string rate = can.FdEnabled && can.BrsEnabled
            ? string.Create(CultureInfo.InvariantCulture, $"{FormatBitrate(can.NominalBps)}/{FormatBitrate(can.DataBps)} CAN-FD")
            : can.FdEnabled
                ? string.Create(CultureInfo.InvariantCulture, $"{FormatBitrate(can.NominalBps)} CAN-FD (no BRS)")
                : string.Create(CultureInfo.InvariantCulture, $"{FormatBitrate(can.NominalBps)} Classic CAN");

        return string.Create(
            CultureInfo.InvariantCulture,
            $"{rate} ({can.MaxPayloadBytes}B), {can.Mode}, {can.Transport}, sw_rx={can.SwRxRingFrames}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        TransportMode transport = TransportMode.Irq,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsCanFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        return new DriverSupport(
            driver,
            transport == TransportMode.Dma ? ["OS_DMA"] : null,
            new SourceRef(file, member),
            [transport]);
    }

    public static bool IsCanFamily(FamilyRef? f) =>
        IsFamilyName(f, "can");

    public static bool IsValidPayloadBytes(byte payloadBytes) =>
        payloadBytes is 8 or 12 or 16 or 20 or 24 or 32 or 48 or 64;

    internal static CIdent MapCanMode(CanMode mode) => mode switch
    {
        CanMode.ListenOnly => new CIdent("OS_CAN_MODE_LISTEN_ONLY", CanPublicHeader, 1UL, CIntKind.U32),
        CanMode.InternalLoopback => new CIdent("OS_CAN_MODE_INTERNAL_LOOPBACK", CanPublicHeader, 2UL, CIntKind.U32),
        CanMode.ExternalLoopback => new CIdent("OS_CAN_MODE_EXTERNAL_LOOPBACK", CanPublicHeader, 3UL, CIntKind.U32),
        _ => new CIdent("OS_CAN_MODE_NORMAL", CanPublicHeader, 0UL, CIntKind.U32)
    };

    private static string FormatBitrate(uint bps)
    {
        if (bps >= 1_000_000u && (bps % 1_000_000u) == 0u)
            return string.Create(CultureInfo.InvariantCulture, $"{bps / 1_000_000u}M");
        if (bps >= 1_000u && (bps % 1_000u) == 0u)
            return string.Create(CultureInfo.InvariantCulture, $"{bps / 1_000u}k");
        return string.Create(CultureInfo.InvariantCulture, $"{bps} bps");
    }
}

public abstract record CanBusNodeBase : DeviceNode, ICanBusNode, IBindableDeviceNode, IDmaTransportNode
{
    private IChip? boundChip;
    private StorageRequest? rxRingStorage;

    protected CanBusNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => CanFamily.Ref;
    public override IEnumerable<StorageRequest> Storage =>
        RxRingStorage is { } s ? [s] : [];

    public abstract uint NominalBps { get; }
    public abstract uint DataBps { get; }
    public ushort StdFilters { get; init; } = 32;
    public ushort ExtFilters { get; init; } = 16;
    public ushort SwRxRingFrames { get; init; } = CanFamily.DefaultSwRxRingFrames;
    public abstract byte MaxPayloadBytes { get; }
    public CanMode Mode { get; init; } = CanMode.Normal;
    public CanTxMode TxMode { get; init; } = CanTxMode.Fifo;
    public abstract bool FdEnabled { get; }
    public abstract bool BrsEnabled { get; }
    public abstract TransportMode Transport { get; }

    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    protected virtual IChip? Chip => boundChip;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    protected virtual string? RxRingMemoryDomain => null;

    public uint EffectiveRxRingBytes =>
        checked((uint)SwRxRingFrames * CanFamily.FrameBytes);

    protected StorageRequest? RxRingStorage
    {
        get
        {
            uint bytes = EffectiveRxRingBytes;
            if (bytes == 0u)
                return null;
            return StorageRequest.GetOrRebuild(ref rxRingStorage, $"{Name}_rx_ring", bytes, CanFamily.FrameAlign, RxRingMemoryDomain);
        }
    }

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        var clone = this with { };
        if (ctx.Chip is not null)
            clone.boundChip = ctx.Chip;
        return clone;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        CanFamily.Ref.FamilyConfigType,
        [
            new CField("rx_ring_buf", RxRingStorage is { } rs ? new CRefStorage(rs) : CNull.Value),
            new CField("nominal_bps", new CInt(NominalBps, CIntKind.U32)),
            new CField("data_bps", new CInt(DataBps, CIntKind.U32)),
            new CField("std_filter_capacity", new CInt(StdFilters, CIntKind.U16)),
            new CField("ext_filter_capacity", new CInt(ExtFilters, CIntKind.U16)),
            new CField("sw_rx_ring_frames", new CInt(SwRxRingFrames, CIntKind.U16)),
            new CField("max_payload_bytes", new CInt(MaxPayloadBytes, CIntKind.U8)),
            new CField("initial_mode", CanFamily.MapCanMode(Mode)),
            new CField("fd_enabled", new CBool(FdEnabled)),
            new CField("brs_enabled", new CBool(BrsEnabled))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (NominalBps == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"CAN '{Name}' nominalBps must be greater than 0.");
        }

        if (!CanFamily.IsValidPayloadBytes(MaxPayloadBytes))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"CAN '{Name}' maxPayloadBytes ({MaxPayloadBytes}) must be one of {{8, 12, 16, 20, 24, 32, 48, 64}}.");
        }

        if (!FdEnabled)
        {
            if (MaxPayloadBytes != 8)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"CAN '{Name}' Classic CAN mode (fdEnabled=false) requires maxPayloadBytes == 8 (got {MaxPayloadBytes}).");
            }

            if (BrsEnabled)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"CAN '{Name}' cannot enable BRS (brsEnabled=true) when fdEnabled=false.");
            }

            if (DataBps != NominalBps)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"CAN '{Name}' Classic CAN mode requires dataBps ({DataBps}) == nominalBps ({NominalBps}).");
            }
        }
        else
        {
            if (BrsEnabled)
            {
                if (DataBps < NominalBps)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"CAN '{Name}' CAN-FD BRS dataBps ({DataBps}) must be >= nominalBps ({NominalBps}).");
                }
            }
            else if (DataBps != NominalBps)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"CAN '{Name}' CAN-FD without BRS requires dataBps ({DataBps}) == nominalBps ({NominalBps}).");
            }
        }

        if (SwRxRingFrames < 2)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"CAN '{Name}' swRxRingFrames ({SwRxRingFrames}) must be >= 2.");
        }

        if (!Enum.IsDefined(Mode))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"CAN '{Name}' initialMode ({Mode}) is not a valid CanMode value.");
        }

        if (!Enum.IsDefined(TxMode))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"CAN '{Name}' txMode ({TxMode}) is not a valid CanTxMode value.");
        }

        if (!Enum.IsDefined(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"CAN '{Name}' transport ({Transport}) is not a valid TransportMode value.");
        }
        else if (!Driver.SupportsTransport(Transport))
        {
            string cat = Transport == TransportMode.Dma ? "OSCFG_DMA_DOMAIN" : "OSCFG_CONFIG_MISSING";
            ctx.Error(Source, cat,
                $"CAN '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}' (Supports{Transport}=false).");
        }

        if (RxRingMemoryDomain is not null)
        {
            FamilyDmaValidation.ValidateBufferPoolReachability(
                ctx, Source, $"CAN '{Name}'", "RX ring",
                Chip, MemoryWindows, RxRingMemoryDomain, 0UL, "CPU", EffectiveRxRingBytes);
        }
    }
}
