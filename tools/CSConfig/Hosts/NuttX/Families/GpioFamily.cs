using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum GpioDirection : uint
{
    Input = 0,
    Output = 1
}

public enum GpioDrive : uint
{
    PushPull = 0,
    OpenDrain = 1
}

public enum GpioPull : uint
{
    None = 0,
    Up = 1,
    Down = 2
}

public enum GpioLevel : uint
{
    Inactive = 0,
    Active = 1
}

// Deliberately a reference type (`sealed record`, NOT `record struct`) per T14 / ECMA-334 §12.8.17.2.4:
// on `GpioIrq? irq = null`, `irq: new()` yields non-null `new GpioIrq(0)` and `irq: new(20)` yields
// non-null `new GpioIrq(20)` (a `Nullable<struct>` would silently evaluate `new()` to `null`!).
public sealed record GpioIrq(uint DebounceMs = 0);

public abstract record GpioMode
{
    private GpioMode() { }

    public sealed record OutputMode(
        bool InitialActive = false,
        GpioDrive Drive = GpioDrive.PushPull,
        GpioPull Pull = GpioPull.None) : GpioMode;

    public sealed record InputMode(
        GpioPull Pull = GpioPull.None,
        GpioIrq? Irq = null) : GpioMode;

    public static GpioMode Output(bool initialActive = false, GpioPull pull = GpioPull.None) =>
        new OutputMode(initialActive, GpioDrive.PushPull, pull);

    public static GpioMode OpenDrain(bool initialActive = false, GpioPull pull = GpioPull.None) =>
        new OutputMode(initialActive, GpioDrive.OpenDrain, pull);

    public static GpioMode Input(GpioPull pull = GpioPull.None, GpioIrq? irq = null) =>
        new InputMode(pull, irq);
}

public interface IGpioNode : IDeviceNode
{
    GpioDirection Direction { get; }
    GpioDrive Drive { get; }
    GpioPull Pull { get; }
    GpioLevel InitialLevel { get; }
    bool ActiveLow { get; }
    bool EnableIrq { get; }
    uint DebounceMs { get; }
}

public sealed class GpioFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";

    public const uint CapInput = 1u << 0;
    public const uint CapOutput = 1u << 1;
    public const uint CapIrq = 1u << 2;
    public const uint MaxDebounceMs = 60_000u;

    private const string GpioPublicHeader = "<nuttx/typed/gpio.h>";
    private const string GpioBackendHeader = "<nuttx/typed/backend/gpio.h>";
    private const string GpioStorageHeader = "<nuttx/typed/backend/gpio_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_gpio_family_config_t", GpioBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("caps", new CInt(CapInput, CIntKind.U32)),
            new CField("debounce_ms", new CInt(0, CIntKind.U32)),
            new CField("initial_direction", MapDirection(GpioDirection.Input)),
            new CField("initial_drive", MapDrive(GpioDrive.PushPull)),
            new CField("initial_pull", MapPull(GpioPull.None)),
            new CField("initial_level", MapLevel(GpioLevel.Inactive)),
            new CField("active_low", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "gpio",
        ConfigSymbol: "OS_GPIO",
        DeviceType: new CType("os_gpio_dev", GpioStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: GpioPublicHeader,
        StorageHeader: GpioStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static GpioFamily Package { get; } = new();

    private GpioFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_GPIO";

    public string? FingerprintCapTag => "gpio_cap";

    public string? ResetFunction => "os_gpio_family_reset";

    public int TeardownOrder => 10;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IGpioNode gpio)
            return null;

        string dir = gpio.Direction == GpioDirection.Output
            ? (gpio.Drive == GpioDrive.OpenDrain ? "OUT-OD" : "OUT-PP")
            : "IN";
        string pol = gpio.ActiveLow ? "active-low" : "active-high";
        if (gpio.EnableIrq)
        {
            return gpio.DebounceMs > 0u
                ? string.Create(CultureInfo.InvariantCulture, $"{dir}, {pol}, IRQ, debounce {gpio.DebounceMs} ms")
                : $"{dir}, {pol}, IRQ";
        }
        return $"{dir}, {pol}";
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsGpioFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        return new DriverSupport(driver, maxDevices, null, null, new SourceRef(file, member));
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
        uint count = 0;
        foreach (var d in devices)
        {
            if (IsGpioFamily(d.Family))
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
            if (IsGpioFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsGpioFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"GPIO Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown GPIO capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} GPIO device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsGpioFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_gpio_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsGpioFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "gpio", StringComparison.OrdinalIgnoreCase);

    internal static CIdent MapDirection(GpioDirection direction) => direction switch
    {
        GpioDirection.Output => new CIdent("OS_GPIO_DIR_OUTPUT", GpioPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_GPIO_DIR_INPUT", GpioPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapDrive(GpioDrive drive) => drive switch
    {
        GpioDrive.OpenDrain => new CIdent("OS_GPIO_DRIVE_OPEN_DRAIN", GpioPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_GPIO_DRIVE_PUSH_PULL", GpioPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapPull(GpioPull pull) => pull switch
    {
        GpioPull.Up => new CIdent("OS_GPIO_PULL_UP", GpioPublicHeader, 1UL, CIntKind.U32),
        GpioPull.Down => new CIdent("OS_GPIO_PULL_DOWN", GpioPublicHeader, 2UL, CIntKind.U32),
        _ => new CIdent("OS_GPIO_PULL_NONE", GpioPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapLevel(GpioLevel level) => level switch
    {
        GpioLevel.Active => new CIdent("OS_GPIO_ACTIVE", GpioPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_GPIO_INACTIVE", GpioPublicHeader, 0UL, CIntKind.U32)
    };
}

public abstract record GpioNodeBase : DeviceNode, IGpioNode, IBindableDeviceNode
{
    protected GpioNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => GpioFamily.Ref;
    public override InitLevel Level => InitLevel.SocInfra;

    public abstract GpioDirection Direction { get; }
    public abstract GpioDrive Drive { get; }
    public abstract GpioPull Pull { get; }
    public abstract GpioLevel InitialLevel { get; }
    public abstract bool ActiveLow { get; }
    public abstract bool EnableIrq { get; }
    public abstract uint DebounceMs { get; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public uint EffectiveCaps
    {
        get
        {
            uint caps = GpioFamily.CapInput;
            if (Direction == GpioDirection.Output)
                caps |= GpioFamily.CapOutput;
            if (EnableIrq)
                caps |= GpioFamily.CapIrq;
            return caps;
        }
    }

    public bool InitialPhysicalHigh =>
        (InitialLevel == GpioLevel.Active) ^ ActiveLow;

    public override CValue FamilyConfig => new CStruct(
        GpioFamily.Ref.FamilyConfigType,
        [
            new CField("caps", new CInt(EffectiveCaps, CIntKind.U32)),
            new CField("debounce_ms", new CInt(DebounceMs, CIntKind.U32)),
            new CField("initial_direction", GpioFamily.MapDirection(Direction)),
            new CField("initial_drive", GpioFamily.MapDrive(Drive)),
            new CField("initial_pull", GpioFamily.MapPull(Pull)),
            new CField("initial_level", GpioFamily.MapLevel(InitialLevel)),
            new CField("active_low", new CBool(ActiveLow))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (!Enum.IsDefined(Direction))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"GPIO '{Name}' direction ({Direction}) is not a valid GpioDirection value.");
        }

        if (!Enum.IsDefined(Drive))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"GPIO '{Name}' drive ({Drive}) is not a valid GpioDrive value.");
        }

        if (!Enum.IsDefined(Pull))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"GPIO '{Name}' pull ({Pull}) is not a valid GpioPull value.");
        }

        if (!Enum.IsDefined(InitialLevel))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"GPIO '{Name}' initialLevel ({InitialLevel}) is not a valid GpioLevel value.");
        }

        if (EnableIrq && Direction != GpioDirection.Input)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"GPIO '{Name}' cannot enable IRQ when Direction is {Direction}; only Input GPIO lines may enable interrupts.");
        }

        if (!EnableIrq && DebounceMs > 0u)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"GPIO '{Name}' sets debounceMs={DebounceMs} without enableIrq=true; debounce requires interrupts to be enabled.");
        }

        if (DebounceMs > GpioFamily.MaxDebounceMs)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"GPIO '{Name}' debounceMs ({DebounceMs}) exceeds maximum allowed ({GpioFamily.MaxDebounceMs} ms).");
        }

        if (Direction == GpioDirection.Output && Drive == GpioDrive.PushPull && Pull != GpioPull.None)
        {
            ctx.Warning(Source, "OSCFG_PIN_CONFLICT",
                $"GPIO '{Name}' enables internal pull ({Pull}) on a PushPull output; consider GpioPull.None.");
        }
    }
}
