using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IJpegNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class JpegFamily : IFamilyPackage
{
    public const string FamilyKind = "jpeg";
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    // Default per-device AXI staging budget: 2 x 12,288 B MCU ping-pong + 2 x 4,096 B bitstream ping-pong.
    public const uint DefaultStorageBytesPerDevice = 32_768u;

    private const string JpegPublicHeader = "<nuttx/typed/jpeg.h>";
    private const string JpegBackendHeader = "<nuttx/typed/backend/jpeg.h>";
    private const string JpegStorageHeader = "<nuttx/typed/backend/jpeg_storage.h>";

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_jpeg_family_config_t", JpegBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_JPEG",
        DeviceType: new CType("os_jpeg_dev", JpegStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: JpegPublicHeader,
        StorageHeader: JpegStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static JpegFamily Package { get; } = new();

    private JpegFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_JPEG";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_jpeg_family_reset";

    public int TeardownOrder => 46;

    public string? DescribeDevice(IDeviceNode node) =>
        node is IJpegNode ? "hardware JPEG codec" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        uint? storageBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsJpegFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: JPEG DriverSupport maxDevices must be greater than 0.");
        }

        ulong effectiveStorageBytes64 = storageBytes is uint sb
            ? sb
            : (ulong)maxDevices * DefaultStorageBytesPerDevice;
        if (effectiveStorageBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                storageBytes.HasValue ? nameof(storageBytes) : nameof(maxDevices),
                $"OSCFG_DMA_DOMAIN: Computed JPEG storage size ({effectiveStorageBytes64} bytes) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [StorageBytesBudgetKey] = (uint)effectiveStorageBytes64
        };

        List<string>? resolvedExtras = null;
        if (extraConfigSymbols is { Count: > 0 })
        {
            resolvedExtras = new List<string>(extraConfigSymbols);
        }
        if (driver.SupportsDma)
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
            driver.SupportsDma ? [TransportMode.Dma] : null);
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        uint? storageBytes = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        if (storageBytes is uint sb)
            limits[StorageBytesBudgetKey] = sb;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        var (count64, storageBytes64) = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue),
            [StorageBytesBudgetKey] = (uint)Math.Min(storageBytes64, uint.MaxValue)
        };
    }

    private static (ulong Devices, ulong StorageBytes) AggregateUsage64(
        IEnumerable<IDeviceNode> devices,
        uint cacheLineBytes = 0u)
    {
        ulong count = 0UL;
        ulong storageBytes = 0UL;
        ulong minAlign = Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes);

        foreach (var device in devices)
        {
            if (!IsJpegFamily(device.Family))
                continue;

            count = SaturatingAdd(count, 1UL);
            foreach (var st in device.Storage)
            {
                if (st is not null && st.Bytes > 0u && string.IsNullOrWhiteSpace(st.MemoryDomain))
                {
                    ulong align = Math.Max(minAlign, st.Align);
                    storageBytes = SaturatingAdd(storageBytes, AlignUpSaturating(st.Bytes, align));
                }
            }
        }

        return (count, storageBytes);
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

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minStorageBytes64) = AggregateUsage64(mainDeviceList, effectiveCacheLine);

        foreach (var sup in alsoSupport)
        {
            if (!IsJpegFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"JPEG Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"JPEG Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }
            minDevices64 = SaturatingAdd(minDevices64, supDevices64);

            ulong supStorage64 = sup.Budgets is not null && sup.Budgets.TryGetValue(StorageBytesBudgetKey, out uint sb)
                ? sb
                : SaturatingMul(supDevices64, DefaultStorageBytesPerDevice);

            if (supStorage64 > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"JPEG Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"JPEG Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 = SaturatingAdd(minStorageBytes64, supStorage64);

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown JPEG AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
                    }
                }
            }
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"Total JPEG devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        if (minStorageBytes64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                $"Total JPEG storageBytes requirement ({minStorageBytes64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
            minStorageBytes64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint minStorageBytes = (uint)minStorageBytes64;
        uint finalDevices = minDevices;
        uint finalStorageBytes = minStorageBytes;
        bool hasExplicitStorage = false;

        foreach (var cap in explicitCapacities)
        {
            if (!IsJpegFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"JPEG Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == StorageBytesBudgetKey)
                {
                    hasExplicitStorage = true;
                    if (value > 0u && (value % effectiveCacheLine) != 0u)
                    {
                        ctx.Error(src, "OSCFG_DMA_DOMAIN",
                            $"JPEG Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"JPEG Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown JPEG capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitStorage && finalDevices > minDevices)
        {
            ulong scaled64 = SaturatingAdd(
                finalStorageBytes,
                SaturatingMul((ulong)(finalDevices - minDevices), DefaultStorageBytesPerDevice));
            if (scaled64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                    $"Total JPEG storageBytes requirement ({scaled64}) exceeds 32-bit firmware pool limit ({uint.MaxValue} bytes).");
                finalStorageBytes = uint.MaxValue;
            }
            else
            {
                finalStorageBytes = (uint)scaled64;
            }
        }

        if (finalDevices == 0u && finalStorageBytes > 0u)
        {
            ctx.Error(defaultSrc, "OSCFG_CONFIG_MISSING",
                $"JPEG Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 JPEG devices.");
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices,
            [StorageBytesBudgetKey] = finalStorageBytes
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource) =>
        CheckSubset(boardDevices, firmwareCapacity, ctx, boardSource, cacheLineBytes: 0u);

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource,
        uint cacheLineBytes)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        var (usedDevices64, usedStorageBytes64) = AggregateUsage64(boardDevices, cacheLineBytes);
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        bool ok = true;

        if (usedDevices64 > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices64} JPEG device(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} JPEG storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsJpegFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_jpeg_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_jpeg_storage",
                ElementType: U8Type,
                Count: maxStorageBytes,
                Align: effectiveCacheLine,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        StorageLayoutBuilder.AppendMergedNamedDomainPools(
            pools,
            deviceList,
            IsJpegFamily,
            baseSymbol: "g_os_jpeg_domain_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsJpegFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    private static ulong SaturatingAdd(ulong a, ulong b) =>
        a <= ulong.MaxValue - b ? a + b : ulong.MaxValue;

    private static ulong SaturatingMul(ulong a, ulong b) =>
        a == 0UL || b == 0UL ? 0UL : (a <= ulong.MaxValue / b ? a * b : ulong.MaxValue);

    private static ulong AlignUpSaturating(ulong value, ulong align)
    {
        if (align <= 1UL)
            return value;
        ulong rem = value % align;
        return rem == 0UL ? value : SaturatingAdd(value, align - rem);
    }
}

public abstract record JpegNodeBase : DeviceNode, IJpegNode, IBindableDeviceNode, IDmaTransportNode
{
    protected JpegNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => JpegFamily.Ref;
    public uint Flags { get; init; }
    public virtual bool UsesDmaTransport => true;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        JpegFamily.Ref.FamilyConfigType,
        [
            new CField("flags", new CInt(Flags, CIntKind.U32))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (Flags != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"JPEG '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
