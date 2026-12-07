using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface ICrcNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class CrcFamily : IFamilyPackage
{
    public const string FamilyKind = "crc";
    public const string DevicesBudgetKey = "devices";

    private const string CrcPublicHeader = "<nuttx/typed/crc.h>";
    private const string CrcBackendHeader = "<nuttx/typed/backend/crc.h>";
    private const string CrcStorageHeader = "<nuttx/typed/backend/crc_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_crc_family_config_t", CrcBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0UL, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: FamilyKind,
        ConfigSymbol: "OS_CRC",
        DeviceType: new CType("os_crc_dev", CrcStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: CrcPublicHeader,
        StorageHeader: CrcStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static CrcFamily Package { get; } = new();

    private CrcFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_CRC";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_crc_family_reset";

    public int TeardownOrder => 50;

    public string? DescribeDevice(IDeviceNode node) =>
        node is ICrcNode ? "hardware CRC accelerator" : null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsCrcFamily(driver.Family))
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
                "OSCFG_CONFIG_MISSING: CRC DriverSupport maxDevices must be greater than 0.");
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

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        ulong count64 = AggregateUsage64(devices);

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = (uint)Math.Min(count64, uint.MaxValue)
        };
    }

    private static ulong AggregateUsage64(IEnumerable<IDeviceNode> devices)
    {
        ulong count = 0UL;
        foreach (var d in devices)
        {
            if (IsCrcFamily(d.Family))
                count = SaturatingAdd(count, 1UL);
        }

        return count;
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

        var defaultSrc = defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
        ulong minDevices64 = AggregateUsage64(mainDevices);

        foreach (var sup in alsoSupport)
        {
            if (!IsCrcFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"CRC Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }

            ulong supDevices64 = sup.MaxDevices;
            if (sup.Budgets is not null)
            {
                foreach (var (key, value) in sup.Budgets)
                {
                    if (key == DevicesBudgetKey)
                    {
                        if (value != sup.MaxDevices)
                        {
                            ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                                $"CRC Firmware.AlsoSupport devices budget ({value}) must match MaxDevices ({sup.MaxDevices}).");
                        }
                        supDevices64 = Math.Max(supDevices64, value);
                    }
                    else
                    {
                        ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                            $"Unknown CRC AlsoSupport budget key '{key}'. Expected '{DevicesBudgetKey}'.");
                    }
                }
            }

            minDevices64 = SaturatingAdd(minDevices64, supDevices64);
        }

        if (minDevices64 > uint.MaxValue)
        {
            ctx.Error(defaultSrc, "OSCFG_VALUE_RANGE",
                $"Total CRC devices requirement ({minDevices64}) exceeds 32-bit firmware capacity limit ({uint.MaxValue}).");
            minDevices64 = uint.MaxValue;
        }

        uint minDevices = (uint)minDevices64;
        uint finalDevices = minDevices;

        foreach (var cap in explicitCapacities)
        {
            if (!IsCrcFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"CRC Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown CRC capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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

        ulong used = AggregateUsage64(boardDevices);
        uint max = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (used > max)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {used} CRC device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsCrcFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_crc_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsCrcFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, FamilyKind, StringComparison.OrdinalIgnoreCase);

    private static ulong SaturatingAdd(ulong a, ulong b) =>
        a <= ulong.MaxValue - b ? a + b : ulong.MaxValue;
}

public abstract record CrcNodeBase : DeviceNode, ICrcNode, IBindableDeviceNode
{
    protected CrcNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => CrcFamily.Ref;
    public uint Flags { get; init; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        CrcFamily.Ref.FamilyConfigType,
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
                $"CRC '{Name}' reserved flags (0x{Flags:X}) must be 0.");
        }
    }
}
