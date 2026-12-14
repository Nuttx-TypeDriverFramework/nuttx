using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families.Usb;

public sealed class UsbMscFamily : StoragePoolFamilyPackageBase
{
    public const string DevicesBudgetKey = "devices";
    public const string StorageBytesBudgetKey = "storageBytes";

    public const uint SectorBytes = 512u;
    public const uint DefaultIoBufSectors = 8u;
    public const uint MaxIoBufSectors = 128u;
    public const uint DefaultIoBufBytes = DefaultIoBufSectors * SectorBytes;
    public const uint DefaultStorageBytesPerDevice =
        DefaultIoBufBytes + UsbDescriptorLimits.HsMaxPacketSize;

    private static readonly CType FamilyConfigStructType =
        new("os_usb_msc_family_config_t", "<nuttx/typed/backend/usb_msc_storage.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("vendor_str", new CStr("NuttX   ")),
            new CField("product_str", new CStr("Mass Storage    ")),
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
        ConfigSchema: null);

    public static UsbMscFamily Package { get; } = new();

    private UsbMscFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_USB_MSC";

    protected override string DisplayName => "USB MSC";

    protected override string StorageBudgetKey => StorageBytesBudgetKey;

    protected override string StoragePoolSymbol => "g_os_usb_msc_storage_pool";

    protected override string SubsetDeviceNoun => "usb_msc function(s)";

    public override string? ResetFunction => "os_usb_msc_family_reset";

    public override int TeardownOrder => 43;

    protected override uint GetDefaultStorageBytesPerDevice(uint effectiveAlign) =>
        DefaultStorageBytesPerDevice;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is UsbMsc msc)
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

    public static bool IsUsbMscFamily(FamilyRef? f) =>
        IsFamilyName(f, "usb_msc");
}

public sealed record UsbMsc : UsbClassFunctionNodeBase, IExtraConfigNode
{
    private static readonly IReadOnlyList<string> RequiredExtraSymbols = [BlockFamily.Ref.ConfigSymbol];

    private StorageRequest? ioBufStorage;
    private StorageRequest? cbwCswStorage;

    public UsbMsc(
        string name,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, "USB Mass Storage", callerFile, callerMember)
    {
    }

    public override FamilyRef Family => UsbMscFamily.Ref;
    public override DriverRef Driver => UsbMscFamily.BuiltInDriver;
    public override UsbFunctionKind FunctionKind => UsbFunctionKind.MscBot;
    protected override string FunctionLabel => "MSC";
    public IReadOnlyList<string> ExtraConfigSymbols => RequiredExtraSymbols;

    public string VendorStr { get; init; } = "NuttX   ";
    public string ProductStr { get; init; } = "Mass Storage    ";
    public string RevisionStr { get; init; } = "1.00";
    public uint IoBufSectors { get; init; } = UsbMscFamily.DefaultIoBufSectors;

    public uint IoBufBytes
    {
        get
        {
            ulong bytes64 = (ulong)IoBufSectors * UsbMscFamily.SectorBytes;
            return bytes64 <= uint.MaxValue ? (uint)bytes64 : 0u;
        }
    }

    public uint CbwCswBytes =>
        Math.Max(
            UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation),
            Math.Max(UsbDescriptorLimits.FsMaxPacketSize, UsbClassHelpers.ResolveCacheLineBytes(Parent)));

    private StorageRequest IoBufStorage =>
        StorageRequest.GetOrRebuild(ref ioBufStorage, $"{Name}_io_buf", IoBufBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    private StorageRequest CbwCswStorage =>
        StorageRequest.GetOrRebuild(ref cbwCswStorage, $"{Name}_cbw_csw_buf", CbwCswBytes, UsbClassHelpers.ResolveCacheLineBytes(Parent));

    public override IEnumerable<StorageRequest> Storage => [IoBufStorage, CbwCswStorage];

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig
    {
        get
        {
            var alloc = CompiledAllocation;
            ushort fsMps = alloc?.FsMps ?? UsbDescriptorLimits.FsMaxPacketSize;
            ushort hsMps = alloc?.HsMps ?? (ushort)UsbClassHelpers.ResolveMaxMps(Parent, alloc);
            return new CStruct(
                UsbMscFamily.Ref.FamilyConfigType,
                [
                    new CField("vendor_str", new CStr(VendorStr ?? string.Empty)),
                    new CField("product_str", new CStr(ProductStr ?? string.Empty)),
                    new CField("revision_str", new CStr(RevisionStr ?? string.Empty)),
                    new CField("io_buf", new CRefStorage(IoBufStorage)),
                    new CField("io_buf_bytes", new CInt(IoBufBytes, CIntKind.U32)),
                    new CField("cbw_csw_buf", new CRefStorage(CbwCswStorage)),
                    new CField("cbw_csw_bytes", new CInt(CbwCswBytes, CIntKind.U32)),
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

        if (IoBufSectors == 0u || IoBufSectors > UsbMscFamily.MaxIoBufSectors)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB MSC function '{Name}' IoBufSectors ({IoBufSectors}) must be within [1, {UsbMscFamily.MaxIoBufSectors}].");
        }

        ValidateInquiryAscii(ctx, Source, Name, "vendorStr", VendorStr, 8);
        ValidateInquiryAscii(ctx, Source, Name, "productStr", ProductStr, 16);
        ValidateInquiryAscii(ctx, Source, Name, "revisionStr", RevisionStr, 4);

        uint cacheLine = UsbClassHelpers.ResolveCacheLineBytes(Parent);
        uint maxMps = UsbClassHelpers.ResolveMaxMps(Parent, CompiledAllocation);
        uint minCbwAlign = Math.Max(maxMps, cacheLine);
        uint cbwCswBytes = CbwCswBytes;
        if (cbwCswBytes < maxMps || cbwCswBytes < UsbDescriptorLimits.FsMaxPacketSize ||
            (cbwCswBytes % minCbwAlign) != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"USB MSC function '{Name}' CbwCswBytes ({cbwCswBytes}) must be a multiple of {minCbwAlign} and >= {maxMps}.");
        }

        ValidateCompiledAllocation(ctx);
    }

    private static void ValidateInquiryAscii(
        ValidationContext ctx,
        SourceRef source,
        string devName,
        string fieldName,
        string? value,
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
}
