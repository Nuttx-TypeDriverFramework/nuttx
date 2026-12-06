using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbSerialFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint DefaultRxRingBytes = 2048u;
    public const uint DefaultTxBufBytes = 512u;
    public const uint MaxBufBytes = 65536u;
    public const uint DefaultStorageBytesPerDevice =
        DefaultRxRingBytes + UsbDescriptorLimits.HsMaxPacketSize + DefaultTxBufBytes;

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_usb_serial_family_config_t", "<nuttx/typed/backend/usb_serial_storage.h>");
    internal static readonly CType DriverConfigStructType =
        new("os_usb_serial_driver_config_t", "<nuttx/typed/backend/usb_serial_storage.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("rx_ring_buf", new CRefStorage(new StorageRequest("proto_usb_ser_rx_ring", DefaultRxRingBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("rx_ring_bytes", new CInt(DefaultRxRingBytes, CIntKind.U32)),
            new CField("rx_pkt_buf", new CRefStorage(new StorageRequest("proto_usb_ser_rx_pkt", UsbDescriptorLimits.HsMaxPacketSize, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("rx_pkt_bytes", new CInt(UsbDescriptorLimits.HsMaxPacketSize, CIntKind.U32)),
            new CField("tx_buf", new CRefStorage(new StorageRequest("proto_usb_ser_tx", DefaultTxBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("tx_buf_bytes", new CInt(DefaultTxBufBytes, CIntKind.U32)),
            new CField("fs_mps", new CInt(UsbDescriptorLimits.FsMaxPacketSize, CIntKind.U16)),
            new CField("hs_mps", new CInt(UsbDescriptorLimits.HsMaxPacketSize, CIntKind.U16)),
            new CField("first_interface", new CInt(0u, CIntKind.U8)),
            new CField("interface_count", new CInt(2u, CIntKind.U8)),
            new CField("ep_int_in", new CInt(1u, CIntKind.U8)),
            new CField("ep_bulk_in", new CInt(2u, CIntKind.U8)),
            new CField("ep_bulk_out", new CInt(2u, CIntKind.U8)),
            new CField("require_dtr", new CBool(false))
        ]);

    internal static readonly CValue DriverConfigValue = new CStruct(
        DriverConfigStructType,
        [
            new CField("reserved", new CInt(0u, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "usb_serial",
        ConfigSymbol: "OS_USB_SERIAL",
        DeviceType: new CType("os_usb_serial_instance", "<nuttx/typed/backend/usb_serial_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/usb_serial.h>",
        StorageHeader: "<nuttx/typed/backend/usb_serial_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DriverRef BuiltInDriver { get; } = new(
        Symbol: "os_usb_serial_driver",
        Compatible: "typed,usb-cdc-acm",
        Header: "<nuttx/typed/backend/usb_serial_storage.h>",
        ConfigSymbol: "OS_USB_SERIAL",
        Family: Ref,
        ConfigSchema: DriverConfigValue);

    public static UsbSerialFamily Package { get; } = new();

    private UsbSerialFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_USB_SERIAL";

    public string? FingerprintCapTag => "usb_serial_cap";

    public bool SupportsConsole => true;

    public string? ConsoleOpsSymbol => "g_os_usb_serial_console_ops";

    public string? ResetFunction => "os_usb_serial_family_reset";

    public int TeardownOrder => 41;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbSerialFunction ser)
        {
            string epInfo = ser.CompiledAllocation is { } a
                ? $"IF {a.FirstInterface}+{a.InterfaceCount - 1}, Int EP{a.EpIntIn} IN, Bulk EP{a.EpBulkIn} IN / EP{a.EpBulkOut} OUT"
                : "CDC-ACM (uncompiled)";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"CDC-ACM ({epInfo}, RX {ser.RxRingBytes}B, TX {ser.TxBufBytes}B)");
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
        if (!IsUsbSerialFamily(driver.Family))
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
                $"OSCFG_DMA_DOMAIN: Computed USB serial storage size ({effectiveBytes64} bytes) exceeds 32-bit pool limit.");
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
            if (!IsUsbSerialFamily(device.Family))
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
            if (!IsUsbSerialFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"USB serial Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"USB serial Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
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
                    $"USB serial Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit.");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB serial Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 += supStorage64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown USB serial AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
            if (!IsUsbSerialFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB serial Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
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
                            $"USB serial Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB serial Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown USB serial capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
                    $"Total USB serial storageBytes requirement ({scaled64}) exceeds 32-bit pool limit.");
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
                $"USB serial Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 USB serial devices.");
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
                $"Board uses {usedDevices64} usb_serial function(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} usb_serial storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsUsbSerialFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_usb_serial_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_usb_serial_storage_pool",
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
            IsUsbSerialFamily,
            baseSymbol: "g_os_usb_serial_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsUsbSerialFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "usb_serial", StringComparison.OrdinalIgnoreCase);

    private static ulong AlignUp(ulong value, ulong align) =>
        ((value + align - 1UL) / align) * align;
}

public sealed class UsbSerialFunction : IUsbFunctionNode
{
    private readonly StorageRequest rxRingStorage;
    private readonly StorageRequest rxPktStorage;
    private readonly StorageRequest txBufStorage;

    private UsbSerialFunction(
        string name,
        IDeviceNode parent,
        string interfaceName,
        uint rxRingBytes,
        uint txBufBytes,
        bool requireDtr,
        byte? intInEp,
        byte? bulkInEp,
        byte? bulkOutEp,
        CompiledUsbFunctionAllocation? compiledAllocation,
        SourceRef source)
    {
        Name = name;
        Parent = parent;
        InterfaceName = interfaceName;
        RxRingBytes = rxRingBytes;
        TxBufBytes = txBufBytes;
        RequireDtr = requireDtr;
        ManualIntInEp = intInEp;
        ManualBulkInEp = bulkInEp;
        ManualBulkOutEp = bulkOutEp;
        CompiledAllocation = compiledAllocation;
        Source = source;

        uint cacheLine = ResolveCacheLineBytes(parent);
        uint maxMps = ResolveMaxMps(parent, compiledAllocation);
        RxPktBytes = Math.Max(maxMps, cacheLine);

        rxRingStorage = new StorageRequest($"{name}_rx_ring", rxRingBytes, cacheLine);
        rxPktStorage = new StorageRequest($"{name}_rx_pkt", RxPktBytes, cacheLine);
        txBufStorage = new StorageRequest($"{name}_tx_buf", txBufBytes, cacheLine);
    }

    public static UsbSerialFunction Create(
        string name,
        IUsbDeviceNode parent,
        string interfaceName = "USB Serial",
        uint rxRingBytes = UsbSerialFamily.DefaultRxRingBytes,
        uint txBufBytes = UsbSerialFamily.DefaultTxBufBytes,
        bool requireDtr = false,
        byte? intInEp = null,
        byte? bulkInEp = null,
        byte? bulkOutEp = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(parent);
        return new UsbSerialFunction(
            name,
            parent,
            interfaceName ?? string.Empty,
            rxRingBytes,
            txBufBytes,
            requireDtr,
            intInEp,
            bulkInEp,
            bulkOutEp,
            compiledAllocation: null,
            new SourceRef(callerFile, callerMember));
    }

    public string Name { get; }
    public IDeviceNode Parent { get; }
    public FamilyRef Family => UsbSerialFamily.Ref;
    public DriverRef Driver => UsbSerialFamily.BuiltInDriver;
    public SourceRef Source { get; }
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [rxRingStorage, rxPktStorage, txBufStorage];
    public CValue HwConfig => UsbSerialFamily.DriverConfigValue;

    public UsbFunctionKind FunctionKind => UsbFunctionKind.CdcAcm;
    public string InterfaceName { get; }
    public uint RxRingBytes { get; }
    public uint RxPktBytes { get; }
    public uint TxBufBytes { get; }
    public bool RequireDtr { get; }
    public byte? ManualIntInEp { get; }
    public byte? ManualBulkInEp { get; }
    public byte? ManualBulkOutEp { get; }
    public CompiledUsbFunctionAllocation? CompiledAllocation { get; }

    public IUsbFunctionNode WithCompiledAllocation(IDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation)
    {
        ArgumentNullException.ThrowIfNull(compiledParent);
        ArgumentNullException.ThrowIfNull(allocation);
        return new UsbSerialFunction(
            Name,
            compiledParent,
            InterfaceName,
            RxRingBytes,
            TxBufBytes,
            RequireDtr,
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
            return new CStruct(
                UsbSerialFamily.Ref.FamilyConfigType,
                [
                    new CField("rx_ring_buf", new CRefStorage(rxRingStorage)),
                    new CField("rx_ring_bytes", new CInt(RxRingBytes, CIntKind.U32)),
                    new CField("rx_pkt_buf", new CRefStorage(rxPktStorage)),
                    new CField("rx_pkt_bytes", new CInt(RxPktBytes, CIntKind.U32)),
                    new CField("tx_buf", new CRefStorage(txBufStorage)),
                    new CField("tx_buf_bytes", new CInt(TxBufBytes, CIntKind.U32)),
                    new CField("fs_mps", new CInt(fsMps, CIntKind.U16)),
                    new CField("hs_mps", new CInt(hsMps, CIntKind.U16)),
                    new CField("first_interface", new CInt(alloc?.FirstInterface ?? 0u, CIntKind.U8)),
                    new CField("interface_count", new CInt(alloc?.InterfaceCount ?? 2u, CIntKind.U8)),
                    new CField("ep_int_in", new CInt(alloc?.EpIntIn ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_in", new CInt(alloc?.EpBulkIn ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_out", new CInt(alloc?.EpBulkOut ?? 0u, CIntKind.U8)),
                    new CField("require_dtr", new CBool(RequireDtr))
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
                $"USB serial function '{Name}' parent must be an IUsbDeviceNode.");
        }

        uint cacheLine = ResolveCacheLineBytes(Parent);
        if (RxRingBytes < RxPktBytes || RxRingBytes > UsbSerialFamily.MaxBufBytes ||
            (RxRingBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB serial function '{Name}' RxRingBytes ({RxRingBytes}) must be a multiple of {cacheLine} within [{RxPktBytes}, {UsbSerialFamily.MaxBufBytes}].");
        }

        if (TxBufBytes < RxPktBytes || TxBufBytes > UsbSerialFamily.MaxBufBytes ||
            (TxBufBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB serial function '{Name}' TxBufBytes ({TxBufBytes}) must be a multiple of {cacheLine} within [{RxPktBytes}, {UsbSerialFamily.MaxBufBytes}].");
        }

        if (CompiledAllocation is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB serial function '{Name}' has not been compiled by UsbCompositeCompiler.");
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
