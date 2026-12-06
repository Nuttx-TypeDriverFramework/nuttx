using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IGfx2dNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class Gfx2dFamily : IFamilyPackage
{
    public const string FamilyKind = "gfx2d";
    public const string DevicesBudgetKey = "devices";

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

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_GFX2D";

    public string? FingerprintCapTag => "gfx2d_cap";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_gfx2d_family_reset";

    public int TeardownOrder => 45;

    public string? DescribeDevice(IDeviceNode node) =>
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

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            extraConfigSymbols ?? (driver.SupportsDma ? ["OS_DMA"] : null),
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

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0u;
        foreach (var d in devices)
        {
            if (IsGfx2dFamily(d.Family))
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
            if (!IsGfx2dFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"Gfx2d Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }
            checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsGfx2dFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Gfx2d Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown Gfx2d capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} Gfx2d device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsGfx2dFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_gfx2d_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsGfx2dFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);
}

public abstract class Gfx2dNodeBase : IGfx2dNode, IDmaTransportNode
{
    protected Gfx2dNodeBase(
        string name,
        IDeviceNode? parent = null,
        uint flags = 0u,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        Parent = parent;
        Flags = flags;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? name : callerMember);
    }

    public string Name { get; }
    public IDeviceNode? Parent { get; }
    public FamilyRef Family => Gfx2dFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public uint Flags { get; }
    public virtual bool UsesDmaTransport => true;

    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];

    public virtual CValue FamilyConfig => new CStruct(
        Gfx2dFamily.Ref.FamilyConfigType,
        [
            new CField("flags", new CInt(Flags, CIntKind.U32))
        ]);

    public virtual void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        if (Flags != 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"Gfx2d '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
