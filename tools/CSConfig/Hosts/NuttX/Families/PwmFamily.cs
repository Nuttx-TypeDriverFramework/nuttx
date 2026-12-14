using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum PwmPolarity : uint
{
    ActiveHigh = 0,
    ActiveLow = 1
}

public enum PwmIdleLevel : uint
{
    Low = 0,
    High = 1
}

public enum PwmPeriodPolicy : uint
{
    Fixed = 0,
    Mutable = 1
}

public interface IPwmChannelNode : IDeviceNode
{
    ulong InitialPeriodNs { get; }
    uint InitialDutyPpm { get; }
    PwmPolarity Polarity { get; }
    PwmIdleLevel IdleLevel { get; }
    PwmPeriodPolicy PeriodPolicy { get; }
}

public sealed class PwmFamily : DeviceCountFamilyPackageBase
{
    public const string DevicesBudgetKey = "devices";
    public const uint DutyPpmMax = 1_000_000u;

    private const string PwmPublicHeader = "<nuttx/typed/pwm.h>";
    private const string PwmBackendHeader = "<nuttx/typed/backend/pwm.h>";
    private const string PwmStorageHeader = "<nuttx/typed/backend/pwm_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_pwm_family_config_t", PwmBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("initial_period_ns", new CInt(1_000_000UL, CIntKind.U64)),
            new CField("initial_duty_ppm", new CInt(0UL, CIntKind.U32)),
            new CField("polarity", MapPolarity(PwmPolarity.ActiveHigh)),
            new CField("idle_level", MapIdleLevel(PwmIdleLevel.Low)),
            new CField("period_mutable", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "pwm",
        ConfigSymbol: "OS_PWM",
        DeviceType: new CType("os_pwm_dev", PwmStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: PwmPublicHeader,
        StorageHeader: PwmStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static PwmFamily Package { get; } = new();

    private PwmFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_PWM";

    protected override string DisplayName => "PWM";

    protected override string SubsetDeviceNoun => "PWM channel device(s)";

    public override string? ResetFunction => "os_pwm_family_reset";

    public override int TeardownOrder => 15;

    public static ulong FreqHz(uint hz)
    {
        if (hz == 0u)
            throw new ArgumentOutOfRangeException(nameof(hz), "PWM frequency must be greater than 0 Hz.");
        return 1_000_000_000UL / hz;
    }

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IPwmChannelNode pwm)
            return null;

        string pol = pwm.Polarity == PwmPolarity.ActiveLow ? "active-low" : "active-high";
        string idle = pwm.IdleLevel == PwmIdleLevel.High ? "idle-high" : "idle-low";
        string policy = pwm.PeriodPolicy == PwmPeriodPolicy.Mutable ? "mutable" : "fixed";
        if (pwm.InitialPeriodNs > 0UL && 1_000_000_000UL % pwm.InitialPeriodNs == 0UL)
        {
            ulong hz = 1_000_000_000UL / pwm.InitialPeriodNs;
            return string.Create(CultureInfo.InvariantCulture, $"{hz} Hz, {policy}, {pol}, {idle}");
        }

        return string.Create(CultureInfo.InvariantCulture, $"{pwm.InitialPeriodNs} ns, {policy}, {pol}, {idle}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsPwmFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }
        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                "PWM DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(driver, maxDevices, null, null, new SourceRef(file, member));
    }

    public static FamilyCapacity Max(
        int devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        if (devices < 0)
            throw new ArgumentOutOfRangeException(nameof(devices), "PWM capacity devices must be non-negative.");

        return new FamilyCapacity(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = (uint)devices },
            new SourceRef(file, member));
    }

    public static bool IsPwmFamily(FamilyRef? f) =>
        IsFamilyName(f, "pwm");

    internal static CIdent MapPolarity(PwmPolarity polarity) => polarity switch
    {
        PwmPolarity.ActiveLow => new CIdent("OS_PWM_POLARITY_ACTIVE_LOW", PwmPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_PWM_POLARITY_ACTIVE_HIGH", PwmPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapIdleLevel(PwmIdleLevel idleLevel) => idleLevel switch
    {
        PwmIdleLevel.High => new CIdent("OS_PWM_IDLE_HIGH", PwmPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_PWM_IDLE_LOW", PwmPublicHeader, 0UL, CIntKind.U32)
    };
}

public abstract record PwmChannelNodeBase : DeviceNode, IPwmChannelNode, IBindableDeviceNode
{
    protected PwmChannelNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => PwmFamily.Ref;

    public abstract ulong InitialPeriodNs { get; }
    public uint InitialDutyPpm { get; init; }
    public PwmPolarity Polarity { get; init; } = PwmPolarity.ActiveHigh;
    public PwmIdleLevel IdleLevel { get; init; } = PwmIdleLevel.Low;
    public abstract PwmPeriodPolicy PeriodPolicy { get; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        PwmFamily.Ref.FamilyConfigType,
        [
            new CField("initial_period_ns", new CInt(InitialPeriodNs, CIntKind.U64)),
            new CField("initial_duty_ppm", new CInt(InitialDutyPpm, CIntKind.U32)),
            new CField("polarity", PwmFamily.MapPolarity(Polarity)),
            new CField("idle_level", PwmFamily.MapIdleLevel(IdleLevel)),
            new CField("period_mutable", new CBool(PeriodPolicy == PwmPeriodPolicy.Mutable))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (InitialPeriodNs == 0UL)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"PWM '{Name}' initialPeriodNs must be greater than 0.");
        }

        if (InitialDutyPpm > PwmFamily.DutyPpmMax)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"PWM '{Name}' initialDutyPpm ({InitialDutyPpm}) exceeds maximum ({PwmFamily.DutyPpmMax}).");
        }

        if (!Enum.IsDefined(Polarity))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"PWM '{Name}' polarity ({Polarity}) is not a valid PwmPolarity value.");
        }

        if (!Enum.IsDefined(IdleLevel))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"PWM '{Name}' idleLevel ({IdleLevel}) is not a valid PwmIdleLevel value.");
        }

        if (!Enum.IsDefined(PeriodPolicy))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"PWM '{Name}' periodPolicy ({PeriodPolicy}) is not a valid PwmPeriodPolicy value.");
        }
    }
}
