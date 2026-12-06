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

public sealed class PwmFamily : IFamilyPackage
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

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_PWM";

    public string? FingerprintCapTag => "pwm_cap";

    public string? ResetFunction => "os_pwm_family_reset";

    public int TeardownOrder => 15;

    public static ulong FreqHz(uint hz)
    {
        if (hz == 0u)
            throw new ArgumentOutOfRangeException(nameof(hz), "PWM frequency must be greater than 0 Hz.");
        return 1_000_000_000UL / hz;
    }

    public string? DescribeDevice(IDeviceNode node)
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
        int maxDevices = 1,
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
        if (maxDevices <= 0)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                "PWM DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(driver, (uint)maxDevices, null, null, new SourceRef(file, member));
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

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0;
        foreach (var d in devices)
        {
            if (IsPwmFamily(d.Family))
                checked { count++; }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = count
        };
    }

    public IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null)
    {
        ArgumentNullException.ThrowIfNull(mainDevices);
        ArgumentNullException.ThrowIfNull(alsoSupport);
        ArgumentNullException.ThrowIfNull(explicitCapacities);
        ArgumentNullException.ThrowIfNull(ctx);

        uint minDevices = AggregateUsage(mainDevices)[DevicesBudgetKey];
        foreach (var sup in alsoSupport)
        {
            if (IsPwmFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsPwmFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"PWM Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown PWM capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices
        };
    }

    public bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource)
    {
        ArgumentNullException.ThrowIfNull(boardDevices);
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(ctx);
        ArgumentNullException.ThrowIfNull(boardSource);

        uint used = AggregateUsage(boardDevices)[DevicesBudgetKey];
        uint max = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (used > max)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {used} PWM channel device(s), exceeding firmware capacity ({max}).");
            return false;
        }

        return true;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices == 0u)
            return [];

        var devType = devices.FirstOrDefault(d => IsPwmFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_pwm_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsPwmFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "pwm", StringComparison.OrdinalIgnoreCase);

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

public abstract class PwmChannelNodeBase : IPwmChannelNode
{
    protected PwmChannelNodeBase(
        string name,
        IDeviceNode? parent,
        ulong initialPeriodNs,
        uint initialDutyPpm = 0,
        PwmPolarity polarity = PwmPolarity.ActiveHigh,
        PwmIdleLevel idleLevel = PwmIdleLevel.Low,
        PwmPeriodPolicy periodPolicy = PwmPeriodPolicy.Fixed,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        Parent = parent;
        InitialPeriodNs = initialPeriodNs;
        InitialDutyPpm = initialDutyPpm;
        Polarity = polarity;
        IdleLevel = idleLevel;
        PeriodPolicy = periodPolicy;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? name : callerMember);
    }

    public string Name { get; }
    public IDeviceNode? Parent { get; }
    public FamilyRef Family => PwmFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];

    public ulong InitialPeriodNs { get; }
    public uint InitialDutyPpm { get; }
    public PwmPolarity Polarity { get; }
    public PwmIdleLevel IdleLevel { get; }
    public PwmPeriodPolicy PeriodPolicy { get; }

    public CValue FamilyConfig => new CStruct(
        PwmFamily.Ref.FamilyConfigType,
        [
            new CField("initial_period_ns", new CInt(InitialPeriodNs, CIntKind.U64)),
            new CField("initial_duty_ppm", new CInt(InitialDutyPpm, CIntKind.U32)),
            new CField("polarity", PwmFamily.MapPolarity(Polarity)),
            new CField("idle_level", PwmFamily.MapIdleLevel(IdleLevel)),
            new CField("period_mutable", new CBool(PeriodPolicy == PwmPeriodPolicy.Mutable))
        ]);

    public virtual void Validate(ValidationContext ctx)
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
