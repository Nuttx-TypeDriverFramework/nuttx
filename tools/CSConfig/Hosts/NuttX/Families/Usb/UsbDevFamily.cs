using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbDevFamily : FamilyPackageBase
{
    public const uint MinSetupDmaBufBytes = 32u;
    public const uint DefaultEp0BufBytes = 256u;
    public const uint MinEp0BufBytes = 64u;
    public const uint MaxEp0BufBytes = 1024u;

    public static uint ComputeSetupDmaBufBytes(uint cacheLineBytes) =>
        Math.Max(MinSetupDmaBufBytes, Math.Max(ChipCacheGeometry.MinDmaAlignBytes, cacheLineBytes));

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

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_USB_DEV";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_usb_dev_family_reset";

    public override int TeardownOrder => 32;

    public override IReadOnlyList<IDeviceNode> CompilePlatformDevices(
        IReadOnlyList<IDeviceNode> devices,
        PlatformCompileContext compileCtx,
        ValidationContext ctx) =>
        UsbCompositeCompiler.CompilePlatform(
            devices,
            ctx,
            compileCtx.BoardSourceFile,
            compileCtx.SourceRootDirectory,
            compileCtx);

    public override string? DescribeDevice(IDeviceNode node)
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
        TransportMode transport = TransportMode.Irq,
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

        if (transport is not (TransportMode.Irq or TransportMode.Dma))
        {
            throw new ArgumentOutOfRangeException(
                nameof(transport),
                transport,
                "OSCFG_CONFIG_MISSING: USB device transport must be TransportMode.Irq or TransportMode.Dma.");
        }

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
            resolvedExtras,
            new SourceRef(file, member),
            [transport]);
    }

    public static bool IsUsbDevFamily(FamilyRef? f) =>
        IsFamilyName(f, "usb_dev");
}

public abstract record UsbDevNodeBase : DeviceNode, IUsbDeviceNode, IBindableDeviceNode, IDmaTransportNode
{
    private IChip? boundChip;
    private StorageRequest? setupDmaStorage;
    private StorageRequest? ep0Storage;

    protected UsbDevNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => UsbDevFamily.Ref;

    public abstract UsbPhyKind PhyKind { get; }
    UsbPhyKind IUsbDeviceNode.Phy => PhyKind;

    public abstract TransportMode Transport { get; }
    public required UsbDeviceIdentity Identity { get; init; }
    public uint Ep0BufBytes { get; init; } = UsbDevFamily.DefaultEp0BufBytes;
    public byte MsOs20VendorCode { get; init; } = UsbDescriptorLimits.DefaultMsOs20VendorCode;
    public CompiledUsbTopology? CompiledTopology { get; init; }

    public abstract byte MaxDeviceEndpoints { get; }
    public virtual IUsbFifoPlanner? FifoPlanner => null;

    public virtual IUsbDeviceNode WithCompiledTopology(CompiledUsbTopology topology)
    {
        ArgumentNullException.ThrowIfNull(topology);
        return this with { CompiledTopology = topology };
    }

    public virtual IDeviceNode Bind(NodeBindContext ctx)
    {
        var clone = ctx.IsRemapOnly ? this with { } : this with { CompiledTopology = null };
        if (ctx.Chip is not null)
            clone.boundChip = ctx.Chip;
        return clone;
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    protected virtual IChip? Chip => boundChip;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    public virtual string? BufferMemoryDomain { get; init; }
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 4;
    protected virtual ushort RxDmaAlignBytes => 4;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    public uint CacheLineBytes => FamilyDmaValidation.ResolveDcacheLineBytes(Chip, MemoryWindows);
    public uint EffectiveSetupDmaBufBytes => UsbDevFamily.ComputeSetupDmaBufBytes(CacheLineBytes);

    protected StorageRequest SetupDmaStorage =>
        StorageRequest.GetOrRebuild(
            ref setupDmaStorage,
            $"{Name}_setup_dma",
            EffectiveSetupDmaBufBytes,
            CacheLineBytes,
            BufferMemoryDomain);

    protected StorageRequest Ep0Storage =>
        StorageRequest.GetOrRebuild(
            ref ep0Storage,
            $"{Name}_ep0_buf",
            Ep0BufBytes,
            CacheLineBytes,
            BufferMemoryDomain);

    public override IEnumerable<StorageRequest> Storage => [SetupDmaStorage, Ep0Storage];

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
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u,
                AllowBounce: false);
        }
    }

    public override CValue FamilyConfig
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
                    new CField("hs_capable", new CBool(topo?.HsCapable ?? (PhyKind == UsbPhyKind.ExternalUlpiHs)))
                ]);
        }
    }

    public override void Validate(ValidationContext ctx)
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
        uint alignUnit = Math.Max(UsbDevFamily.MinEp0BufBytes, cacheLine);
        if (Ep0BufBytes < UsbDevFamily.MinEp0BufBytes ||
            Ep0BufBytes > UsbDevFamily.MaxEp0BufBytes ||
            (Ep0BufBytes % alignUnit) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB device '{Name}' Ep0BufBytes ({Ep0BufBytes}) must be a multiple of {alignUnit} within [{UsbDevFamily.MinEp0BufBytes}, {UsbDevFamily.MaxEp0BufBytes}].");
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
        else if (Transport == TransportMode.Irq)
        {
            if (TxDmaMasterId is not null || RxDmaMasterId is not null)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"USB device '{Name}' uses TransportMode.Irq and must not bind DMA master IDs.");
            }

            if (BufferMemoryDomain is not null)
            {
                FamilyDmaValidation.ValidateBufferPoolReachability(
                    ctx, Source, $"USB device '{Name}'", "EP0/Setup buffer",
                    Chip, MemoryWindows, BufferMemoryDomain, 0UL, "CPU",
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
