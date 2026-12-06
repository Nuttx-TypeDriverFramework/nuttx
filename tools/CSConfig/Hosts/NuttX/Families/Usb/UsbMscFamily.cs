using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbMscFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint SectorBytes = 512u;
    public const uint DefaultIoBufSectors = 8u;
    public const uint MaxIoBufSectors = 128u;
    public const uint DefaultIoBufBytes = DefaultIoBufSectors * SectorBytes;
    public const uint DefaultStorageBytesPerDevice =
        DefaultIoBufBytes + UsbDescriptorLimits.HsMaxPacketSize;

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_usb_msc_family_config_t", "<nuttx/typed/backend/usb_msc_storage.h>");
    internal static readonly CType DriverConfigStructType =
        new("os_usb_msc_driver_config_t", "<nuttx/typed/backend/usb_msc_storage.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("vendor_str", new CStr("ICS     ")),
            new CField("product_str", new CStr("SD Card Reader  ")),
            new CField("revision_str", new CStr("1.00")),
            new CField("io_buf", new CRefStorage(new StorageRequest("proto_usb_msc_io", DefaultIoBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("io_buf_bytes", new CInt(DefaultIoBufBytes, CIntKind.U32)),
            new CField("cbw_csw_buf", new CRefStorage(new StorageRequest("proto_usb_msc_cbw", UsbDescriptorLimits.HsMaxPacketSize, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("cbw_csw_bytes", new CInt(UsbDescriptorLimits.HsMaxPacketSize, CIntKind.U32)),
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
        Name: "usb_msc",
        ConfigSymbol: "OS_USB_MSC",
        DeviceType: new CType("os_usb_msc_instance", "<nuttx/typed/backend/usb_msc_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/usb_msc.h>",
        StorageHeader: "<nuttx/typed/backend/usb_msc_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static DriverRef BuiltInDriver { get; } = new(
        Symbol: "os_usb_msc_driver",
        Compatible: "typed,usb-msc-bot",
        Header: "<nuttx/typed/backend/usb_msc_storage.h>",
        ConfigSymbol: "OS_USB_MSC",
        Family: Ref,
        ConfigSchema: DriverConfigValue);

    public static UsbMscFamily Package { get; } = new();

    private UsbMscFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_USB_MSC";

    public string? FingerprintCapTag => "usb_msc_cap";

    public string? ResetFunction => "os_usb_msc_family_reset";

    public int TeardownOrder => 43;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbMscFunction msc)
        {
            string epInfo = msc.CompiledAllocation is { } a
                ? $"IF {a.FirstInterface}, Bulk EP{a.EpBulkIn} IN / EP{a.EpBulkOut} OUT"
                : "MSC BOT (uncompiled)";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"USB MSC ({epInfo}, IO {msc.IoBufBytes}B, CBW {msc.CbwCswBytes}B)");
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
        if (!IsUsbMscFamily(driver.Family))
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
                $"OSCFG_DMA_DOMAIN: Computed USB MSC storage size ({effectiveBytes64} bytes) exceeds 32-bit pool limit.");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [StorageBytesBudgetKey] = (uint)effectiveBytes64
        };

        var mergedExtra = new List<string> { BlockFamily.Ref.ConfigSymbol };
        if (extraConfigSymbols is not null)
        {
            foreach (var sym in extraConfigSymbols)
            {
                if (!string.IsNullOrWhiteSpace(sym) && !mergedExtra.Contains(sym, StringComparer.Ordinal))
                    mergedExtra.Add(sym);
            }
        }

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            mergedExtra,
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
            if (!IsUsbMscFamily(device.Family))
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
            if (!IsUsbMscFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"USB MSC Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"USB MSC Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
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
                    $"USB MSC Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit.");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB MSC Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 += supStorage64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown USB MSC AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
            if (!IsUsbMscFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB MSC Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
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
                            $"USB MSC Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB MSC Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown USB MSC capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
                    $"Total USB MSC storageBytes requirement ({scaled64}) exceeds 32-bit pool limit.");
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
                $"USB MSC Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 USB MSC devices.");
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
                $"Board uses {usedDevices64} usb_msc function(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} usb_msc storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsUsbMscFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_usb_msc_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_usb_msc_storage_pool",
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
            IsUsbMscFamily,
            baseSymbol: "g_os_usb_msc_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsUsbMscFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "usb_msc", StringComparison.OrdinalIgnoreCase);

    private static ulong AlignUp(ulong value, ulong align) =>
        ((value + align - 1UL) / align) * align;
}

public sealed class UsbMscFunction : IUsbFunctionNode, IExtraConfigNode
{
    private static readonly IReadOnlyList<string> RequiredExtraSymbols = [BlockFamily.Ref.ConfigSymbol];

    private readonly StorageRequest ioBufStorage;
    private readonly StorageRequest cbwCswStorage;

    private UsbMscFunction(
        string name,
        IDeviceNode parent,
        string interfaceName,
        string vendorStr,
        string productStr,
        string revisionStr,
        uint ioBufSectors,
        byte? bulkInEp,
        byte? bulkOutEp,
        CompiledUsbFunctionAllocation? compiledAllocation,
        SourceRef source)
    {
        Name = name;
        Parent = parent;
        InterfaceName = interfaceName;
        VendorStr = vendorStr;
        ProductStr = productStr;
        RevisionStr = revisionStr;
        IoBufSectors = ioBufSectors;
        ManualBulkInEp = bulkInEp;
        ManualBulkOutEp = bulkOutEp;
        CompiledAllocation = compiledAllocation;
        Source = source;

        uint cacheLine = ResolveCacheLineBytes(parent);
        IoBufBytes = checked(ioBufSectors * UsbMscFamily.SectorBytes);
        uint maxMps = ResolveMaxMps(parent, compiledAllocation);
        CbwCswBytes = Math.Max(maxMps, Math.Max(UsbDescriptorLimits.FsMaxPacketSize, cacheLine));

        ioBufStorage = new StorageRequest($"{name}_io_buf", IoBufBytes, cacheLine);
        cbwCswStorage = new StorageRequest($"{name}_cbw_csw_buf", CbwCswBytes, cacheLine);
    }

    public static UsbMscFunction Create(
        string name,
        IUsbDeviceNode parent,
        string interfaceName = "USB Mass Storage",
        string vendorStr = "ICS     ",
        string productStr = "SD Card Reader  ",
        string revisionStr = "1.00",
        uint ioBufSectors = UsbMscFamily.DefaultIoBufSectors,
        byte? bulkInEp = null,
        byte? bulkOutEp = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(parent);
        return new UsbMscFunction(
            name,
            parent,
            interfaceName ?? string.Empty,
            vendorStr ?? string.Empty,
            productStr ?? string.Empty,
            revisionStr ?? string.Empty,
            ioBufSectors,
            bulkInEp,
            bulkOutEp,
            compiledAllocation: null,
            new SourceRef(callerFile, callerMember));
    }

    public string Name { get; }
    public IDeviceNode Parent { get; }
    public FamilyRef Family => UsbMscFamily.Ref;
    public DriverRef Driver => UsbMscFamily.BuiltInDriver;
    public SourceRef Source { get; }
    public InitLevel Level => InitLevel.External;
    public IEnumerable<ResourceUse> Resources => [];
    public IEnumerable<StorageRequest> Storage => [ioBufStorage, cbwCswStorage];
    public CValue HwConfig => UsbMscFamily.DriverConfigValue;
    public IReadOnlyList<string> ExtraConfigSymbols => RequiredExtraSymbols;

    public UsbFunctionKind FunctionKind => UsbFunctionKind.MscBot;
    public string InterfaceName { get; }
    public string VendorStr { get; }
    public string ProductStr { get; }
    public string RevisionStr { get; }
    public uint IoBufSectors { get; }
    public uint IoBufBytes { get; }
    public uint CbwCswBytes { get; }
    public byte? ManualIntInEp => null;
    public byte? ManualBulkInEp { get; }
    public byte? ManualBulkOutEp { get; }
    public CompiledUsbFunctionAllocation? CompiledAllocation { get; }

    public IUsbFunctionNode WithCompiledAllocation(IDeviceNode compiledParent, CompiledUsbFunctionAllocation allocation)
    {
        ArgumentNullException.ThrowIfNull(compiledParent);
        ArgumentNullException.ThrowIfNull(allocation);
        return new UsbMscFunction(
            Name,
            compiledParent,
            InterfaceName,
            VendorStr,
            ProductStr,
            RevisionStr,
            IoBufSectors,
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
                UsbMscFamily.Ref.FamilyConfigType,
                [
                    new CField("vendor_str", new CStr(VendorStr)),
                    new CField("product_str", new CStr(ProductStr)),
                    new CField("revision_str", new CStr(RevisionStr)),
                    new CField("io_buf", new CRefStorage(ioBufStorage)),
                    new CField("io_buf_bytes", new CInt(IoBufBytes, CIntKind.U32)),
                    new CField("cbw_csw_buf", new CRefStorage(cbwCswStorage)),
                    new CField("cbw_csw_bytes", new CInt(CbwCswBytes, CIntKind.U32)),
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
                $"USB MSC function '{Name}' parent must be an IUsbDeviceNode.");
        }

        if (IoBufSectors == 0u || IoBufSectors > UsbMscFamily.MaxIoBufSectors)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB MSC function '{Name}' IoBufSectors ({IoBufSectors}) must be within [1, {UsbMscFamily.MaxIoBufSectors}].");
        }

        ValidateInquiryAscii(ctx, Source, Name, "vendorStr", VendorStr, 8);
        ValidateInquiryAscii(ctx, Source, Name, "productStr", ProductStr, 16);
        ValidateInquiryAscii(ctx, Source, Name, "revisionStr", RevisionStr, 4);

        uint cacheLine = ResolveCacheLineBytes(Parent);
        uint maxMps = ResolveMaxMps(Parent, CompiledAllocation);
        uint minCbwAlign = Math.Max(maxMps, cacheLine);
        if (CbwCswBytes < maxMps || CbwCswBytes < UsbDescriptorLimits.FsMaxPacketSize ||
            (CbwCswBytes % minCbwAlign) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB MSC function '{Name}' CbwCswBytes ({CbwCswBytes}) must be a multiple of {minCbwAlign} and >= {maxMps}.");
        }

        if (CompiledAllocation is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB MSC function '{Name}' has not been compiled by UsbCompositeCompiler.");
        }
    }

    private static uint ResolveCacheLineBytes(IDeviceNode parent) =>
        parent is IUsbDeviceNode usb
            ? usb.CacheLineBytes
            : FamilyDmaValidation.ResolveDcacheLineBytes(null);

    private static void ValidateInquiryAscii(
        ValidationContext ctx,
        SourceRef source,
        string devName,
        string fieldName,
        string value,
        int maxLen)
    {
        if (string.IsNullOrEmpty(value) || value.Length > maxLen)
        {
            ctx.Error(source, "OSCFG_VALUE_RANGE",
                $"USB MSC function '{devName}' {fieldName} length ({value?.Length ?? 0}) must be within [1, {maxLen}].");
            return;
        }

        foreach (char c in value)
        {
            if (c < 0x20 || c > 0x7E)
            {
                ctx.Error(source, "OSCFG_VALUE_RANGE",
                    $"USB MSC function '{devName}' {fieldName} must contain only printable ASCII characters (0x20..0x7E).");
                return;
            }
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
