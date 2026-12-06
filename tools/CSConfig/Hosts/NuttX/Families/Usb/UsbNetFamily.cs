using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbNetFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint MinNtbBytes = 2048u;
    public const uint MaxNtbBytes = 65535u;
    public const uint DefaultNtbInMaxBytes = 2048u;
    public const uint DefaultNtbOutMaxBytes = 2048u;
    public const uint MinNotifyBufBytes = 32u;
    public const uint MacBytesLength = 6u;
    public const ushort DefaultMaxSegmentSize = 1514;

    public static uint ComputeNotifyBufBytes(uint cacheLineBytes) =>
        Math.Max(MinNotifyBufBytes, Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes));

    public static uint ComputeDefaultStorageBytesPerDevice(uint cacheLineBytes) =>
        checked(DefaultNtbInMaxBytes + DefaultNtbOutMaxBytes + ComputeNotifyBufBytes(cacheLineBytes));

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_usb_net_family_config_t", "<nuttx/typed/backend/usb_net_storage.h>");
    internal static readonly CType DriverConfigStructType =
        new("os_usb_net_driver_config_t", "<nuttx/typed/backend/usb_net_storage.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("netif_prefix", new CStr("usb")),
            new CField("mac", new CBytes([0x02, 0x00, 0x00, 0x00, 0x00, 0x01], MaxBytes: MacBytesLength)),
            new CField("ntb_rx_buf", new CRefStorage(new StorageRequest("proto_usb_net_rx", DefaultNtbOutMaxBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("ntb_rx_bytes", new CInt(DefaultNtbOutMaxBytes, CIntKind.U32)),
            new CField("ntb_tx_buf", new CRefStorage(new StorageRequest("proto_usb_net_tx", DefaultNtbInMaxBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("ntb_tx_bytes", new CInt(DefaultNtbInMaxBytes, CIntKind.U32)),
            new CField("notify_buf", new CRefStorage(new StorageRequest("proto_usb_net_notify", MinNotifyBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("notify_buf_bytes", new CInt(MinNotifyBufBytes, CIntKind.U32)),
            new CField("ntb_in_max_bytes", new CInt(DefaultNtbInMaxBytes, CIntKind.U32)),
            new CField("ntb_out_max_bytes", new CInt(DefaultNtbOutMaxBytes, CIntKind.U32)),
            new CField("fs_mps", new CInt(UsbDescriptorLimits.FsMaxPacketSize, CIntKind.U16)),
            new CField("hs_mps", new CInt(UsbDescriptorLimits.HsMaxPacketSize, CIntKind.U16)),
            new CField("first_interface", new CInt(0u, CIntKind.U8)),
            new CField("interface_count", new CInt(2u, CIntKind.U8)),
            new CField("ep_int_in", new CInt(1u, CIntKind.U8)),
            new CField("ep_bulk_in", new CInt(2u, CIntKind.U8)),
            new CField("ep_bulk_out", new CInt(2u, CIntKind.U8))
        ]);

    internal static readonly CValue DriverConfigValue = new CStruct(
        DriverConfigStructType,
        [
            new CField("reserved", new CInt(0u, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "usb_net",
        ConfigSymbol: "OS_USB_NET",
        DeviceType: new CType("os_usb_net_instance", "<nuttx/typed/backend/usb_net_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/usb_net.h>",
        StorageHeader: "<nuttx/typed/backend/usb_net_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DriverRef BuiltInDriver { get; } = new(
        Symbol: "os_usb_net_driver",
        Compatible: "typed,usb-cdc-ncm",
        Header: "<nuttx/typed/backend/usb_net_storage.h>",
        ConfigSymbol: "OS_USB_NET",
        Family: Ref,
        ConfigSchema: DriverConfigValue);

    public static UsbNetFamily Package { get; } = new();

    private UsbNetFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_USB_NET";

    public string? FingerprintCapTag => "usb_net_cap";

    public string? ResetFunction => "os_usb_net_family_reset";

    public int TeardownOrder => 44;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbNetFunction net)
        {
            string epInfo = net.CompiledAllocation is { } a
                ? $"IF {a.FirstInterface}+{a.InterfaceCount - 1}, Int EP{a.EpIntIn} IN, Bulk EP{a.EpBulkIn} IN / EP{a.EpBulkOut} OUT"
                : "CDC-NCM (uncompiled)";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"CDC-NCM ({epInfo}, prefix '{net.NetifPrefix}', MAC {net.MacAddress}, NTB {net.NtbInMaxBytes}B/{net.NtbOutMaxBytes}B)");
        }

        return null;
    }

    public static DriverSupport Support(
        uint maxDevices = 1,
        uint? storageBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        Support(BuiltInDriver, maxDevices, storageBytes, extraConfigSymbols, file, member);

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        uint? storageBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsUsbNetFamily(driver.Family))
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

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices
        };
        if (storageBytes is uint sb)
            budgets[StorageBytesBudgetKey] = sb;

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            extraConfigSymbols,
            new SourceRef(file, member));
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
            if (!IsUsbNetFamily(device.Family))
                continue;

            count++;
            foreach (var st in device.Storage)
            {
                if (st is not null && string.IsNullOrWhiteSpace(st.MemoryDomain))
                    storageBytes += AlignUp(st.Bytes, Math.Max(minAlign, st.Align));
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
        uint defaultStoragePerDevice = ComputeDefaultStorageBytesPerDevice(effectiveCacheLine);

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minStorageBytes64) = AggregateUsage64(mainDeviceList, effectiveCacheLine);

        foreach (var sup in alsoSupport)
        {
            if (!IsUsbNetFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"USB NET Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"USB NET Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }
            minDevices64 += supDevices64;

            ulong supStorage64 = sup.Budgets is not null && sup.Budgets.TryGetValue(StorageBytesBudgetKey, out uint sb)
                ? sb
                : supDevices64 * defaultStoragePerDevice;

            if (supStorage64 > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB NET Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit.");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB NET Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 += supStorage64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown USB NET AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
                    }
                }
            }
        }

        uint minDevices = (uint)Math.Min(minDevices64, uint.MaxValue);
        uint minStorageBytes = (uint)Math.Min(minStorageBytes64, uint.MaxValue);
        uint finalDevices = minDevices;
        uint finalStorageBytes = minStorageBytes;
        bool hasExplicitStorage = false;

        foreach (var cap in explicitCapacities)
        {
            if (!IsUsbNetFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB NET Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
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
                            $"USB NET Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB NET Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown USB NET capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitStorage && finalDevices > minDevices)
        {
            ulong scaled64 = (ulong)finalStorageBytes +
                (ulong)(finalDevices - minDevices) * defaultStoragePerDevice;
            if (scaled64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                    $"Total USB NET storageBytes requirement ({scaled64}) exceeds 32-bit pool limit.");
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
                $"USB NET Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 USB NET devices.");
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
                $"Board uses {usedDevices64} usb_net function(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} usb_net storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsUsbNetFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_usb_net_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_usb_net_storage_pool",
                ElementType: U8Type,
                Count: maxStorageBytes,
                Align: effectiveCacheLine,
                MemoryDomain: null,
                IsDevicePool: false,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro));
        }

        EmitterHelpers.AppendMergedNamedDomainPools(
            pools,
            deviceList,
            IsUsbNetFamily,
            baseSymbol: "g_os_usb_net_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsUsbNetFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "usb_net", StringComparison.OrdinalIgnoreCase);

    internal static uint AlignUpU32(uint value, uint align)
    {
        ulong aligned = ((value + (ulong)align - 1UL) / align) * align;
        return checked((uint)aligned);
    }

    private static ulong AlignUp(ulong value, ulong align) =>
        ((value + align - 1UL) / align) * align;
}

public sealed class UsbNetFunction : IUsbNetFunctionNode
{
    private readonly StorageRequest ntbRxStorage;
    private readonly StorageRequest ntbTxStorage;
    private readonly StorageRequest notifyStorage;

    private UsbNetFunction(
        string name,
        IDeviceNode parent,
        string interfaceName,
        string macAddress,
        uint ntbInMaxBytes,
        uint ntbOutMaxBytes,
        string netifPrefix,
        byte? intInEp,
        byte? bulkInEp,
        byte? bulkOutEp,
        CompiledUsbFunctionAllocation? compiledAllocation,
        SourceRef source)
    {
        Name = name;
        Parent = parent;
        InterfaceName = interfaceName;
        MacAddress = macAddress;
        NtbInMaxBytes = ntbInMaxBytes;
        NtbOutMaxBytes = ntbOutMaxBytes;
        NetifPrefix = netifPrefix;
        ManualIntInEp = intInEp;
        ManualBulkInEp = bulkInEp;
        ManualBulkOutEp = bulkOutEp;
        CompiledAllocation = compiledAllocation;
        Source = source;

        uint cacheLine = ResolveCacheLineBytes(parent);
        uint maxMps = ResolveMaxMps(parent, compiledAllocation);
        uint alignUnit = Math.Max(maxMps, cacheLine);
        NtbRxBytes = ntbOutMaxBytes >= UsbNetFamily.MinNtbBytes && ntbOutMaxBytes <= UsbNetFamily.MaxNtbBytes
            ? UsbNetFamily.AlignUpU32(ntbOutMaxBytes, alignUnit)
            : UsbNetFamily.DefaultNtbOutMaxBytes;
        NtbTxBytes = ntbInMaxBytes >= UsbNetFamily.MinNtbBytes && ntbInMaxBytes <= UsbNetFamily.MaxNtbBytes
            ? UsbNetFamily.AlignUpU32(ntbInMaxBytes, alignUnit)
            : UsbNetFamily.DefaultNtbInMaxBytes;
        NotifyBufBytes = UsbNetFamily.ComputeNotifyBufBytes(cacheLine);

        ntbRxStorage = new StorageRequest($"{name}_ntb_rx_buf", NtbRxBytes, cacheLine);
        ntbTxStorage = new StorageRequest($"{name}_ntb_tx_buf", NtbTxBytes, cacheLine);
        notifyStorage = new StorageRequest($"{name}_notify_buf", NotifyBufBytes, cacheLine);
    }

    private static uint ResolveCacheLineBytes(IDeviceNode parent) =>
        parent is IUsbDeviceNode usb
            ? usb.CacheLineBytes
            : FamilyDmaValidation.ResolveDcacheLineBytes(null);

    public static UsbNetFunction CreateNcm(
        string name,
        IUsbDeviceNode parent,
        string interfaceName = "USB Ethernet (NCM)",
        string macAddress = "02:49:43:53:72:30",
        uint ntbInMaxBytes = UsbNetFamily.DefaultNtbInMaxBytes,
        uint ntbOutMaxBytes = UsbNetFamily.DefaultNtbOutMaxBytes,
        string netifPrefix = "usb",
        byte? intInEp = null,
        byte? bulkInEp = null,
        byte? bulkOutEp = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(parent);
        return new UsbNetFunction(
            name,
            parent,
            interfaceName ?? string.Empty,
            macAddress ?? string.Empty,
            ntbInMaxBytes,
            ntbOutMaxBytes,
            netifPrefix ?? string.Empty,
            intInEp,
            bulkInEp,
            bulkOutEp,
            compiledAllocation: null,
            new SourceRef(callerFile, callerMember));
    }

    public string Name { get; }
    public IDeviceNode Parent { get; }
    public FamilyRef Family => UsbNetFamily.Ref;
    public DriverRef Driver => UsbNetFamily.BuiltInDriver;
    public SourceRef Source { get; }
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [ntbRxStorage, ntbTxStorage, notifyStorage];
    public CValue HwConfig => UsbNetFamily.DriverConfigValue;

    public UsbFunctionKind FunctionKind => UsbFunctionKind.CdcNcm;
    public string InterfaceName { get; }
    public string MacAddress { get; }
    public ushort MaxSegmentSize => UsbNetFamily.DefaultMaxSegmentSize;
    public string NetifPrefix { get; }
    public uint NtbInMaxBytes { get; }
    public uint NtbOutMaxBytes { get; }
    public uint NtbRxBytes { get; }
    public uint NtbTxBytes { get; }
    public uint NotifyBufBytes { get; }
    public byte? ManualIntInEp { get; }
    public byte? ManualBulkInEp { get; }
    public byte? ManualBulkOutEp { get; }
    public CompiledUsbFunctionAllocation? CompiledAllocation { get; }

    public IUsbFunctionNode WithCompiledAllocation(IDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation)
    {
        ArgumentNullException.ThrowIfNull(compiledParent);
        ArgumentNullException.ThrowIfNull(allocation);
        return new UsbNetFunction(
            Name,
            compiledParent,
            InterfaceName,
            MacAddress,
            NtbInMaxBytes,
            NtbOutMaxBytes,
            NetifPrefix,
            ManualIntInEp,
            ManualBulkInEp,
            ManualBulkOutEp,
            allocation,
            Source);
    }

    public CValue FamilyConfig
    {
        get
        {
            var alloc = CompiledAllocation;
            ushort fsMps = alloc?.FsMps ?? UsbDescriptorLimits.FsMaxPacketSize;
            ushort hsMps = alloc?.HsMps ?? (ushort)ResolveMaxMps(Parent, alloc);
            // Single-source MAC bytes compiled by UsbCompositeCompiler (zero duplicate MAC parsing)
            byte[] macBytes = alloc?.MacBytes is { Length: 6 } mb ? mb : [];
            return new CStruct(
                UsbNetFamily.Ref.FamilyConfigType,
                [
                    new CField("netif_prefix", new CStr(NetifPrefix)),
                    new CField("mac", new CBytes(macBytes, MaxBytes: UsbNetFamily.MacBytesLength)),
                    new CField("ntb_rx_buf", new CRefStorage(ntbRxStorage)),
                    new CField("ntb_rx_bytes", new CInt(NtbRxBytes, CIntKind.U32)),
                    new CField("ntb_tx_buf", new CRefStorage(ntbTxStorage)),
                    new CField("ntb_tx_bytes", new CInt(NtbTxBytes, CIntKind.U32)),
                    new CField("notify_buf", new CRefStorage(notifyStorage)),
                    new CField("notify_buf_bytes", new CInt(NotifyBufBytes, CIntKind.U32)),
                    new CField("ntb_in_max_bytes", new CInt(NtbInMaxBytes, CIntKind.U32)),
                    new CField("ntb_out_max_bytes", new CInt(NtbOutMaxBytes, CIntKind.U32)),
                    new CField("fs_mps", new CInt(fsMps, CIntKind.U16)),
                    new CField("hs_mps", new CInt(hsMps, CIntKind.U16)),
                    new CField("first_interface", new CInt(alloc?.FirstInterface ?? 0u, CIntKind.U8)),
                    new CField("interface_count", new CInt(alloc?.InterfaceCount ?? 2u, CIntKind.U8)),
                    new CField("ep_int_in", new CInt(alloc?.EpIntIn ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_in", new CInt(alloc?.EpBulkIn ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_out", new CInt(alloc?.EpBulkOut ?? 0u, CIntKind.U8))
                ]);
        }
    }

    public void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (Parent is not IUsbDeviceNode)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"USB NET function '{Name}' parent must be an IUsbDeviceNode.");
        }

        if (string.IsNullOrEmpty(NetifPrefix) || NetifPrefix.Length > 10 ||
            !NetifPrefix.All(static c => c is (>= 'A' and <= 'Z') or (>= 'a' and <= 'z')))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB NET function '{Name}' netifPrefix '{NetifPrefix}' must be 1..10 ASCII letters ([A-Za-z]).");
        }

        if (NtbInMaxBytes < UsbNetFamily.MinNtbBytes || NtbInMaxBytes > UsbNetFamily.MaxNtbBytes)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB NET function '{Name}' ntbInMaxBytes ({NtbInMaxBytes}) must be within [{UsbNetFamily.MinNtbBytes}, {UsbNetFamily.MaxNtbBytes}].");
        }

        if (NtbOutMaxBytes < UsbNetFamily.MinNtbBytes || NtbOutMaxBytes > UsbNetFamily.MaxNtbBytes)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB NET function '{Name}' ntbOutMaxBytes ({NtbOutMaxBytes}) must be within [{UsbNetFamily.MinNtbBytes}, {UsbNetFamily.MaxNtbBytes}].");
        }

        if (CompiledAllocation is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB NET function '{Name}' has not been compiled by UsbCompositeCompiler.");
        }
        else if (CompiledAllocation.MacBytes is not { Length: 6 } mac || (mac[0] & 0x03) != 0x02)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB NET function '{Name}' compiled MAC bytes must be a 6-byte locally administered unicast address.");
        }
    }

    private static uint ResolveMaxMps(IDeviceNode parent, CompiledUsbFunctionAllocation? alloc)
    {
        if (alloc is not null)
            return Math.Max((uint)alloc.HsMps, (uint)alloc.FsMps);

        return parent is IUsbDeviceNode usb && usb.Phy == UsbPhyKind.ExternalUlpiHs
            ? UsbDescriptorLimits.HsMaxPacketSize
            : UsbDescriptorLimits.FsMaxPacketSize;
    }
}
