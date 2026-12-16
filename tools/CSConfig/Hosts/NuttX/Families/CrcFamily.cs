using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface ICrcNode : IDeviceNode
{
    uint Flags { get; }
}

public sealed class CrcFamily : FamilyPackageBase
{
    public const string FamilyKind = "crc";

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

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_CRC";

    public override bool IsSessionParked => true;

    public override string? ResetFunction => "os_crc_family_reset";

    public override int TeardownOrder => 50;

    public override string? DescribeDevice(IDeviceNode node) =>
        node is ICrcNode ? "hardware CRC accelerator" : null;

    public static DriverSupport Support(
        DriverRef driver,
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

        return new DriverSupport(
            driver,
            extraConfigSymbols,
            new SourceRef(file, member),
            null);
    }

    public static bool IsCrcFamily(FamilyRef? f) =>
        IsFamilyName(f, FamilyKind);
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
