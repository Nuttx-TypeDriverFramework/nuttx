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

public sealed class MtdFamily : DeviceCountFamilyPackageBase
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

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_MTD";

    protected override string DisplayName => "MTD";

    public override string? ResetFunction => "os_mtd_family_reset";

    public override int TeardownOrder => 30;

    public override bool IsSessionParked => true;

    public override string? DescribeDevice(IDeviceNode node) => null;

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

    internal static bool IsMtdFamily(FamilyRef? f) =>
        IsFamilyName(f, "mtd");
}
