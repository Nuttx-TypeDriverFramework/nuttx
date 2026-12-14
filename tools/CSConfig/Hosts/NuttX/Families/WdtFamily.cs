using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IWdtNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class WdtFamily : DeviceCountFamilyPackageBase
{
    public const string FamilyKind = "wdt";
    public const string DevicesBudgetKey = "devices";

    private const string WdtPublicHeader = "<nuttx/typed/wdt.h>";
    private const string WdtBackendHeader = "<nuttx/typed/backend/wdt.h>";
    private const string WdtStorageHeader = "<nuttx/typed/backend/wdt_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_wdt_family_config_t", WdtBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_WDT",
        DeviceType: new CType("os_wdt_dev", WdtStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: WdtPublicHeader,
        StorageHeader: WdtStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static WdtFamily Package { get; } = new();

    private WdtFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_WDT";

    protected override string DisplayName => "Wdt";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_wdt_family_reset";

    public override int TeardownOrder => 52;

    public override string? DescribeDevice(IDeviceNode node) =>
        node is IWdtNode ? "hardware watchdog" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsWdtFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: Wdt DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            extraConfigSymbols,
            new SourceRef(file, member));
    }

    public static FamilyCapacity Max(
        uint devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = devices },
            new SourceRef(file, member));

    public static bool IsWdtFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
}

public abstract record WdtNodeBase : DeviceNode, IWdtNode, IBindableDeviceNode
{
    protected WdtNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => WdtFamily.Ref;
    public uint Flags { get; init; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        WdtFamily.Ref.FamilyConfigType,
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
                $"Wdt '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
