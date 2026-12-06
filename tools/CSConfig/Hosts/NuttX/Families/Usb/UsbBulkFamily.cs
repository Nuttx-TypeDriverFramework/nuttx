using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbBulkFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint DefaultRxBufBytes = 2048u;
    public const uint DefaultTxBufBytes = 2048u;
    public const uint MaxBufBytes = 65536u;
    public const uint DefaultStorageBytesPerDevice = DefaultRxBufBytes + DefaultTxBufBytes;

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_usb_bulk_family_config_t", "<nuttx/typed/backend/usb_bulk_storage.h>");
    internal static readonly CType DriverConfigStructType =
        new("os_usb_bulk_driver_config_t", "<nuttx/typed/backend/usb_bulk_storage.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("rx_buf", new CRefStorage(new StorageRequest("proto_usb_bulk_rx", DefaultRxBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("rx_buf_bytes", new CInt(DefaultRxBufBytes, CIntKind.U32)),
            new CField("tx_buf", new CRefStorage(new StorageRequest("proto_usb_bulk_tx", DefaultTxBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("tx_buf_bytes", new CInt(DefaultTxBufBytes, CIntKind.U32)),
            new CField("fs_mps", new CInt(UsbDescriptorLimits.FsMaxPacketSize, CIntKind.U16)),
            new CField("hs_mps", new CInt(UsbDescriptorLimits.HsMaxPacketSize, CIntKind.U16)),
            new CField("first_interface", new CInt(0u, CIntKind.U8)),
            new CField("ep_bulk_in", new CInt(1u, CIntKind.U8)),
            new CField("ep_bulk_out", new CInt(1u, CIntKind.U8))
        ]);

    internal static readonly CValue DriverConfigValue = new CStruct(
        DriverConfigStructType,
        [
            new CField("reserved", new CInt(0u, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "usb_bulk",
        ConfigSymbol: "OS_USB_BULK",
        DeviceType: new CType("os_usb_bulk_instance", "<nuttx/typed/backend/usb_bulk_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/usb_bulk.h>",
        StorageHeader: "<nuttx/typed/backend/usb_bulk_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DriverRef BuiltInDriver { get; } = new(
        Symbol: "os_usb_bulk_driver",
        Compatible: "typed,usb-vendor-bulk",
        Header: "<nuttx/typed/backend/usb_bulk_storage.h>",
        ConfigSymbol: "OS_USB_BULK",
        Family: Ref,
        ConfigSchema: DriverConfigValue);

    public static UsbBulkFamily Package { get; } = new();

    private UsbBulkFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_USB_BULK";

    public string? FingerprintCapTag => "usb_bulk_cap";

    public string? ResetFunction => "os_usb_bulk_family_reset";

    public int TeardownOrder => 42;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbBulkFunction bulk)
        {
            string epInfo = bulk.CompiledAllocation is { } a
                ? $"IF {a.FirstInterface}, Bulk EP{a.EpBulkIn} IN / EP{a.EpBulkOut} OUT"
                : "Vendor Bulk (uncompiled)";
            string winUsb = !string.IsNullOrWhiteSpace(bulk.WinUsbInterfaceGuid) ? ", WinUSB" : string.Empty;
            return string.Create(
                CultureInfo.InvariantCulture,
                $"Vendor Bulk ({epInfo}{winUsb}, RX {bulk.RxBufBytes}B, TX {bulk.TxBufBytes}B)");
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
        if (!IsUsbBulkFamily(driver.Family))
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

        ulong effectiveBytes64 = storageBytes is uint sb
            ? sb
            : (ulong)maxDevices * DefaultStorageBytesPerDevice;
        if (effectiveBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                storageBytes.HasValue ? nameof(storageBytes) : nameof(maxDevices),
                $"OSCFG_DMA_DOMAIN: Computed USB bulk storage size ({effectiveBytes64} bytes) exceeds 32-bit pool limit.");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [StorageBytesBudgetKey] = (uint)effectiveBytes64
        };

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
            if (!IsUsbBulkFamily(device.Family))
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

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        var (minDevices64, minStorageBytes64) = AggregateUsage64(mainDeviceList, effectiveCacheLine);

        foreach (var sup in alsoSupport)
        {
            if (!IsUsbBulkFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"USB bulk Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"USB bulk Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
                }
                supDevices64 = Math.Max(supDevices64, explicitSupDevs);
            }
            minDevices64 += supDevices64;

            ulong supStorage64 = sup.Budgets is not null && sup.Budgets.TryGetValue(StorageBytesBudgetKey, out uint sb)
                ? sb
                : supDevices64 * DefaultStorageBytesPerDevice;

            if (supStorage64 > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB bulk Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit.");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB bulk Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 += supStorage64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown USB bulk AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
            if (!IsUsbBulkFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB bulk Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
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
                            $"USB bulk Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB bulk Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown USB bulk capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitStorage && finalDevices > minDevices)
        {
            ulong scaled64 = (ulong)finalStorageBytes +
                (ulong)(finalDevices - minDevices) * DefaultStorageBytesPerDevice;
            if (scaled64 > uint.MaxValue)
            {
                ctx.Error(defaultSrc, "OSCFG_DMA_DOMAIN",
                    $"Total USB bulk storageBytes requirement ({scaled64}) exceeds 32-bit pool limit.");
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
                $"USB bulk Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 USB bulk devices.");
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
                $"Board uses {usedDevices64} usb_bulk function(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} usb_bulk storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsUsbBulkFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_usb_bulk_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_usb_bulk_storage_pool",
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
            IsUsbBulkFamily,
            baseSymbol: "g_os_usb_bulk_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsUsbBulkFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "usb_bulk", StringComparison.OrdinalIgnoreCase);

    private static ulong AlignUp(ulong value, ulong align) =>
        ((value + align - 1UL) / align) * align;
}

public sealed class UsbBulkFunction : IUsbBulkFunctionNode
{
    private readonly StorageRequest rxBufStorage;
    private readonly StorageRequest txBufStorage;

    private UsbBulkFunction(
        string name,
        IDeviceNode parent,
        string interfaceName,
        string? winUsbInterfaceGuid,
        uint rxBufBytes,
        uint txBufBytes,
        byte? bulkInEp,
        byte? bulkOutEp,
        CompiledUsbFunctionAllocation? compiledAllocation,
        SourceRef source)
    {
        Name = name;
        Parent = parent;
        InterfaceName = interfaceName;
        WinUsbInterfaceGuid = winUsbInterfaceGuid;
        RxBufBytes = rxBufBytes;
        TxBufBytes = txBufBytes;
        ManualBulkInEp = bulkInEp;
        ManualBulkOutEp = bulkOutEp;
        CompiledAllocation = compiledAllocation;
        Source = source;

        uint cacheLine = ResolveCacheLineBytes(parent);
        rxBufStorage = new StorageRequest($"{name}_rx_buf", rxBufBytes, cacheLine);
        txBufStorage = new StorageRequest($"{name}_tx_buf", txBufBytes, cacheLine);
    }

    public static UsbBulkFunction Create(
        string name,
        IUsbDeviceNode parent,
        string interfaceName = "USB Vendor Bulk",
        string? winUsbInterfaceGuid = null,
        uint rxBufBytes = UsbBulkFamily.DefaultRxBufBytes,
        uint txBufBytes = UsbBulkFamily.DefaultTxBufBytes,
        byte? bulkInEp = null,
        byte? bulkOutEp = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(parent);
        return new UsbBulkFunction(
            name,
            parent,
            interfaceName ?? string.Empty,
            winUsbInterfaceGuid,
            rxBufBytes,
            txBufBytes,
            bulkInEp,
            bulkOutEp,
            compiledAllocation: null,
            new SourceRef(callerFile, callerMember));
    }

    public string Name { get; }
    public IDeviceNode Parent { get; }
    public FamilyRef Family => UsbBulkFamily.Ref;
    public DriverRef Driver => UsbBulkFamily.BuiltInDriver;
    public SourceRef Source { get; }
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [rxBufStorage, txBufStorage];
    public CValue HwConfig => UsbBulkFamily.DriverConfigValue;

    public UsbFunctionKind FunctionKind => UsbFunctionKind.VendorBulk;
    public string InterfaceName { get; }
    public string? WinUsbInterfaceGuid { get; }
    public uint RxBufBytes { get; }
    public uint TxBufBytes { get; }
    public byte? ManualIntInEp => null;
    public byte? ManualBulkInEp { get; }
    public byte? ManualBulkOutEp { get; }
    public CompiledUsbFunctionAllocation? CompiledAllocation { get; }

    public IUsbFunctionNode WithCompiledAllocation(IDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation)
    {
        ArgumentNullException.ThrowIfNull(compiledParent);
        ArgumentNullException.ThrowIfNull(allocation);
        return new UsbBulkFunction(
            Name,
            compiledParent,
            InterfaceName,
            WinUsbInterfaceGuid,
            RxBufBytes,
            TxBufBytes,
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
            return new CStruct(
                UsbBulkFamily.Ref.FamilyConfigType,
                [
                    new CField("rx_buf", new CRefStorage(rxBufStorage)),
                    new CField("rx_buf_bytes", new CInt(RxBufBytes, CIntKind.U32)),
                    new CField("tx_buf", new CRefStorage(txBufStorage)),
                    new CField("tx_buf_bytes", new CInt(TxBufBytes, CIntKind.U32)),
                    new CField("fs_mps", new CInt(fsMps, CIntKind.U16)),
                    new CField("hs_mps", new CInt(hsMps, CIntKind.U16)),
                    new CField("first_interface", new CInt(alloc?.FirstInterface ?? 0u, CIntKind.U8)),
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
                $"USB bulk function '{Name}' parent must be an IUsbDeviceNode.");
        }

        uint cacheLine = ResolveCacheLineBytes(Parent);
        uint maxMps = ResolveMaxMps(Parent, CompiledAllocation);
        uint minRxAlign = Math.Max(maxMps, cacheLine);

        if (RxBufBytes < minRxAlign || RxBufBytes > UsbBulkFamily.MaxBufBytes ||
            (RxBufBytes % minRxAlign) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB bulk function '{Name}' RxBufBytes ({RxBufBytes}) must be a multiple of {minRxAlign} within [{minRxAlign}, {UsbBulkFamily.MaxBufBytes}].");
        }

        if (TxBufBytes < maxMps || TxBufBytes > UsbBulkFamily.MaxBufBytes ||
            (TxBufBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB bulk function '{Name}' TxBufBytes ({TxBufBytes}) must be a multiple of {cacheLine} within [{maxMps}, {UsbBulkFamily.MaxBufBytes}].");
        }

        if (CompiledAllocation is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB bulk function '{Name}' has not been compiled by UsbCompositeCompiler.");
        }
    }

    private static uint ResolveCacheLineBytes(IDeviceNode parent) =>
        parent is IUsbDeviceNode usb
            ? usb.CacheLineBytes
            : FamilyDmaValidation.ResolveDcacheLineBytes(null);

    private static uint ResolveMaxMps(IDeviceNode parent, CompiledUsbFunctionAllocation? alloc)
    {
        if (alloc is not null)
            return Math.Max((uint)alloc.HsMps, (uint)alloc.FsMps);

        return parent is IUsbDeviceNode usb && usb.Phy == UsbPhyKind.ExternalUlpiHs
            ? UsbDescriptorLimits.HsMaxPacketSize
            : UsbDescriptorLimits.FsMaxPacketSize;
    }
}
