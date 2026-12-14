using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IRngNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class RngFamily : DeviceCountFamilyPackageBase
{
    public const string FamilyKind = "rng";
    public const string DevicesBudgetKey = "devices";

    private const string RngPublicHeader = "<nuttx/typed/rng.h>";
    private const string RngBackendHeader = "<nuttx/typed/backend/rng.h>";
    private const string RngStorageHeader = "<nuttx/typed/backend/rng_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_rng_family_config_t", RngBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_RNG",
        DeviceType: new CType("os_rng_dev", RngStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: RngPublicHeader,
        StorageHeader: RngStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static RngFamily Package { get; } = new();

    private RngFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_RNG";

    protected override string DisplayName => "RNG";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_rng_family_reset";

    public override int TeardownOrder => 51;

    public override string? DescribeDevice(IDeviceNode node) =>
        node is IRngNode ? "hardware TRNG" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsRngFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: RNG DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            extraConfigSymbols,
            new SourceRef(file, member),
            null);
    }

    public static FamilyCapacity Max(
        uint devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        new(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = devices },
            new SourceRef(file, member));

    public static bool IsRngFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
}

public abstract record RngNodeBase : DeviceNode, IRngNode, IBindableDeviceNode
{
    protected RngNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => RngFamily.Ref;
    public override InitLevel Level => InitLevel.Bus;
    public uint Flags { get; init; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        RngFamily.Ref.FamilyConfigType,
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
                $"RNG '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
