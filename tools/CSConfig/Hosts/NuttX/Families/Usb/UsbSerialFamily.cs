using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbSerialFamily : FamilyPackageBase
{
    public const uint DefaultRxRingBytes = 2048u;
    public const uint DefaultTxBufBytes = 512u;
    public const uint MaxBufBytes = 65536u;

    private static readonly CType FamilyConfigStructType =
        new("os_usb_serial_family_config_t", "<nuttx/typed/backend/usb_serial_storage.h>");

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
        ConfigSchema: null);

    public static UsbSerialFamily Package { get; } = new();

    private UsbSerialFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_USB_SERIAL";

    public override bool SupportsConsole => true;

    public override string? ConsoleOpsSymbol => "g_os_usb_serial_console_ops";

    public override string? ConsoleOpsHeader => "<nuttx/typed/backend/usb_dev.h>";

    public override string? ResetFunction => "os_usb_serial_family_reset";

    public override int TeardownOrder => 41;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbSerial ser)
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
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        Support(BuiltInDriver, extraConfigSymbols, file, member);

    public static DriverSupport Support(
        DriverRef driver,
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

        return new DriverSupport(
            driver,
            extraConfigSymbols,
            new SourceRef(file, member));
    }

    public static bool IsUsbSerialFamily(FamilyRef? f) =>
        IsFamilyName(f, "usb_serial");
}

public sealed record UsbSerial : UsbClassFunctionNodeBase
{
    private StorageRequest? rxRingStorage;
    private StorageRequest? rxPktStorage;
    private StorageRequest? txBufStorage;

    public UsbSerial(
        string name,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, "USB Serial", callerFile, callerMember)
    {
    }

    public override FamilyRef Family => UsbSerialFamily.Ref;
    public override DriverRef Driver => UsbSerialFamily.BuiltInDriver;
    public override UsbFunctionKind FunctionKind => UsbFunctionKind.CdcAcm;
    protected override string FunctionLabel => "serial";

    public uint RxRingBytes { get; init; } = UsbSerialFamily.DefaultRxRingBytes;
    public uint TxBufBytes { get; init; } = UsbSerialFamily.DefaultTxBufBytes;
    public bool RequireDtr { get; init; }
    public byte? ManualIntInEp { get; init; }
    protected override byte? GetManualIntInEp() => ManualIntInEp;

    public uint RxPktBytes => Math.Max(UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation), UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest RxRingStorage =>
        StorageRequest.GetOrRebuild(ref rxRingStorage, $"{Name}_rx_ring", RxRingBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest RxPktStorage =>
        StorageRequest.GetOrRebuild(ref rxPktStorage, $"{Name}_rx_pkt", RxPktBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest TxBufStorage =>
        StorageRequest.GetOrRebuild(ref txBufStorage, $"{Name}_tx_buf", TxBufBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    public override IEnumerable<StorageRequest> Storage => [RxRingStorage, RxPktStorage, TxBufStorage];

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig
    {
        get
        {
            var alloc = CompiledAllocation;
            ushort fsMps = alloc?.FsMps ?? UsbDescriptorLimits.FsMaxPacketSize;
            ushort hsMps = alloc?.HsMps ?? (ushort)UsbClassHelpers.ResolveMaxMps(Parent, alloc);
            return new CStruct(
                UsbSerialFamily.Ref.FamilyConfigType,
                [
                    new CField("rx_ring_buf", new CRefStorage(RxRingStorage)),
                    new CField("rx_ring_bytes", new CInt(RxRingBytes, CIntKind.U32)),
                    new CField("rx_pkt_buf", new CRefStorage(RxPktStorage)),
                    new CField("rx_pkt_bytes", new CInt(RxPktBytes, CIntKind.U32)),
                    new CField("tx_buf", new CRefStorage(TxBufStorage)),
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

    public override void Validate(ValidationContext ctx)
    {
        ValidateBase(ctx);

        uint cacheLine = UsbClassHelpers.ResolveCacheLineBytes(Parent);
        uint rxPktBytes = RxPktBytes;
        if (RxRingBytes < rxPktBytes || RxRingBytes > UsbSerialFamily.MaxBufBytes ||
            (RxRingBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB serial function '{Name}' RxRingBytes ({RxRingBytes}) must be a multiple of {cacheLine} within [{rxPktBytes}, {UsbSerialFamily.MaxBufBytes}].");
        }

        if (TxBufBytes < rxPktBytes || TxBufBytes > UsbSerialFamily.MaxBufBytes ||
            (TxBufBytes % cacheLine) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB serial function '{Name}' TxBufBytes ({TxBufBytes}) must be a multiple of {cacheLine} within [{rxPktBytes}, {UsbSerialFamily.MaxBufBytes}].");
        }

        ValidateCompiledAllocation(ctx);
    }
}
