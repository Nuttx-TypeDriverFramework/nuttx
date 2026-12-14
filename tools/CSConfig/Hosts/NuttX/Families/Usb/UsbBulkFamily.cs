using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbBulkFamily : StoragePoolFamilyPackageBase
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint DefaultRxBufBytes = 2048u;
    public const uint DefaultTxBufBytes = 2048u;
    public const uint MaxBufBytes = 65536u;
    public const uint DefaultStorageBytesPerDevice = DefaultRxBufBytes + DefaultTxBufBytes;

    private static readonly CType FamilyConfigStructType =
        new("os_usb_bulk_family_config_t", "<nuttx/typed/backend/usb_bulk_storage.h>");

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
        ConfigSchema: null);

    public static UsbBulkFamily Package { get; } = new();

    private UsbBulkFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_USB_BULK";

    protected override string DisplayName => "USB bulk";

    protected override string StorageBudgetKey => StorageBytesBudgetKey;

    protected override string StoragePoolSymbol => "g_os_usb_bulk_storage_pool";

    protected override string SubsetDeviceNoun => "usb_bulk function(s)";

    public override string? ResetFunction => "os_usb_bulk_family_reset";

    public override int TeardownOrder => 42;

    protected override uint GetDefaultStorageBytesPerDevice(uint effectiveAlign) =>
        DefaultStorageBytesPerDevice;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbBulk bulk)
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

    public static bool IsUsbBulkFamily(FamilyRef? f) =>
        IsFamilyName(f, "usb_bulk");
}

public sealed record UsbBulk : UsbClassFunctionNodeBase, IUsbBulkFunctionNode
{
    private StorageRequest? rxBufStorage;
    private StorageRequest? txBufStorage;

    public UsbBulk(
        string name,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, "USB Vendor Bulk", callerFile, callerMember)
    {
    }

    public override FamilyRef Family => UsbBulkFamily.Ref;
    public override DriverRef Driver => UsbBulkFamily.BuiltInDriver;
    public override UsbFunctionKind FunctionKind => UsbFunctionKind.VendorBulk;
    protected override string FunctionLabel => "bulk";

    public string? WinUsbInterfaceGuid { get; init; }
    public uint RxBufBytes { get; init; } = UsbBulkFamily.DefaultRxBufBytes;
    public uint TxBufBytes { get; init; } = UsbBulkFamily.DefaultTxBufBytes;

    private StorageRequest RxBufStorage =>
        StorageRequest.GetOrRebuild(ref rxBufStorage, $"{Name}_rx_buf", RxBufBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest TxBufStorage =>
        StorageRequest.GetOrRebuild(ref txBufStorage, $"{Name}_tx_buf", TxBufBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    public override IEnumerable<StorageRequest> Storage => [RxBufStorage, TxBufStorage];

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig
    {
        get
        {
            var alloc = CompiledAllocation;
            ushort fsMps = alloc?.FsMps ?? UsbDescriptorLimits.FsMaxPacketSize;
            ushort hsMps = alloc?.HsMps ?? (ushort)UsbClassHelpers.ResolveMaxMps(Parent, alloc);
            return new CStruct(
                UsbBulkFamily.Ref.FamilyConfigType,
                [
                    new CField("rx_buf", new CRefStorage(RxBufStorage)),
                    new CField("rx_buf_bytes", new CInt(RxBufBytes, CIntKind.U32)),
                    new CField("tx_buf", new CRefStorage(TxBufStorage)),
                    new CField("tx_buf_bytes", new CInt(TxBufBytes, CIntKind.U32)),
                    new CField("fs_mps", new CInt(fsMps, CIntKind.U16)),
                    new CField("hs_mps", new CInt(hsMps, CIntKind.U16)),
                    new CField("first_interface", new CInt(alloc?.FirstInterface ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_in", new CInt(alloc?.EpBulkIn ?? 0u, CIntKind.U8)),
                    new CField("ep_bulk_out", new CInt(alloc?.EpBulkOut ?? 0u, CIntKind.U8))
                ]);
        }
    }

    public override void Validate(ValidationContext ctx)
    {
        ValidateBase(ctx);

        uint cacheLine = UsbClassHelpers.ResolveCacheLineBytes(Parent);
        uint maxMps = UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation);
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
            uint minTxBytes = Math.Max(maxMps, cacheLine);
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB bulk function '{Name}' TxBufBytes ({TxBufBytes}) must be a multiple of {cacheLine} within [{minTxBytes}, {UsbBulkFamily.MaxBufBytes}].");
        }

        ValidateCompiledAllocation(ctx);
    }
}
