using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IAdcStreamNode : IDeviceNode
{
    byte ResolutionBits { get; }
    byte ChannelCount { get; }
    AdcInputMode InputMode { get; }
    uint FullScaleCode { get; }
    uint VrefUv { get; }
    uint ActualSampleHz { get; }
    uint RingFrames { get; }
}

public sealed class AdcStreamFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string RingBytesBudgetKey = "ringBytes";
    public const uint DefaultRingBytes = 1024u;

    private const string AdcStreamPublicHeader = "<nuttx/typed/adc_stream.h>";
    private const string AdcStreamBackendHeader = "<nuttx/typed/backend/adc_stream.h>";
    private const string AdcStreamStorageHeader = "<nuttx/typed/backend/adc_stream_storage.h>";

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_adc_stream_family_config_t", AdcStreamBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("resolution_bits", new CInt(16, CIntKind.U8)),
            new CField("channel_count", new CInt(1, CIntKind.U8)),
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

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_ADC_STREAM";

    public string? FingerprintCapTag => "adc_stream_cap";

    public string? ResetFunction => "os_adc_stream_family_reset";

    public int TeardownOrder => 25;

    public string? DescribeDevice(IDeviceNode node)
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
        int maxDevices = 1,
        uint? ringBytes = null,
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
        if (maxDevices <= 0)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                "ADC stream DriverSupport maxDevices must be greater than 0.");
        }

        uint effectiveRingBytes = ringBytes ?? checked((uint)maxDevices * DefaultRingBytes);
        return new DriverSupport(
            driver,
            (uint)maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [RingBytesBudgetKey] = effectiveRingBytes },
            ["OS_DMA"],
            new SourceRef(file, member),
            [TransportMode.Dma]);
    }

    public static FamilyCapacity Max(
        int? devices = null,
        uint? ringBytes = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is int d)
        {
            if (d < 0)
                throw new ArgumentOutOfRangeException(nameof(devices), "ADC stream capacity devices must be non-negative.");
            limits[DevicesBudgetKey] = (uint)d;
        }
        if (ringBytes is uint rb)
            limits[RingBytesBudgetKey] = rb;

        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0;
        uint ringBytes = 0;

        foreach (var d in devices)
        {
            if (!IsAdcStreamFamily(d.Family))
                continue;

            checked { count++; }
            foreach (var st in d.Storage)
            {
                if (st is not null && string.IsNullOrWhiteSpace(st.MemoryDomain))
                    checked { ringBytes += st.Bytes; }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = count,
            [RingBytesBudgetKey] = ringBytes
        };
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null) =>
        MergeCapacity(mainDevices, alsoSupport, explicitCapacities, ctx, defaultCapacitySource, cacheLineBytes: 0u);

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        var mainDeviceList = mainDevices as IReadOnlyList<IDeviceNode> ?? mainDevices.ToArray();
        uint effectiveCacheLine = FamilyDmaValidation.ResolveFamilyCacheLineBytes(cacheLineBytes, mainDeviceList);
        var mainUsage = AggregateUsage(mainDeviceList);
        uint minDevices = mainUsage[DevicesBudgetKey];
        uint minRingBytes = mainUsage[RingBytesBudgetKey];

        foreach (var sup in alsoSupport)
        {
            if (!IsAdcStreamFamily(sup.Driver.Family))
                continue;

            checked { minDevices += sup.MaxDevices; }
            uint supRing = sup.Budgets is not null && sup.Budgets.TryGetValue(RingBytesBudgetKey, out uint b)
                ? b
                : checked(sup.MaxDevices * DefaultRingBytes);
            if (supRing > 0u && (supRing % effectiveCacheLine) != 0u)
            {
                var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"ADC stream Firmware.AlsoSupport ringBytes ({supRing}) must be 0 or a multiple of {effectiveCacheLine}-byte cache line.");
            }
            checked { minRingBytes += supRing; }
        }

        uint finalDevices = minDevices;
        uint finalRingBytes = minRingBytes;
        bool hasExplicitRingBytes = false;

        foreach (var cap in explicitCapacities)
        {
            if (!IsAdcStreamFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"ADC stream Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == RingBytesBudgetKey)
                {
                    hasExplicitRingBytes = true;
                    if (value > 0u && (value % effectiveCacheLine) != 0u)
                    {
                        ctx.Error(src, "OSCFG_DMA_DOMAIN",
                            $"ADC stream Firmware.Capacity ringBytes ({value}) must be 0 or a multiple of {effectiveCacheLine}-byte cache line.");
                    }
                    else if (value < minRingBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"ADC stream Firmware.Capacity ringBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minRingBytes}).");
                    }
                    else
                    {
                        finalRingBytes = Math.Max(finalRingBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown ADC stream capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{RingBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitRingBytes && finalDevices > minDevices)
        {
            checked
            {
                finalRingBytes += (finalDevices - minDevices) * DefaultRingBytes;
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices,
            [RingBytesBudgetKey] = finalRingBytes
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

        var used = AggregateUsage(boardDevices);
        uint usedDevices = used[DevicesBudgetKey];
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint usedRingBytes = used[RingBytesBudgetKey];
        uint maxRingBytes = firmwareCapacity.GetValueOrDefault(RingBytesBudgetKey, 0u);
        bool ok = true;

        if (usedDevices > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices} ADC stream device(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedRingBytes > maxRingBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedRingBytes} ADC stream ring byte(s), exceeding firmware capacity ({maxRingBytes}).");
            ok = false;
        }

        return ok;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices) =>
        BuildStoragePools(firmwareCapacity, devices, cacheLineBytes: 0u);

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var deviceList = devices as IReadOnlyList<IDeviceNode> ?? devices.ToArray();
        uint effectiveCacheLine = FamilyDmaValidation.ResolveFamilyCacheLineBytes(cacheLineBytes, deviceList);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return pools;

        var devType = deviceList.FirstOrDefault(d => IsAdcStreamFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_adc_stream_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxRingBytes = firmwareCapacity.GetValueOrDefault(RingBytesBudgetKey, 0u);
        if (maxRingBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_adc_stream_ring_pool",
                ElementType: U8Type,
                Count: maxRingBytes,
                Align: effectiveCacheLine,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        EmitterHelpers.AppendMergedNamedDomainPools(
            pools,
            deviceList,
            IsAdcStreamFamily,
            baseSymbol: "g_os_adc_stream_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsAdcStreamFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "adc_stream", StringComparison.OrdinalIgnoreCase);
}

public abstract class AdcStreamNodeBase : IAdcStreamNode, IDmaTransportNode
{
    private StorageRequest? ringStorage;

    protected AdcStreamNodeBase(
        string name,
        byte resolutionBits,
        byte channelCount,
        AdcInputMode inputMode,
        uint fullScaleCode,
        uint vrefUv,
        uint actualSampleHz,
        uint ringFrames,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        ResolutionBits = resolutionBits;
        ChannelCount = channelCount;
        InputMode = inputMode;
        FullScaleCode = fullScaleCode;
        VrefUv = vrefUv;
        ActualSampleHz = actualSampleHz;
        RingFrames = ringFrames;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? name : callerMember);
    }

    public string Name { get; }
    public virtual IDeviceNode? Parent => null;
    public FamilyRef Family => AdcStreamFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage =>
        RingStorage is { } s ? [s] : [];

    public byte ResolutionBits { get; }
    public byte ChannelCount { get; }
    public AdcInputMode InputMode { get; }
    public uint FullScaleCode { get; }
    public uint VrefUv { get; }
    public uint ActualSampleHz { get; }
    public uint RingFrames { get; }

    public bool UsesDmaTransport => true;

    protected virtual IChip? Chip => null;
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
            uint align = EffectiveCacheLineBytes;
            if (ringStorage is null || ringStorage.Bytes != bytes || ringStorage.Align != align)
                ringStorage = new StorageRequest($"{Name}_ring", bytes, align, RingMemoryDomain);
            return ringStorage;
        }
    }

    public CValue FamilyConfig => new CStruct(
        AdcStreamFamily.Ref.FamilyConfigType,
        [
            new CField("resolution_bits", new CInt(ResolutionBits, CIntKind.U8)),
            new CField("channel_count", new CInt(ChannelCount, CIntKind.U8)),
            new CField("input_mode", AdcFamily.MapInputMode(InputMode)),
            new CField("full_scale_code", new CInt(FullScaleCode, CIntKind.U32)),
            new CField("vref_uv", new CInt(VrefUv, CIntKind.U32)),
            new CField("actual_sample_hz", new CInt(ActualSampleHz, CIntKind.U32)),
            new CField("ring_frames", new CInt(RingFrames, CIntKind.U32))
        ]);

    public virtual void Validate(ValidationContext ctx)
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
