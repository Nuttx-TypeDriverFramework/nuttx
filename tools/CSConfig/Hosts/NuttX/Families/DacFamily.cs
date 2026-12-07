using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum DacOutputMode : byte
{
    Buffered = 0,
    Unbuffered = 1,
    InternalOnly = 2,
    InternalSampleHold = 3
}

[Flags]
public enum DacCaps : uint
{
    None = 0u,
    Readback = 1u << 0,
    DualSync = 1u << 1,
    SelfCalibrate = 1u << 2,
    DmaStream = 1u << 3,
    DualStream = 1u << 4,
    UnderrunDetect = 1u << 5
}

public interface IDacNode : IDeviceNode
{
    byte ResolutionBits { get; }
    byte ChannelCount { get; }
    uint FullScaleCode { get; }
    uint VrefMv { get; }
    uint StreamSampleHz { get; }
    uint MaxStreamSamples { get; }
    DacCaps Caps { get; }
    byte StreamChannelMask { get; }
    byte DmaMasterId { get; }
    IReadOnlyList<DacOutputMode> ChannelOutputModes { get; }
    bool HasDmaStream { get; }
}

public sealed class DacFamily : IFamilyPackage
{
    public const string FamilyKind = "dac";
    public const string DevicesBudgetKey = "devices";
    public const byte MaxChannels = 4;

    private const string DacPublicHeader = "<nuttx/typed/dac.h>";
    private const string DacBackendHeader = "<nuttx/typed/backend/dac.h>";
    private const string DacStorageHeader = "<nuttx/typed/backend/dac_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_dac_family_config_t", DacBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("full_scale_code",     new CInt(4095UL, CIntKind.U32)),
            new CField("vref_mv",             new CInt(3300UL, CIntKind.U32)),
            new CField("stream_sample_hz",    new CInt(0UL,    CIntKind.U32)),
            new CField("max_stream_samples",  new CInt(0UL,    CIntKind.U32)),
            new CField("caps",                new CInt(0UL,    CIntKind.Hex32)),
            new CField("output_modes_packed", new CInt(0UL,    CIntKind.Hex32)),
            new CField("resolution_bits",     new CInt(12UL,   CIntKind.U8)),
            new CField("channel_count",       new CInt(1UL,    CIntKind.U8)),
            new CField("stream_channel_mask", new CInt(0UL,    CIntKind.U8)),
            new CField("dma_master_id",       new CInt(0UL,    CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_DAC",
        DeviceType: new CType("os_dac_dev", DacStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: DacPublicHeader,
        StorageHeader: DacStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DacFamily Package { get; } = new();

    private DacFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_DAC";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_dac_family_reset";

    public int TeardownOrder => 48;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IDacNode dac)
            return null;

        string modeDesc = FormatOutputModes(dac.ChannelOutputModes);
        return dac.HasDmaStream
            ? string.Create(
                CultureInfo.InvariantCulture,
                $"{dac.ResolutionBits}-bit {dac.ChannelCount}ch ({modeDesc}), {dac.VrefMv} mV, DMA @ {dac.StreamSampleHz} Hz")
            : string.Create(
                CultureInfo.InvariantCulture,
                $"{dac.ResolutionBits}-bit {dac.ChannelCount}ch ({modeDesc}), {dac.VrefMv} mV, single-shot");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        bool withDma = false,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsDacFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: DAC DriverSupport maxDevices must be greater than 0.");
        }

        if (withDma && !driver.SupportsDma)
        {
            throw new ArgumentException(
                $"OSCFG_TOPOLOGY: DAC driver '{driver.Symbol}' does not support DMA streaming.",
                nameof(withDma));
        }

        IReadOnlyList<string>? mergedExtra = extraConfigSymbols;
        if (withDma)
        {
            var list = new List<string>();
            if (extraConfigSymbols is not null)
            {
                foreach (var sym in extraConfigSymbols)
                {
                    if (!string.IsNullOrWhiteSpace(sym) &&
                        !list.Contains(sym, StringComparer.Ordinal))
                    {
                        list.Add(sym);
                    }
                }
            }
            if (!list.Contains("OS_DMA", StringComparer.Ordinal))
                list.Add("OS_DMA");
            mergedExtra = list;
        }

        IReadOnlyList<TransportMode> transports = withDma
            ? [TransportMode.Poll, TransportMode.Dma]
            : [TransportMode.Poll];

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            mergedExtra,
            new SourceRef(file, member),
            transports);
    }

    public static FamilyCapacity Max(
        uint devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = devices },
            new SourceRef(file, member));

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ulong count64 = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue)
        };
    }

    private static ulong AggregateUsage64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        foreach (var d in devices)
        {
            if (IsDacFamily(d.Family))
                count = SaturatingAdd(count, 1UL);
        }

        return count;
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        ulong minDevices64 = AggregateUsage64(mainDevices);

        foreach (var sup in alsoSupport)
        {
            if (!IsDacFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"DAC Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null)
            {
                foreach (var (key, value) in sup.Budgets)
                {
                    if (key == DevicesBudgetKey)
                    {
                        if (value != sup.MaxDevices)
                        {
                            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                                $"DAC Firmware.AlsoSupport devices budget ({value}) must match MaxDevices ({sup.MaxDevices}).");
                        }
                        supDevices64 = Math.Max(supDevices64, value);
                    }
                    else
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown DAC AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                    }
                }
            }

            minDevices64 = SaturatingAdd(minDevices64, supDevices64);
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_VALUE_RANGE",
                $"Total DAC devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint finalDevices = minDevices;

        foreach (var cap in explicitCapacities)
        {
            if (!IsDacFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"DAC Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown DAC capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        ulong used = AggregateUsage64(boardDevices);
        uint max = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (used > max)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {used} DAC device(s), exceeding firmware capacity ({max}).");
            return false;
        }

        return true;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return [];

        var devType = devices.FirstOrDefault(d => IsDacFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_dac_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsDacFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    public static uint PackOutputModes(IReadOnlyList<DacOutputMode>? modes)
    {
        if (modes is null)
            return 0u;

        uint packed = 0u;
        int count = Math.Min(modes.Count, MaxChannels);
        for (int i = 0; i < count; i++)
        {
            packed |= ((uint)(byte)modes[i] & 0xFFu) << (i * 8);
        }

        return packed;
    }

    private static string FormatOutputModes(IReadOnlyList<DacOutputMode>? modes)
    {
        if (modes is null || modes.Count == 0)
            return "none";

        var distinct = new List<string>();
        foreach (var m in modes)
        {
            string label = m switch
            {
                DacOutputMode.Buffered => "buffered",
                DacOutputMode.Unbuffered => "unbuffered",
                DacOutputMode.InternalOnly => "internal",
                DacOutputMode.InternalSampleHold => "internal-sh",
                _ => "unknown"
            };
            if (!distinct.Contains(label, StringComparer.Ordinal))
                distinct.Add(label);
        }

        return string.Join("+", distinct);
    }

    private static ulong SaturatingAdd(ulong a, ulong b) =>
        a <= ulong.MaxValue - b ? a + b : ulong.MaxValue;
}

public abstract record DacNodeBase : DeviceNode, IDacNode, IBindableDeviceNode, IDmaTransportNode
{
    private const DacCaps KnownCapsMask =
        DacCaps.Readback |
        DacCaps.DualSync |
        DacCaps.SelfCalibrate |
        DacCaps.DmaStream |
        DacCaps.DualStream |
        DacCaps.UnderrunDetect;

    protected DacNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => DacFamily.Ref;
    public override InitLevel Level => InitLevel.Bus;

    public abstract byte ResolutionBits { get; }
    public abstract byte ChannelCount { get; }
    public abstract uint FullScaleCode { get; }
    public abstract uint VrefMv { get; }
    public virtual uint StreamSampleHz => 0u;
    public virtual uint MaxStreamSamples => 0u;
    public abstract DacCaps Caps { get; }
    public virtual byte StreamChannelMask => 0;
    public virtual byte DmaMasterId => 0;
    public abstract IReadOnlyList<DacOutputMode> ChannelOutputModes { get; }
    public virtual bool HasDmaStream => (Caps & DacCaps.DmaStream) != 0;

    public bool UsesDmaTransport => HasDmaStream;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        DacFamily.Ref.FamilyConfigType,
        [
            new CField("full_scale_code",     new CInt(FullScaleCode, CIntKind.U32)),
            new CField("vref_mv",             new CInt(VrefMv, CIntKind.U32)),
            new CField("stream_sample_hz",    new CInt(StreamSampleHz, CIntKind.U32)),
            new CField("max_stream_samples",  new CInt(MaxStreamSamples, CIntKind.U32)),
            new CField("caps",                new CInt((uint)Caps, CIntKind.Hex32)),
            new CField("output_modes_packed", new CInt(DacFamily.PackOutputModes(ChannelOutputModes), CIntKind.Hex32)),
            new CField("resolution_bits",     new CInt(ResolutionBits, CIntKind.U8)),
            new CField("channel_count",       new CInt(ChannelCount, CIntKind.U8)),
            new CField("stream_channel_mask", new CInt(StreamChannelMask, CIntKind.U8)),
            new CField("dma_master_id",       new CInt(DmaMasterId, CIntKind.U8))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if ((Caps & ~KnownCapsMask) != 0)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"DAC '{Name}' declares unknown capability bits (0x{(uint)Caps:X}).");
        }

        if (ResolutionBits is < 6 or > 24)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"DAC '{Name}' resolution ({ResolutionBits} bits) must be within [6..24].");
        }
        else
        {
            ulong maxCode = (1UL << ResolutionBits) - 1UL;
            if (FullScaleCode == 0u || FullScaleCode > maxCode)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"DAC '{Name}' fullScaleCode ({FullScaleCode}) must be within [1..{maxCode}] for {ResolutionBits}-bit resolution.");
            }
        }

        if (ChannelCount is 0 or > DacFamily.MaxChannels)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"DAC '{Name}' channelCount ({ChannelCount}) must be within [1..{DacFamily.MaxChannels}].");
        }

        if (VrefMv == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"DAC '{Name}' vrefMv must be greater than 0.");
        }

        bool hasBuffered = false;
        if (ChannelOutputModes is null || ChannelOutputModes.Count != ChannelCount)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"DAC '{Name}' output mode count ({ChannelOutputModes?.Count ?? 0}) must match channelCount ({ChannelCount}).");
        }
        else
        {
            for (int i = 0; i < ChannelOutputModes.Count; i++)
            {
                DacOutputMode m = ChannelOutputModes[i];
                if (!Enum.IsDefined(m))
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"DAC '{Name}' channel[{i}] has invalid output mode ({(byte)m}).");
                }
                else if (m == DacOutputMode.Buffered)
                {
                    hasBuffered = true;
                }
            }
        }

        if ((Caps & DacCaps.SelfCalibrate) != 0 && !hasBuffered)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"DAC '{Name}' enables SelfCalibrate without any Buffered output channel.");
        }

        if ((Caps & DacCaps.DualSync) != 0 && ChannelCount < 2)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"DAC '{Name}' enables DualSync with fewer than 2 channels.");
        }

        if ((Caps & DacCaps.DualStream) != 0 &&
            (ChannelCount < 2 || (Caps & DacCaps.DmaStream) == 0))
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"DAC '{Name}' DualStream requires DmaStream and at least 2 channels.");
        }

        if (ChannelCount is > 0 and <= DacFamily.MaxChannels)
        {
            byte validMask = (byte)((1u << ChannelCount) - 1u);
            if ((StreamChannelMask & (byte)~validMask) != 0)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"DAC '{Name}' streamChannelMask (0x{StreamChannelMask:X2}) sets bits beyond channelCount ({ChannelCount}).");
            }
        }

        if (HasDmaStream)
        {
            if (ResolutionBits > 16)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"DAC '{Name}' DMA streaming requires resolution <= 16 bits (got {ResolutionBits}).");
            }

            if (StreamSampleHz == 0u)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"DAC '{Name}' DMA streaming requires StreamSampleHz > 0.");
            }

            if (MaxStreamSamples == 0u || MaxStreamSamples > uint.MaxValue / 4u)
            {
                ctx.Error(Source, "OSCFG_VALUE_RANGE",
                    $"DAC '{Name}' DMA streaming MaxStreamSamples ({MaxStreamSamples}) must be within [1..{uint.MaxValue / 4u}].");
            }

            if (DmaMasterId is 0 or >= 64)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"DAC '{Name}' DMA streaming requires DmaMasterId within [1..63] (got {DmaMasterId}).");
            }

            if (StreamChannelMask == 0 && (Caps & DacCaps.DualStream) == 0)
            {
                ctx.Error(Source, "OSCFG_TOPOLOGY",
                    $"DAC '{Name}' DMA streaming requires non-zero StreamChannelMask or DualStream.");
            }
        }
        else if (StreamChannelMask != 0)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"DAC '{Name}' non-DMA node must have StreamChannelMask == 0.");
        }
    }
}
