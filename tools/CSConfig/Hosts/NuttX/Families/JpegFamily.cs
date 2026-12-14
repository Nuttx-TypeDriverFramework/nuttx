using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IJpegNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class JpegFamily : StoragePoolFamilyPackageBase
{
    public const string FamilyKind = "jpeg";
    public const string DevicesBudgetKey = "devices";
    internal static readonly string[] RequiredExtraConfigSymbols = ["OS_DMA"];
    public const string StorageBytesBudgetKey = "storageBytes";

    // Default per-device DMA staging budget: 2 x 12,288 B MCU ping-pong + 2 x 4,096 B bitstream ping-pong.
    public const uint DefaultStorageBytesPerDevice = 32_768u;

    private const string JpegPublicHeader = "<nuttx/typed/jpeg.h>";
    private const string JpegBackendHeader = "<nuttx/typed/backend/jpeg.h>";
    private const string JpegStorageHeader = "<nuttx/typed/backend/jpeg_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_jpeg_family_config_t", JpegBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_JPEG",
        DeviceType: new CType("os_jpeg_dev", JpegStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: JpegPublicHeader,
        StorageHeader: JpegStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static JpegFamily Package { get; } = new();

    private JpegFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_JPEG";

    protected override string DisplayName => "JPEG";

    protected override string StorageBudgetKey => StorageBytesBudgetKey;

    protected override string StoragePoolSymbol => "g_os_jpeg_storage";

    protected override string NamedDomainStorageBaseSymbol => "g_os_jpeg_domain_storage";

    protected override string SubsetStorageNoun => "JPEG storage byte(s)";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_jpeg_family_reset";

    public override int TeardownOrder => 46;

    protected override uint GetDefaultStorageBytesPerDevice(uint effectiveAlign) =>
        DefaultStorageBytesPerDevice;

    public override string? DescribeDevice(IDeviceNode node) =>
        node is IJpegNode ? "hardware JPEG codec" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        uint? storageBytes = null,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsJpegFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: JPEG DriverSupport maxDevices must be greater than 0.");
        }

        ulong effectiveStorageBytes64 = storageBytes is uint sb
            ? sb
            : (ulong)maxDevices * DefaultStorageBytesPerDevice;
        if (effectiveStorageBytes64 > uint.MaxValue)
        {
            throw new ArgumentOutOfRangeException(
                storageBytes.HasValue ? nameof(storageBytes) : nameof(maxDevices),
                $"OSCFG_DMA_DOMAIN: Computed JPEG storage size ({effectiveStorageBytes64} bytes) exceeds 32-bit pool limit ({uint.MaxValue} bytes).");
        }

        var budgets = new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = maxDevices,
            [StorageBytesBudgetKey] = (uint)effectiveStorageBytes64
        };

        IReadOnlyList<string> resolvedExtras = RequiredExtraConfigSymbols;
        if (extraConfigSymbols is { Count: > 0 })
        {
            var merged = new List<string>(extraConfigSymbols);
            if (!merged.Contains("OS_DMA", StringComparer.Ordinal))
                merged.Add("OS_DMA");
            resolvedExtras = merged;
        }

        return new DriverSupport(
            driver,
            maxDevices,
            budgets,
            resolvedExtras,
            new SourceRef(file, member),
            driver.SupportsDma ? [TransportMode.Dma] : null);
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

    public static bool IsJpegFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
}

public abstract record JpegNodeBase : DeviceNode, IJpegNode, IBindableDeviceNode, IDmaTransportNode, IExtraConfigNode
{
    protected JpegNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => JpegFamily.Ref;
    public uint Flags { get; init; }
    public virtual bool UsesDmaTransport => true;
    public virtual IReadOnlyList<string> ExtraConfigSymbols => JpegFamily.RequiredExtraConfigSymbols;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        JpegFamily.Ref.FamilyConfigType,
        [
            new CField("flags", new CInt(Flags, CIntKind.U32))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (Flags != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"JPEG '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
