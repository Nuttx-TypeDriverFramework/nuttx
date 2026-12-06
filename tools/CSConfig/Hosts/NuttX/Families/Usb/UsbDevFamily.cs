using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbDevFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint MinSetupDmaBufBytes = 32u;
    public const uint DefaultEp0BufBytes = 256u;
    public const uint MinEp0BufBytes = 64u;
    public const uint MaxEp0BufBytes = 1024u;

    public static uint ComputeSetupDmaBufBytes(uint cacheLineBytes) =>
        Math.Max(MinSetupDmaBufBytes, Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes));

    public static uint ComputeDefaultStorageBytesPerDevice(uint cacheLineBytes) =>
        checked(ComputeSetupDmaBufBytes(cacheLineBytes) + DefaultEp0BufBytes);

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType FamilyConfigStructType =
        new("os_usb_dev_family_config_t", "<nuttx/typed/backend/usb_dev.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("device_desc", new CBytes([], UsbDescriptorLimits.DeviceDescMaxBytes)),
            new CField("device_qualifier_desc", new CBytes([], UsbDescriptorLimits.DeviceQualifierDescMaxBytes)),
            new CField("fs_config_desc", new CBytes([], UsbDescriptorLimits.FsConfigDescMaxBytes)),
            new CField("hs_config_desc", new CBytes([], UsbDescriptorLimits.HsConfigDescMaxBytes)),
            new CField("bos_desc", new CBytes([], UsbDescriptorLimits.BosDescMaxBytes)),
            new CField("msos20_desc", new CBytes([], UsbDescriptorLimits.MsOs20DescMaxBytes)),
            new CField("string_table", new CBytes([], UsbDescriptorLimits.StringTableMaxBytes)),
            new CField("ep0_buf", new CRefStorage(new StorageRequest("proto_usb_ep0", DefaultEp0BufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("ep0_buf_bytes", new CInt(DefaultEp0BufBytes, CIntKind.U32)),
            new CField("setup_dma_buf", new CRefStorage(new StorageRequest("proto_usb_setup_dma", MinSetupDmaBufBytes, ChipCacheGeometry.MinDmaAlignBytes))),
            new CField("setup_dma_buf_bytes", new CInt(MinSetupDmaBufBytes, CIntKind.U32)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype),
            new CField("msos20_vendor_code", new CInt(UsbDescriptorLimits.DefaultMsOs20VendorCode, CIntKind.U8)),
            new CField("max_endpoints", new CInt(9u, CIntKind.U8)),
            new CField("hs_capable", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "usb_dev",
        ConfigSymbol: "OS_USB_DEV",
        DeviceType: new CType("os_usb_dev_instance", "<nuttx/typed/backend/usb_dev_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/usb_dev.h>",
        StorageHeader: "<nuttx/typed/backend/usb_dev_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static UsbDevFamily Package { get; } = new();

    private UsbDevFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_USB_DEV";

    public string? FingerprintCapTag => "usb_dev_cap";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_usb_dev_family_reset";

    public int TeardownOrder => 32;

    public IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        ValidationContext ctx,
        string boardSourceFile,
        string? sourceRootDirectory) =>
        UsbCompositeCompiler.CompilePlatform(devices, ctx, boardSourceFile, sourceRootDirectory);

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is IUsbDeviceNode usb)
        {
            string phyLabel = usb.Phy == UsbPhyKind.ExternalUlpiHs ? "ULPI HS" : "Embedded FS";
            return string.Create(
                CultureInfo.InvariantCulture,
                $"{phyLabel}, {usb.Transport}, VID:0x{usb.Identity.VendorId:X4} PID:0x{usb.Identity.ProductId:X4}");
        }

        return null;
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Irq,
        uint? storageBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsUsbDevFamily(driver.Family))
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

        if (transport is not (TransportMode.Irq or TransportMode.Dma))
        {
            throw new ArgumentOutOfRangeException(
                nameof(transport),
                transport,
                "OSCFG_CONFIG_MISSING: USB device transport must be TransportMode.Irq or TransportMode.Dma.");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices
        };
        if (storageBytes is uint sb)
            budgets[StorageBytesBudgetKey] = sb;

        List<string>? resolvedExtras = extraConfigSymbols is { Count: > 0 }
            ? new List<string>(extraConfigSymbols)
            : null;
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
            if (!IsUsbDevFamily(device.Family))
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
            if (!IsUsbDevFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"USB device Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null && sup.Budgets.TryGetValue(DevicesBudgetKey, out uint explicitSupDevs))
            {
                if (explicitSupDevs != sup.MaxDevices)
                {
                    ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                        $"USB device Firmware.AlsoSupport devices budget ({explicitSupDevs}) must match MaxDevices ({sup.MaxDevices}).");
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
                    $"USB device Firmware.AlsoSupport storageBytes ({supStorage64}) exceeds 32-bit pool limit.");
            }
            else if (supStorage64 > 0UL && (supStorage64 % effectiveCacheLine) != 0UL)
            {
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"USB device Firmware.AlsoSupport storageBytes ({supStorage64}) must be a multiple of {effectiveCacheLine} bytes.");
            }
            minStorageBytes64 += supStorage64;

            if (sup.Budgets is not null)
            {
                foreach (var key in sup.Budgets.Keys)
                {
                    if (key is not (DevicesBudgetKey or StorageBytesBudgetKey))
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown USB device AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
            if (!IsUsbDevFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB device Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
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
                            $"USB device Firmware.Capacity storageBytes ({value}) must be a multiple of {effectiveCacheLine} bytes.");
                    }
                    else if (value < minStorageBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"USB device Firmware.Capacity storageBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minStorageBytes}).");
                    }
                    else
                    {
                        finalStorageBytes = Math.Max(finalStorageBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown USB device capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{StorageBytesBudgetKey}'.");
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
                    $"Total USB device storageBytes requirement ({scaled64}) exceeds 32-bit pool limit.");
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
                $"USB device Firmware.Capacity allocates storageBytes ({finalStorageBytes}) with 0 USB devices.");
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
                $"Board uses {usedDevices64} usb_dev controller(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedStorageBytes64 > maxStorageBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedStorageBytes64} usb_dev storage byte(s), exceeding firmware capacity ({maxStorageBytes}).");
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

        var devType = deviceList.FirstOrDefault(d => IsUsbDevFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        pools.Add(new FamilyStoragePool(
            Symbol: "g_os_usb_dev_devs",
            ElementType: devType,
            Count: maxDevices,
            IsDevicePool: true,
            FamilyName: Ref.Name,
            CFamilyEnumMacro: CFamilyEnumMacro));

        uint maxStorageBytes = firmwareCapacity.GetValueOrDefault(StorageBytesBudgetKey, 0u);
        if (maxStorageBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_usb_dev_storage_pool",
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
            IsUsbDevFamily,
            baseSymbol: "g_os_usb_dev_storage",
            elementType: U8Type,
            minPoolAlign: effectiveCacheLine,
            familyName: Ref.Name,
            cFamilyEnumMacro: CFamilyEnumMacro);

        return pools;
    }

    public static bool IsUsbDevFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "usb_dev", StringComparison.OrdinalIgnoreCase);

    private static ulong AlignUp(ulong value, ulong align) =>
        ((value + align - 1UL) / align) * align;
}

public abstract class UsbDevNodeBase : IUsbDeviceNode, IDmaTransportNode
{
    private StorageRequest? setupDmaStorage;
    private StorageRequest? ep0Storage;

    protected UsbDevNodeBase(
        string name,
        UsbPhyKind phy,
        TransportMode transport,
        UsbDeviceIdentity identity,
        uint ep0BufBytes = UsbDevFamily.DefaultEp0BufBytes,
        byte msOs20VendorCode = UsbDescriptorLimits.DefaultMsOs20VendorCode,
        CompiledUsbTopology? compiledTopology = null,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        Phy = phy;
        Transport = transport;
        Identity = identity;
        Ep0BufBytes = ep0BufBytes;
        MsOs20VendorCode = msOs20VendorCode;
        CompiledTopology = compiledTopology;
        Source = source ?? new SourceRef(callerFile, callerMember);
    }

    public string Name { get; }
    public virtual IDeviceNode? Parent => null;
    public FamilyRef Family => UsbDevFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }

    public UsbPhyKind Phy { get; }
    public TransportMode Transport { get; }
    public UsbDeviceIdentity Identity { get; }
    public uint Ep0BufBytes { get; }
    public byte MsOs20VendorCode { get; }
    public CompiledUsbTopology? CompiledTopology { get; }

    public abstract byte MaxDeviceEndpoints { get; }
    public abstract ushort TotalFifoWords { get; }
    public abstract IUsbDeviceNode WithCompiledTopology(CompiledUsbTopology topology);

    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    protected virtual IChip? Chip => null;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    protected virtual string? BufferMemoryDomain => null;
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 4;
    protected virtual ushort RxDmaAlignBytes => 4;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    public uint CacheLineBytes => FamilyDmaValidation.ResolveDcacheLineBytes(Chip, MemoryWindows);
    public uint EffectiveSetupDmaBufBytes => UsbDevFamily.ComputeSetupDmaBufBytes(CacheLineBytes);

    protected StorageRequest SetupDmaStorage
    {
        get
        {
            uint bytes = EffectiveSetupDmaBufBytes;
            uint align = CacheLineBytes;
            if (setupDmaStorage is null || setupDmaStorage.Bytes != bytes || setupDmaStorage.Align != align)
                setupDmaStorage = new StorageRequest($"{Name}_setup_dma", bytes, align, BufferMemoryDomain);
            return setupDmaStorage;
        }
    }

    protected StorageRequest Ep0Storage
    {
        get
        {
            uint align = CacheLineBytes;
            if (ep0Storage is null || ep0Storage.Align != align)
                ep0Storage = new StorageRequest($"{Name}_ep0_buf", Ep0BufBytes, align, BufferMemoryDomain);
            return ep0Storage;
        }
    }

    public virtual IEnumerable<StorageRequest> Storage => [SetupDmaStorage, Ep0Storage];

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
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u);
        }
    }

    public CValue FamilyConfig
    {
        get
        {
            var topo = CompiledTopology;
            return new CStruct(
                UsbDevFamily.Ref.FamilyConfigType,
                [
                    new CField("device_desc", new CBytes(topo?.DeviceDesc ?? [], UsbDescriptorLimits.DeviceDescMaxBytes)),
                    new CField("device_qualifier_desc", new CBytes(topo?.DeviceQualifierDesc ?? [], UsbDescriptorLimits.DeviceQualifierDescMaxBytes)),
                    new CField("fs_config_desc", new CBytes(topo?.FsConfigDesc ?? [], UsbDescriptorLimits.FsConfigDescMaxBytes)),
                    new CField("hs_config_desc", new CBytes(topo?.HsConfigDesc ?? [], UsbDescriptorLimits.HsConfigDescMaxBytes)),
                    new CField("bos_desc", new CBytes(topo?.BosDesc ?? [], UsbDescriptorLimits.BosDescMaxBytes)),
                    new CField("msos20_desc", new CBytes(topo?.MsOs20Desc ?? [], UsbDescriptorLimits.MsOs20DescMaxBytes)),
                    new CField("string_table", new CBytes(topo?.StringTable ?? [], UsbDescriptorLimits.StringTableMaxBytes)),
                    new CField("ep0_buf", new CRefStorage(Ep0Storage)),
                    new CField("ep0_buf_bytes", new CInt(Ep0BufBytes, CIntKind.U32)),
                    new CField("setup_dma_buf", new CRefStorage(SetupDmaStorage)),
                    new CField("setup_dma_buf_bytes", new CInt(EffectiveSetupDmaBufBytes, CIntKind.U32)),
                    new CField("dma", DmaCaps.ToCStruct()),
                    new CField("msos20_vendor_code", new CInt(topo?.MsOs20VendorCode ?? MsOs20VendorCode, CIntKind.U8)),
                    new CField("max_endpoints", new CInt(MaxDeviceEndpoints, CIntKind.U8)),
                    new CField("hs_capable", new CBool(topo?.HsCapable ?? (Phy == UsbPhyKind.ExternalUlpiHs)))
                ]);
        }
    }

    public virtual void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (Transport is not (TransportMode.Irq or TransportMode.Dma))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB device '{Name}' transport ({Transport}) must be TransportMode.Irq or TransportMode.Dma.");
        }
        else if (!Driver.SupportsTransport(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB device '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}'.");
        }

        uint cacheLine = CacheLineBytes;
        if (Ep0BufBytes < UsbDevFamily.MinEp0BufBytes ||
            Ep0BufBytes > UsbDevFamily.MaxEp0BufBytes ||
            (Ep0BufBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB device '{Name}' Ep0BufBytes ({Ep0BufBytes}) must be a multiple of {cacheLine} within [{UsbDevFamily.MinEp0BufBytes}, {UsbDevFamily.MaxEp0BufBytes}].");
        }

        if (MaxDeviceEndpoints < 2 || MaxDeviceEndpoints > 16)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB device '{Name}' MaxDeviceEndpoints ({MaxDeviceEndpoints}) must be within [2, 16].");
        }

        if (Transport == TransportMode.Dma)
        {
            if (TxDmaMasterId is null || RxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"USB device '{Name}' uses TransportMode.Dma but does not declare TxDmaMasterId and RxDmaMasterId.");
            }
            else
            {
                FamilyDmaValidation.ValidateDirectionMaster(
                    ctx, Source, $"USB device '{Name}'", "TX", Driver, MemoryWindows,
                    TxDmaMasterId.Value, TxDmaAlignBytes);
                FamilyDmaValidation.ValidateDirectionMaster(
                    ctx, Source, $"USB device '{Name}'", "RX", Driver, MemoryWindows,
                    RxDmaMasterId.Value, RxDmaAlignBytes);

                ulong masterMask = (TxDmaMasterId.Value < 64u ? (1UL << (int)TxDmaMasterId.Value) : 0UL) |
                                   (RxDmaMasterId.Value < 64u ? (1UL << (int)RxDmaMasterId.Value) : 0UL);
                FamilyDmaValidation.ValidateBufferPoolReachability(
                    ctx, Source, $"USB device '{Name}'", "EP0/Setup DMA buffer",
                    Chip, MemoryWindows, BufferMemoryDomain, masterMask,
                    $"USB DMA master(s) ({TxDmaMasterId.Value}/{RxDmaMasterId.Value})",
                    (ulong)Ep0BufBytes + EffectiveSetupDmaBufBytes);
            }
        }

        if (CompiledTopology is null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"USB device '{Name}' has not been compiled by UsbCompositeCompiler.");
        }
    }
}
