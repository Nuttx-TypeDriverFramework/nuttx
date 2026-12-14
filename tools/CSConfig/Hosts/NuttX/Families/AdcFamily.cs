using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum AdcInputMode : uint
{
    SingleEnded = 0,
    Differential = 1
}

public enum AdcInternalKind : uint
{
    None = 0,
    VrefInt = 1,
    TempSensor = 2,
    VbatDiv4 = 3
}

public interface IAdcChannelNode : IDeviceNode
{
    byte ResolutionBits { get; }
    byte GroupChannelCount { get; }
    AdcInputMode InputMode { get; }
    AdcInternalKind InternalKind { get; }
    uint FullScaleCode { get; }
    uint VrefUv { get; }
}

public sealed class AdcFamily : DeviceCountFamilyPackageBase
{
    public const string DevicesBudgetKey = "devices";

    private const string AdcPublicHeader = "<nuttx/typed/adc.h>";
    private const string AdcBackendHeader = "<nuttx/typed/backend/adc.h>";
    private const string AdcStorageHeader = "<nuttx/typed/backend/adc_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_adc_family_config_t", AdcBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("resolution_bits", new CInt(12, CIntKind.U8)),
            new CField("group_channel_count", new CInt(1, CIntKind.U8)),
            new CField("input_mode", MapInputMode(AdcInputMode.SingleEnded)),
            new CField("internal_kind", MapInternalKind(AdcInternalKind.None)),
            new CField("full_scale_code", new CInt(4095u, CIntKind.U32)),
            new CField("vref_uv", new CInt(3_300_000u, CIntKind.U32))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "adc",
        ConfigSymbol: "OS_ADC",
        DeviceType: new CType("os_adc_dev", AdcStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: AdcPublicHeader,
        StorageHeader: AdcStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static AdcFamily Package { get; } = new();

    private AdcFamily() { }

    public override FamilyRef Family => Ref;

    public override string CFamilyEnumMacro => "OS_FAMILY_ADC";

    protected override string DisplayName => "ADC";

    protected override string SubsetDeviceNoun => "ADC channel device(s)";

    public override string? ResetFunction => "os_adc_family_reset";

    public override int TeardownOrder => 24;

    public override string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IAdcChannelNode ch)
            return null;

        string mode = ch.InputMode == AdcInputMode.Differential ? "diff" : "single";
        string kind = ch.InternalKind switch
        {
            AdcInternalKind.VrefInt => "vrefint",
            AdcInternalKind.TempSensor => "temp",
            AdcInternalKind.VbatDiv4 => "vbat/4",
            _ => ch.GroupChannelCount > 1 ? $"group({ch.GroupChannelCount})" : "ext"
        };
        return string.Create(
            CultureInfo.InvariantCulture,
            $"{ch.ResolutionBits}-bit {mode}, {kind}, Vref={ch.VrefUv / 1000u} mV");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsAdcFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }
        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                "ADC DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(driver, maxDevices, null, null, new SourceRef(file, member));
    }

    public static FamilyCapacity Max(
        int devices,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        if (devices < 0)
            throw new ArgumentOutOfRangeException(nameof(devices), "ADC capacity devices must be non-negative.");

        return new FamilyCapacity(
            Ref,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = (uint)devices },
            new SourceRef(file, member));
    }

    public static bool IsAdcFamily(FamilyRef? f) =>
        IsFamilyName(f, "adc");

    internal static CIdent MapInputMode(AdcInputMode mode) => mode switch
    {
        AdcInputMode.Differential => new CIdent("OS_ADC_INPUT_DIFFERENTIAL", AdcPublicHeader, 1UL, CIntKind.U32),
        _ => new CIdent("OS_ADC_INPUT_SINGLE_ENDED", AdcPublicHeader, 0UL, CIntKind.U32)
    };

    internal static CIdent MapInternalKind(AdcInternalKind kind) => kind switch
    {
        AdcInternalKind.VrefInt => new CIdent("OS_ADC_INTERNAL_VREFINT", AdcPublicHeader, 1UL, CIntKind.U32),
        AdcInternalKind.TempSensor => new CIdent("OS_ADC_INTERNAL_TEMP_SENSOR", AdcPublicHeader, 2UL, CIntKind.U32),
        AdcInternalKind.VbatDiv4 => new CIdent("OS_ADC_INTERNAL_VBAT_DIV4", AdcPublicHeader, 3UL, CIntKind.U32),
        _ => new CIdent("OS_ADC_INTERNAL_NONE", AdcPublicHeader, 0UL, CIntKind.U32)
    };
}

public abstract record AdcChannelNodeBase : DeviceNode, IAdcChannelNode, IBindableDeviceNode
{
    protected AdcChannelNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => AdcFamily.Ref;
    public override InitLevel Level => InitLevel.External;

    public abstract byte ResolutionBits { get; }
    public abstract byte GroupChannelCount { get; }
    public abstract AdcInputMode InputMode { get; }
    public abstract AdcInternalKind InternalKind { get; }
    public abstract uint FullScaleCode { get; }
    public abstract uint VrefUv { get; }

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override CValue FamilyConfig => new CStruct(
        AdcFamily.Ref.FamilyConfigType,
        [
            new CField("resolution_bits", new CInt(ResolutionBits, CIntKind.U8)),
            new CField("group_channel_count", new CInt(GroupChannelCount, CIntKind.U8)),
            new CField("input_mode", AdcFamily.MapInputMode(InputMode)),
            new CField("internal_kind", AdcFamily.MapInternalKind(InternalKind)),
            new CField("full_scale_code", new CInt(FullScaleCode, CIntKind.U32)),
            new CField("vref_uv", new CInt(VrefUv, CIntKind.U32))
        ]);

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (ResolutionBits is 0 or > 24)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' resolutionBits ({ResolutionBits}) must be within 1..24.");
        }

        if (GroupChannelCount is 0 or > 16)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' groupChannelCount ({GroupChannelCount}) must be within 1..16.");
        }

        if (!Enum.IsDefined(InputMode))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' inputMode ({InputMode}) is not a valid AdcInputMode value.");
        }

        if (!Enum.IsDefined(InternalKind))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' internalKind ({InternalKind}) is not a valid AdcInternalKind value.");
        }

        if (InternalKind != AdcInternalKind.None && GroupChannelCount != 1)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"ADC internal channel '{Name}' must have groupChannelCount == 1 (got {GroupChannelCount}).");
        }

        if (InternalKind != AdcInternalKind.None && InputMode != AdcInputMode.SingleEnded)
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"ADC internal channel '{Name}' ({InternalKind}) must use AdcInputMode.SingleEnded.");
        }

        if (FullScaleCode == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' fullScaleCode must be greater than 0.");
        }

        if (VrefUv == 0u)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ADC channel '{Name}' vrefUv must be greater than 0.");
        }
    }
}
