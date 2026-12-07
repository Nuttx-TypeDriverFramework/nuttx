using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum TimerModeKind : uint
{
    Periodic = 1,
    OneShot = 2,
    Encoder = 3,
    Capture = 4
}

public enum TimerTrgo : uint
{
    None = 0,
    Update = 1,
    Enable = 2
}

public enum TimerEncoderScale : uint
{
    None = 0,
    X1 = 1,
    X2 = 2,
    X4 = 4
}

public enum TimerCaptureMode : uint
{
    None = 0,
    Edge = 1,
    PulseWidth = 2,
    PwmInput = 3
}

public enum TimerCaptureEdge : uint
{
    None = 0,
    Rising = 1,
    Falling = 2,
    Both = 3
}

public interface ITimerNode : IDeviceNode
{
    TimerModeKind TimerMode { get; }
    ulong InitialPeriodNs { get; }
    uint CaptureTickHz { get; }
    TimerTrgo Trgo { get; }
    TimerEncoderScale EncoderScale { get; }
    TimerCaptureMode CaptureMode { get; }
    TimerCaptureEdge CaptureEdge { get; }
    byte CaptureChannel { get; }
    byte InputFilter { get; }
    byte InputPrescaler { get; }
    bool PeriodMutable { get; }
    bool ChAInverted { get; }
    bool ChBInverted { get; }
}

public sealed class TimerFamily : IFamilyPackage
{
    public const string FamilyKind = "timer";
    public const string DevicesBudgetKey = "devices";

    private const string TimerPublicHeader = "<nuttx/typed/timer.h>";
    private const string TimerBackendHeader = "<nuttx/typed/backend/timer.h>";
    private const string TimerStorageHeader = "<nuttx/typed/backend/timer_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_timer_family_config_t", TimerBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("initial_period_ns", new CInt(1_000_000UL, CIntKind.U64)),
            new CField("capture_tick_hz", new CInt(0UL, CIntKind.U32)),
            new CField("mode", new CInt(1UL, CIntKind.U32)),
            new CField("trgo", new CInt(0UL, CIntKind.U32)),
            new CField("encoder_scale", new CInt(0UL, CIntKind.U32)),
            new CField("capture_mode", new CInt(0UL, CIntKind.U32)),
            new CField("capture_edge", new CInt(0UL, CIntKind.U32)),
            new CField("input_filter", new CInt(0UL, CIntKind.U8)),
            new CField("input_prescaler", new CInt(0UL, CIntKind.U8)),
            new CField("period_mutable", new CBool(true)),
            new CField("ch_a_inverted", new CBool(false)),
            new CField("ch_b_inverted", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_TIMER",
        DeviceType: new CType("os_timer_dev", TimerStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: TimerPublicHeader,
        StorageHeader: TimerStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static TimerFamily Package { get; } = new();

    private TimerFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_TIMER";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_timer_family_reset";

    public int TeardownOrder => 49;

    public static ulong FreqHz(uint hz)
    {
        if (hz == 0u)
            throw new ArgumentOutOfRangeException(nameof(hz), "Timer frequency must be greater than 0 Hz.");
        return 1_000_000_000UL / hz;
    }

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not ITimerNode timer)
            return null;

        switch (timer.TimerMode)
        {
            case TimerModeKind.Periodic:
            case TimerModeKind.OneShot:
            {
                string kind = timer.TimerMode == TimerModeKind.OneShot ? "oneshot" : "counter";
                string mut = timer.PeriodMutable ? "mutable" : "fixed";
                if (timer.InitialPeriodNs >= 1_000UL && timer.InitialPeriodNs % 1_000UL == 0UL)
                {
                    return string.Create(CultureInfo.InvariantCulture,
                        $"{kind} {timer.InitialPeriodNs / 1_000UL} us, {mut}");
                }
                return string.Create(CultureInfo.InvariantCulture,
                    $"{kind} {timer.InitialPeriodNs} ns, {mut}");
            }

            case TimerModeKind.Encoder:
            {
                string scale = timer.EncoderScale switch
                {
                    TimerEncoderScale.X1 => "x1",
                    TimerEncoderScale.X2 => "x2",
                    _ => "x4"
                };
                return string.Create(CultureInfo.InvariantCulture,
                    $"encoder {scale}, filter={timer.InputFilter}");
            }

            case TimerModeKind.Capture:
            {
                string capKind = timer.CaptureMode switch
                {
                    TimerCaptureMode.PwmInput => "pwm-in",
                    TimerCaptureMode.PulseWidth => "pulse-width",
                    _ => "edge"
                };
                string rate = FormatHz(timer.CaptureTickHz);
                return string.Create(CultureInfo.InvariantCulture,
                    $"capture {capKind} ch{timer.CaptureChannel}, {rate}");
            }

            default:
                return "hardware timer";
        }
    }

    private static string FormatHz(uint hz)
    {
        if (hz >= 1_000_000u && hz % 1_000_000u == 0u)
            return string.Create(CultureInfo.InvariantCulture, $"{hz / 1_000_000u} MHz");
        if (hz >= 1_000u && hz % 1_000u == 0u)
            return string.Create(CultureInfo.InvariantCulture, $"{hz / 1_000u} kHz");
        return string.Create(CultureInfo.InvariantCulture, $"{hz} Hz");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsTimerFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: Timer DriverSupport maxDevices must be greater than 0.");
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

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0u;
        foreach (var d in devices)
        {
            if (IsTimerFamily(d.Family))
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

        ulong minDevices = AggregateUsage(mainDevices)[DevicesBudgetKey];
        foreach (var sup in alsoSupport)
        {
            if (!IsTimerFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Timer Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices = sup.MaxDevices;
            if (sup.Budgets is not null)
            {
                foreach (var (key, value) in sup.Budgets)
                {
                    if (key == DevicesBudgetKey)
                    {
                        if (value != sup.MaxDevices)
                        {
                            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                                $"Timer Firmware.AlsoSupport devices budget ({value}) must match MaxDevices ({sup.MaxDevices}).");
                        }
                        supDevices = Math.Max(supDevices, value);
                    }
                    else
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown Timer AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                    }
                }
            }

            if (minDevices + supDevices > uint.MaxValue)
            {
                ctx.Error(supSrc, "OSCFG_VALUE_RANGE",
                    "Timer Firmware.AlsoSupport total device capacity overflows uint32.");
                minDevices = uint.MaxValue;
            }
            else
            {
                minDevices += supDevices;
            }
        }

        uint finalDevices = (uint)minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsTimerFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Timer Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown Timer capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} Timer device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsTimerFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_timer_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsTimerFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    internal static CIdent MapMode(TimerModeKind mode) => mode switch
    {
        TimerModeKind.OneShot => new CIdent("OS_TIMER_MODE_ONESHOT", TimerPublicHeader, 2UL, CIntKind.U32),
        TimerModeKind.Encoder => new CIdent("OS_TIMER_MODE_ENCODER", TimerPublicHeader, 3UL, CIntKind.U32),
        TimerModeKind.Capture => new CIdent("OS_TIMER_MODE_CAPTURE", TimerPublicHeader, 4UL, CIntKind.U32),
        _ => new CIdent("OS_TIMER_MODE_PERIODIC", TimerPublicHeader, 1UL, CIntKind.U32)
    };

    internal static CIdent MapTrgo(TimerTrgo trgo) => trgo switch
    {
        TimerTrgo.Update => new CIdent("OS_TIMER_TRGO_UPDATE", TimerPublicHeader, 1UL, CIntKind.U32),
        TimerTrgo.Enable => new CIdent("OS_TIMER_TRGO_ENABLE", TimerPublicHeader, 2UL, CIntKind.U32),
        _ => new CIdent("OS_TIMER_TRGO_NONE", TimerPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapEncoderScale(TimerEncoderScale scale) => scale switch
    {
        TimerEncoderScale.X1 => new CIdent("OS_TIMER_ENCODER_X1", TimerPublicHeader, 1UL, CIntKind.U32),
        TimerEncoderScale.X2 => new CIdent("OS_TIMER_ENCODER_X2", TimerPublicHeader, 2UL, CIntKind.U32),
        TimerEncoderScale.X4 => new CIdent("OS_TIMER_ENCODER_X4", TimerPublicHeader, 4UL, CIntKind.U32),
        _ => new CIdent("OS_TIMER_ENCODER_NONE", TimerPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapCaptureMode(TimerCaptureMode mode) => mode switch
    {
        TimerCaptureMode.Edge => new CIdent("OS_TIMER_CAPTURE_EDGE", TimerPublicHeader, 1UL, CIntKind.U32),
        TimerCaptureMode.PulseWidth => new CIdent("OS_TIMER_CAPTURE_PULSE_WIDTH", TimerPublicHeader, 2UL, CIntKind.U32),
        TimerCaptureMode.PwmInput => new CIdent("OS_TIMER_CAPTURE_PWM_INPUT", TimerPublicHeader, 3UL, CIntKind.U32),
        _ => new CIdent("OS_TIMER_CAPTURE_NONE", TimerPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapCaptureEdge(TimerCaptureEdge edge) => edge switch
    {
        TimerCaptureEdge.Rising => new CIdent("OS_TIMER_EDGE_RISING", TimerPublicHeader, 1UL, CIntKind.U32),
        TimerCaptureEdge.Falling => new CIdent("OS_TIMER_EDGE_FALLING", TimerPublicHeader, 2UL, CIntKind.U32),
        TimerCaptureEdge.Both => new CIdent("OS_TIMER_EDGE_BOTH", TimerPublicHeader, 3UL, CIntKind.U32),
        _ => new CIdent("OS_TIMER_EDGE_NONE", TimerPublicHeader, 0UL, CIntKind.U32)
    };
}

public abstract record TimerNodeBase : DeviceNode, ITimerNode, IBindableDeviceNode
{
    protected TimerNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => TimerFamily.Ref;

    public abstract TimerModeKind TimerMode { get; }
    public virtual ulong InitialPeriodNs => 0UL;
    public virtual uint CaptureTickHz => 0u;
    public virtual TimerTrgo Trgo => TimerTrgo.None;
    public virtual TimerEncoderScale EncoderScale => TimerEncoderScale.None;
    public virtual TimerCaptureMode CaptureMode => TimerCaptureMode.None;
    public virtual TimerCaptureEdge CaptureEdge => TimerCaptureEdge.None;
    public virtual byte CaptureChannel => 0;
    public virtual byte InputFilter => 0;
    public virtual byte InputPrescaler => 0;
    public virtual bool PeriodMutable => false;
    public virtual bool ChAInverted => false;
    public virtual bool ChBInverted => false;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        TimerFamily.Ref.FamilyConfigType,
        [
            new CField("initial_period_ns", new CInt(InitialPeriodNs, CIntKind.U64)),
            new CField("capture_tick_hz", new CInt(CaptureTickHz, CIntKind.U32)),
            new CField("mode", TimerFamily.MapMode(TimerMode)),
            new CField("trgo", TimerFamily.MapTrgo(Trgo)),
            new CField("encoder_scale", TimerFamily.MapEncoderScale(EncoderScale)),
            new CField("capture_mode", TimerFamily.MapCaptureMode(CaptureMode)),
            new CField("capture_edge", TimerFamily.MapCaptureEdge(CaptureEdge)),
            new CField("input_filter", new CInt(InputFilter, CIntKind.U8)),
            new CField("input_prescaler", new CInt(InputPrescaler, CIntKind.U8)),
            new CField("period_mutable", new CBool(PeriodMutable)),
            new CField("ch_a_inverted", new CBool(ChAInverted)),
            new CField("ch_b_inverted", new CBool(ChBInverted))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (!Enum.IsDefined(TimerMode))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Timer '{Name}' mode ({TimerMode}) is not a valid TimerModeKind value.");
            return;
        }

        if (InputFilter > 15)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Timer '{Name}' inputFilter ({InputFilter}) exceeds maximum hardware filter (15).");
        }

        switch (TimerMode)
        {
            case TimerModeKind.Periodic:
            case TimerModeKind.OneShot:
                if (InitialPeriodNs == 0UL)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' initialPeriodNs must be greater than 0 in Counter mode.");
                }
                if (!Enum.IsDefined(Trgo))
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' trgo ({Trgo}) is not a valid TimerTrgo value.");
                }
                break;

            case TimerModeKind.Encoder:
                if (!Enum.IsDefined(EncoderScale) || EncoderScale == TimerEncoderScale.None)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' encoderScale ({EncoderScale}) must be X1, X2, or X4 in Encoder mode.");
                }
                break;

            case TimerModeKind.Capture:
                if (CaptureTickHz == 0u)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' captureTickHz must be greater than 0 in Capture mode.");
                }
                if (!Enum.IsDefined(CaptureMode) || CaptureMode == TimerCaptureMode.None)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' captureMode ({CaptureMode}) must be Edge, PulseWidth, or PwmInput.");
                }
                if (!Enum.IsDefined(CaptureEdge) || CaptureEdge == TimerCaptureEdge.None)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' captureEdge ({CaptureEdge}) must be Rising, Falling, or Both.");
                }
                else if (CaptureEdge == TimerCaptureEdge.Both && CaptureMode != TimerCaptureMode.Edge)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' captureEdge=Both is only valid for CaptureMode.Edge.");
                }
                if (CaptureMode == TimerCaptureMode.Edge)
                {
                    if (InputPrescaler is not (1 or 2 or 4 or 8))
                    {
                        ctx.Error(Source, "OSCFG_VALUE_RANGE",
                            $"Timer '{Name}' inputPrescaler ({InputPrescaler}) must be 1, 2, 4, or 8 in Edge capture mode.");
                    }
                }
                else if (InputPrescaler != 1)
                {
                    ctx.Error(Source, "OSCFG_VALUE_RANGE",
                        $"Timer '{Name}' inputPrescaler ({InputPrescaler}) must be 1 in {CaptureMode} mode.");
                }
                break;
        }
    }
}
