using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public sealed record QuadNorSpec(
    string Name,
    uint ExpectedJedecId,
    uint TotalBytes,
    uint EraseSize,
    uint BlockEraseSize,
    uint PageSize,
    byte QuadReadCmd,
    byte QuadReadDummy,
    byte QuadProgCmd,
    byte SectorEraseCmd,
    byte BlockEraseCmd,
    bool VolatileQeWrite,
    uint MaxHz);

public sealed class MtdFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";

    private static readonly CType FamilyConfigStructType =
        new("os_mtd_family_config_t", "<nuttx/typed/backend/mtd.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("flags", new CInt(0, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "mtd",
        ConfigSymbol: "OS_MTD",
        DeviceType: new CType("os_mtd_dev", "<nuttx/typed/backend/mtd_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/mtd.h>",
        StorageHeader: "<nuttx/typed/backend/mtd_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static MtdFamily Package { get; } = new();

    private MtdFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_MTD";

    public string? ResetFunction => "os_mtd_family_reset";

    public int TeardownOrder => 30;

    public string? DescribeDevice(IDeviceNode node) => null;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (driver.Family != Ref)
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        return new DriverSupport(driver, maxDevices, null, extraConfigSymbols, new SourceRef(file, member));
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
            if (IsMtdFamily(d.Family))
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
            if (IsMtdFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsMtdFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"MTD Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown MTD capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} MTD device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsMtdFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return [new FamilyStoragePool("g_os_mtd_devs", devType, maxDevices, IsDevicePool: true)];
    }

    internal static bool IsMtdFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "mtd", StringComparison.OrdinalIgnoreCase);
}
