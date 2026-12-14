using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IGfx2dNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class Gfx2dFamily : DeviceCountFamilyPackageBase
{
    public const string FamilyKind = "gfx2d";
    public const string DevicesBudgetKey = "devices";
    internal static readonly string[] RequiredExtraConfigSymbols = ["OS_DMA"];

    private const string Gfx2dPublicHeader = "<nuttx/typed/gfx2d.h>";
    private const string Gfx2dBackendHeader = "<nuttx/typed/backend/gfx2d.h>";
    private const string Gfx2dStorageHeader = "<nuttx/typed/backend/gfx2d_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_gfx2d_family_config_t", Gfx2dBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_GFX2D",
        DeviceType: new CType("os_gfx2d_dev", Gfx2dStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: Gfx2dPublicHeader,
        StorageHeader: Gfx2dStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static Gfx2dFamily Package { get; } = new();

    private Gfx2dFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_GFX2D";

    protected override string DisplayName => "Gfx2d";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_gfx2d_family_reset";

    public override int TeardownOrder => 45;

    public override string? DescribeDevice(IDeviceNode node) =>
        node is IGfx2dNode ? "2D raster accelerator" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsGfx2dFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: Gfx2d DriverSupport maxDevices must be greater than 0.");
        }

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
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            resolvedExtras,
            new SourceRef(file, member),
            driver.SupportsDma ? [TransportMode.Dma] : null);
    }

    public static FamilyCapacity Max(
        uint devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = devices },
            new SourceRef(file, member));

    public static bool IsGfx2dFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
}

public abstract record Gfx2dNodeBase : DeviceNode, IGfx2dNode, IBindableDeviceNode, IDmaTransportNode, IExtraConfigNode
{
    protected Gfx2dNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => Gfx2dFamily.Ref;
    public uint Flags { get; init; }
    public virtual bool UsesDmaTransport => true;
    public virtual IReadOnlyList<string> ExtraConfigSymbols => Gfx2dFamily.RequiredExtraConfigSymbols;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        Gfx2dFamily.Ref.FamilyConfigType,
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
                $"Gfx2d '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
