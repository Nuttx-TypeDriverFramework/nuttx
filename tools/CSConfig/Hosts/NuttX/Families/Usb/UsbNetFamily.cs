using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbNetFamily : StoragePoolFamilyPackageBase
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

    private static readonly CType FamilyConfigStructType =
        new("os_usb_net_family_config_t", "<nuttx/typed/backend/usb_net_storage.h>");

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
        ConfigSchema: null);

    public static UsbNetFamily Package { get; } = new();

    private UsbNetFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_USB_NET";

    protected override string DisplayName => "USB NET";

    protected override string StorageBudgetKey => StorageBytesBudgetKey;

    protected override string StoragePoolSymbol => "g_os_usb_net_storage_pool";

    protected override string SubsetDeviceNoun => "usb_net function(s)";

    public override string? ResetFunction => "os_usb_net_family_reset";

    public override int TeardownOrder => 44;

    protected override uint GetDefaultStorageBytesPerDevice(uint effectiveAlign) =>
        ComputeDefaultStorageBytesPerDevice(effectiveAlign);

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbNet net)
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

    public static bool IsUsbNetFamily(FamilyRef? f) =>
        IsFamilyName(f, "usb_net");

    internal static uint AlignUpU32(uint value, uint align)
    {
        ulong aligned = ((value + (ulong)align - 1UL) / align) * align;
        return checked((uint)aligned);
    }
}

public sealed record UsbNet : UsbClassFunctionNodeBase, IUsbNetFunctionNode
{
    private StorageRequest? ntbRxStorage;
    private StorageRequest? ntbTxStorage;
    private StorageRequest? notifyStorage;

    public UsbNet(
        string name,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, "USB Ethernet (NCM)", callerFile, callerMember)
    {
    }

    public override FamilyRef Family => UsbNetFamily.Ref;
    public override DriverRef Driver => UsbNetFamily.BuiltInDriver;
    public override UsbFunctionKind FunctionKind => UsbFunctionKind.CdcNcm;
    protected override string FunctionLabel => "NET";

    public string MacAddress { get; init; } = "02:00:00:00:00:01";
    public ushort MaxSegmentSize => UsbNetFamily.DefaultMaxSegmentSize;
    public string NetifPrefix { get; init; } = "usb";
    public uint NtbInMaxBytes { get; init; } = UsbNetFamily.DefaultNtbInMaxBytes;
    public uint NtbOutMaxBytes { get; init; } = UsbNetFamily.DefaultNtbOutMaxBytes;
    public byte? ManualIntInEp { get; init; }
    protected override byte? GetManualIntInEp() => ManualIntInEp;

    public uint NtbRxBytes
    {
        get
        {
            uint alignUnit = Math.Max(UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation), UsbClassHelpers.ResolveCacheLineBytes(Parent));
            return NtbOutMaxBytes >= UsbNetFamily.MinNtbBytes && NtbOutMaxBytes <= UsbNetFamily.MaxNtbBytes
                ? UsbNetFamily.AlignUpU32(NtbOutMaxBytes, alignUnit)
                : UsbNetFamily.DefaultNtbOutMaxBytes;
        }
    }

    public uint NtbTxBytes
    {
        get
        {
            uint alignUnit = Math.Max(UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation), UsbClassHelpers.ResolveCacheLineBytes(Parent));
            return NtbInMaxBytes >= UsbNetFamily.MinNtbBytes && NtbInMaxBytes <= UsbNetFamily.MaxNtbBytes
                ? UsbNetFamily.AlignUpU32(NtbInMaxBytes, alignUnit)
                : UsbNetFamily.DefaultNtbInMaxBytes;
        }
    }

    public uint NotifyBufBytes => UsbNetFamily.ComputeNotifyBufBytes(UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest NtbRxStorage =>
        StorageRequest.GetOrRebuild(ref ntbRxStorage, $"{Name}_ntb_rx_buf", NtbRxBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest NtbTxStorage =>
        StorageRequest.GetOrRebuild(ref ntbTxStorage, $"{Name}_ntb_tx_buf", NtbTxBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest NotifyStorage =>
        StorageRequest.GetOrRebuild(ref notifyStorage, $"{Name}_notify_buf", NotifyBufBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    public override IEnumerable<StorageRequest> Storage => [NtbRxStorage, NtbTxStorage, NotifyStorage];

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig
    {
        get
        {
            var alloc = CompiledAllocation;
            ushort fsMps = alloc?.FsMps ?? UsbDescriptorLimits.FsMaxPacketSize;
            ushort hsMps = alloc?.HsMps ?? (ushort)UsbClassHelpers.ResolveMaxMps(Parent, alloc);
            // Single-source MAC bytes compiled by UsbCompositeCompiler (zero duplicate MAC parsing)
            byte[] macBytes = alloc?.MacBytes is { Length: 6 } mb ? mb : [];
            return new CStruct(
                UsbNetFamily.Ref.FamilyConfigType,
                [
                    new CField("netif_prefix", new CStr(NetifPrefix ?? string.Empty)),
                    new CField("mac", new CBytes(macBytes, MaxBytes: UsbNetFamily.MacBytesLength)),
                    new CField("ntb_rx_buf", new CRefStorage(NtbRxStorage)),
                    new CField("ntb_rx_bytes", new CInt(NtbRxBytes, CIntKind.U32)),
                    new CField("ntb_tx_buf", new CRefStorage(NtbTxStorage)),
                    new CField("ntb_tx_bytes", new CInt(NtbTxBytes, CIntKind.U32)),
                    new CField("notify_buf", new CRefStorage(NotifyStorage)),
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

    public override void Validate(ValidationContext ctx)
    {
        ValidateBase(ctx);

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

        ValidateCompiledAllocation(ctx);
        if (CompiledAllocation is not null &&
            (CompiledAllocation.MacBytes is not { Length: 6 } mac || (mac[0] & 0x03) != 0x02))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB NET function '{Name}' compiled MAC bytes must be a 6-byte locally administered unicast address.");
        }
    }
}
