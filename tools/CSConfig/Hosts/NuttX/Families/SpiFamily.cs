using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum SpiMode : byte
{
    Mode0 = 0,
    Mode1 = 1,
    Mode2 = 2,
    Mode3 = 3
}

public interface ISpiBus : IDeviceNode
{
    uint MaxHz { get; }
    ResourceUse BuildCsPinResource(IPin csPin, bool activeLow, SourceRef ownerSource);
    uint GetCsPinHandle(IPin csPin, bool activeLow, SourceRef ownerSource);
    void ValidateCsPin(IPin csPin, SourceRef ownerSource, ValidationContext ctx);
}

public sealed class SpiFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";

    private static readonly CType FamilyConfigStructType =
        new("os_spi_family_config_t", "<nuttx/typed/backend/spi.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("max_hz", new CInt(20_000_000, CIntKind.U32)),
            new CField("max_sessions", new CInt(8, CIntKind.U32)),
            new CField("use_dma", new CBool(false))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "spi",
        ConfigSymbol: "OS_SPI",
        DeviceType: new CType("os_spi_dev", "<nuttx/typed/backend/spi_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/spi.h>",
        StorageHeader: "<nuttx/typed/backend/spi_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static SpiFamily Package { get; } = new();

    private SpiFamily() { }

    public FamilyRef Family => Ref;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        bool useDma = false,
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

        return new DriverSupport(
            driver,
            maxDevices,
            null,
            useDma ? ["OS_DMA"] : null,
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
        uint count = 0;
        foreach (var d in devices)
        {
            if (IsSpiFamily(d.Family))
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
            if (IsSpiFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsSpiFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"SPI Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown SPI capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} SPI bus device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsSpiFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return [new FamilyStoragePool("g_os_spi_devs", devType, maxDevices)];
    }

    internal static bool IsSpiFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "spi", StringComparison.OrdinalIgnoreCase);
}

public abstract class SpiBusNodeBase : ISpiBus
{
    protected SpiBusNodeBase(
        string name,
        uint maxHz,
        bool useDma = false,
        uint maxSessions = 8,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        MaxHz = maxHz;
        UseDma = useDma;
        MaxSessions = maxSessions;
        Source = source ?? new SourceRef(callerFile, callerMember);
    }

    public string Name { get; }
    public virtual IDeviceNode? Parent => null;
    public FamilyRef Family => SpiFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];

    public uint MaxHz { get; }
    public bool UseDma { get; }
    public uint MaxSessions { get; }

    public CValue FamilyConfig => new CStruct(
        SpiFamily.Ref.FamilyConfigType,
        [
            new CField("max_hz", new CInt(MaxHz, CIntKind.U32)),
            new CField("max_sessions", new CInt(MaxSessions, CIntKind.U32)),
            new CField("use_dma", new CBool(UseDma))
        ]);

    public abstract ResourceUse BuildCsPinResource(IPin csPin, bool activeLow, SourceRef ownerSource);
    public abstract uint GetCsPinHandle(IPin csPin, bool activeLow, SourceRef ownerSource);
    public abstract void ValidateCsPin(IPin csPin, SourceRef ownerSource, ValidationContext ctx);

    public virtual void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        if (MaxHz == 0u)
        {
            ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                $"SPI bus '{Name}' MaxHz must be greater than 0.");
        }
        if (MaxSessions is 0u or > 8u)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SPI bus '{Name}' MaxSessions ({MaxSessions}) must be within 1..8.");
        }
    }
}
