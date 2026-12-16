using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IAdcStreamNode : IDeviceNode
{
    byte ResolutionBits { get; }
    byte ChannelCount { get; }
    byte DmaMasterId { get; }
    AdcInputMode InputMode { get; }
    uint FullScaleCode { get; }
    uint VrefUv { get; }
    uint ActualSampleHz { get; }
    uint RingFrames { get; }
}

public sealed class AdcStreamFamily : FamilyPackageBase
{
    public const uint DefaultRingBytes = 1024u;

    private const string AdcStreamPublicHeader = "<nuttx/typed/adc_stream.h>";
    private const string AdcStreamBackendHeader = "<nuttx/typed/backend/adc_stream.h>";
    private const string AdcStreamStorageHeader = "<nuttx/typed/backend/adc_stream_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_adc_stream_family_config_t", AdcStreamBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("resolution_bits", new CInt(16, CIntKind.U8)),
            new CField("channel_count", new CInt(1, CIntKind.U8)),
            new CField("dma_master_id", new CInt(1, CIntKind.U8)),
            new CField("input_mode", AdcFamily.MapInputMode(AdcInputMode.SingleEnded)),
            new CField("full_scale_code", new CInt(65535u, CIntKind.U32)),
            new CField("vref_uv", new CInt(3_300_000u, CIntKind.U32)),
            new CField("actual_sample_hz", new CInt(20_000u, CIntKind.U32)),
            new CField("ring_frames", new CInt(256u, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "adc_stream",
        ConfigSymbol: "OS_ADC_STREAM",
        DeviceType: new CType("os_adc_stream_dev", AdcStreamStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: AdcStreamPublicHeader,
        StorageHeader: AdcStreamStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static AdcStreamFamily Package { get; } = new();

    private AdcStreamFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_ADC_STREAM";

    public override string? ResetFunction => "os_adc_stream_family_reset";

    public override int TeardownOrder => 25;

    public override bool IsSessionParked => true;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IAdcStreamNode s)
            return null;

        string mode = s.InputMode == AdcInputMode.Differential ? "diff" : "single";
        return string.Create(
            CultureInfo.InvariantCulture,
            $"{s.ResolutionBits}-bit {mode}, {s.ChannelCount} ch @ {s.ActualSampleHz} Hz, ring={s.RingFrames} frames");
    }

    public static DriverSupport Support(
        DriverRef driver,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsAdcStreamFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        return new DriverSupport(
            driver,
            ["OS_DMA"],
            new SourceRef(file, member),
            [TransportMode.Dma]);
    }

    public static bool IsAdcStreamFamily(FamilyRef? f) =>
        IsFamilyName(f, "adc_stream");
}

public abstract record AdcStreamNodeBase : DeviceNode, IAdcStreamNode, IBindableDeviceNode, IDmaTransportNode
{
    private IChip? boundChip;
    private StorageRequest? ringStorage;

    protected AdcStreamNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => AdcStreamFamily.Ref;
    public override IEnumerable<StorageRequest> Storage =>
        RingStorage is { } s ? [s] : [];

    public abstract byte ResolutionBits { get; }
    public abstract byte ChannelCount { get; }
    public abstract byte DmaMasterId { get; }
    public abstract AdcInputMode InputMode { get; }
    public abstract uint FullScaleCode { get; }
    public abstract uint VrefUv { get; }
    public abstract uint ActualSampleHz { get; }
    public required uint RingFrames { get; init; }

    public bool UsesDmaTransport => true;

    protected virtual IChip? Chip => boundChip;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    public uint EffectiveCacheLineBytes => FamilyDmaValidation.ResolveDcacheLineBytes(Chip, MemoryWindows);

    protected virtual string? RingMemoryDomain => null;

    public uint EffectiveRingBytes
    {
        get
        {
            ulong bytes64 = (ulong)RingFrames * ChannelCount * 2UL;
            return bytes64 > 0UL && bytes64 <= uint.MaxValue ? (uint)bytes64 : 0u;
        }
    }

    protected StorageRequest? RingStorage
    {
        get
        {
            uint bytes = EffectiveRingBytes;
            if (bytes == 0u)
                return null;
            return StorageRequest.GetOrRebuild(ref ringStorage, $"{Name}_ring", bytes, EffectiveCacheLineBytes, RingMemoryDomain);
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
        AdcStreamFamily.Ref.FamilyConfigType,
        [
            new CField("resolution_bits", new CInt(ResolutionBits, CIntKind.U8)),
            new CField("channel_count", new CInt(ChannelCount, CIntKind.U8)),
            new CField("dma_master_id", new CInt(DmaMasterId, CIntKind.U8)),
            new CField("input_mode", AdcFamily.MapInputMode(InputMode)),
            new CField("full_scale_code", new CInt(FullScaleCode, CIntKind.U32)),
            new CField("vref_uv", new CInt(VrefUv, CIntKind.U32)),
            new CField("actual_sample_hz", new CInt(ActualSampleHz, CIntKind.U32)),
            new CField("ring_frames", new CInt(RingFrames, CIntKind.U32))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (ResolutionBits is 0 or > 24)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' resolutionBits ({ResolutionBits}) must be within 1..24.");
        }

        if (ChannelCount is 0 or > 16)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' channelCount ({ChannelCount}) must be within 1..16.");
        }

        if (DmaMasterId is 0 or >= 64)
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"ADC stream '{Name}' DMA streaming requires DmaMasterId within [1..63] (got {DmaMasterId}).");
        }
        else
        {
            FamilyDmaValidation.ValidateDirectionMaster(
                ctx, Source, $"ADC stream '{Name}'", "RX", Driver, MemoryWindows,
                DmaMasterId, (ushort)EffectiveCacheLineBytes);

            if (RingStorage is { } ringReq && Storage.Contains(ringReq))
            {
                FamilyDmaValidation.ValidateBufferPoolReachability(
                    ctx, Source, $"ADC stream '{Name}'", "ring",
                    Chip, MemoryWindows, RingMemoryDomain,
                    1UL << DmaMasterId, $"DMA master ID {DmaMasterId}",
                    EffectiveRingBytes);
            }
        }

        if (!Enum.IsDefined(InputMode))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' inputMode ({InputMode}) is not a valid AdcInputMode value.");
        }

        if (FullScaleCode == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' fullScaleCode must be greater than 0.");
        }

        if (VrefUv == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' vrefUv must be greater than 0.");
        }

        if (ActualSampleHz == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' actualSampleHz must be greater than 0.");
        }

        if (RingFrames < 2u || (RingFrames % 2u) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC stream '{Name}' ringFrames ({RingFrames}) must be an even integer >= 2.");
        }
        else if (ChannelCount > 0)
        {
            ulong totalBytes = (ulong)RingFrames * ChannelCount * 2UL;
            ulong halfRingBytes = (ulong)(RingFrames / 2u) * ChannelCount * 2UL;
            uint cacheLine = EffectiveCacheLineBytes;
            if (totalBytes > uint.MaxValue)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"ADC stream '{Name}' ring buffer size ({totalBytes} bytes) exceeds 32-bit pool limit.");
            }
            else if ((halfRingBytes % cacheLine) != 0UL)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"ADC stream '{Name}' half-ring size ({RingFrames / 2u} frames * {ChannelCount} ch * 2 B = {halfRingBytes} B) must be a multiple of {cacheLine}-byte cache line.");
            }
        }
    }
}
