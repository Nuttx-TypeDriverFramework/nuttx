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

public sealed class AdcFamily : IFamilyPackage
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

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_ADC";

    public string? FingerprintCapTag => "adc_cap";

    public string? ResetFunction => "os_adc_family_reset";

    public int TeardownOrder => 24;

    public string? DescribeDevice(IDeviceNode node)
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
        int maxDevices = 1,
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
        if (maxDevices <= 0)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                "ADC DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(driver, (uint)maxDevices, null, null, new SourceRef(file, member));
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

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0;
        foreach (var d in devices)
        {
            if (IsAdcFamily(d.Family))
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
            if (IsAdcFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsAdcFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"ADC Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown ADC capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} ADC channel device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsAdcFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_adc_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsAdcFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "adc", StringComparison.OrdinalIgnoreCase);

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

public abstract class AdcChannelNodeBase : IAdcChannelNode
{
    protected AdcChannelNodeBase(
        string name,
        IDeviceNode? parent,
        byte resolutionBits,
        byte groupChannelCount,
        AdcInputMode inputMode,
        AdcInternalKind internalKind,
        uint fullScaleCode,
        uint vrefUv,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        Parent = parent;
        ResolutionBits = resolutionBits;
        GroupChannelCount = groupChannelCount;
        InputMode = inputMode;
        InternalKind = internalKind;
        FullScaleCode = fullScaleCode;
        VrefUv = vrefUv;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? name : callerMember);
    }

    public string Name { get; }
    public IDeviceNode? Parent { get; }
    public FamilyRef Family => AdcFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.External;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];

    public byte ResolutionBits { get; }
    public byte GroupChannelCount { get; }
    public AdcInputMode InputMode { get; }
    public AdcInternalKind InternalKind { get; }
    public uint FullScaleCode { get; }
    public uint VrefUv { get; }

    public CValue FamilyConfig => new CStruct(
        AdcFamily.Ref.FamilyConfigType,
        [
            new CField("resolution_bits", new CInt(ResolutionBits, CIntKind.U8)),
            new CField("group_channel_count", new CInt(GroupChannelCount, CIntKind.U8)),
            new CField("input_mode", AdcFamily.MapInputMode(InputMode)),
            new CField("internal_kind", AdcFamily.MapInternalKind(InternalKind)),
            new CField("full_scale_code", new CInt(FullScaleCode, CIntKind.U32)),
            new CField("vref_uv", new CInt(VrefUv, CIntKind.U32))
        ]);

    public virtual void Validate(ValidationContext ctx)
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
