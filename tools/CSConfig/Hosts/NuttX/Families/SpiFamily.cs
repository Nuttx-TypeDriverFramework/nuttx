using System.Numerics;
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
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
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
        TransportMode transport = TransportMode.Irq,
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
            transport == TransportMode.Dma ? ["OS_DMA"] : null,
            new SourceRef(file, member),
            [transport]);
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
        TransportMode transport = TransportMode.Irq,
        uint maxSessions = 8,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        MaxHz = maxHz;
        Transport = transport;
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
    public TransportMode Transport { get; }
    public uint MaxSessions { get; }

    protected virtual IChip? Chip => null;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 1;
    protected virtual ushort RxDmaAlignBytes => 1;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    public FamilyDmaCaps DmaCaps
    {
        get
        {
            bool useTxDma = Transport == TransportMode.Dma && TxDmaMasterId is < 64u;
            bool useRxDma = Transport == TransportMode.Dma && RxDmaMasterId is < 64u;
            return new FamilyDmaCaps(
                TxMode: Transport,
                TxMasterId: (byte)(useTxDma ? TxDmaMasterId!.Value : 0u),
                TxAlignBytes: TxDmaAlignBytes,
                TxMaxStepBytes: useTxDma ? TxDmaMaxStepBytes : 0u,
                RxMode: Transport,
                RxMasterId: (byte)(useRxDma ? RxDmaMasterId!.Value : 0u),
                RxAlignBytes: RxDmaAlignBytes,
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u);
        }
    }

    public CValue FamilyConfig => new CStruct(
        SpiFamily.Ref.FamilyConfigType,
        [
            new CField("max_hz", new CInt(MaxHz, CIntKind.U32)),
            new CField("max_sessions", new CInt(MaxSessions, CIntKind.U32)),
            new CField("dma", DmaCaps.ToCStruct())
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

        if (!Enum.IsDefined(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SPI bus '{Name}' transport ({Transport}) is not a valid TransportMode value.");
            return;
        }

        if (!Driver.SupportsTransport(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SPI bus '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}' (Supports{Transport}=false).");
        }

        if (Transport == TransportMode.Dma)
        {
            if (TxDmaMasterId is null || RxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"SPI bus '{Name}' uses TransportMode.Dma and requires both TX and RX DMA master IDs.");
            }
            else
            {
                ValidateDirectionMaster(ctx, "TX", TxDmaMasterId.Value, TxDmaAlignBytes);
                ValidateDirectionMaster(ctx, "RX", RxDmaMasterId.Value, RxDmaAlignBytes);
            }
        }
        else if (TxDmaMasterId is not null || RxDmaMasterId is not null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"SPI bus '{Name}' uses TransportMode.{Transport} and must not bind DMA master IDs.");
        }
    }

    private void ValidateDirectionMaster(ValidationContext ctx, string dirLabel, uint masterId, ushort alignBytes)
    {
        if (alignBytes == 0 || !BitOperations.IsPow2((uint)alignBytes))
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"SPI bus '{Name}' {dirLabel} DMA alignment ({alignBytes}) must be a non-zero power of two.");
        }

        if (masterId >= 64u)
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"SPI bus '{Name}' {dirLabel} DMA master ID ({masterId}) must be in range 0..63.");
            return;
        }

        ulong bit = 1UL << (int)masterId;
        if (Driver.SupportedMasterMask != 0UL && (Driver.SupportedMasterMask & bit) == 0UL)
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"SPI bus '{Name}' {dirLabel} DMA master ID {masterId} is not supported by driver '{Driver.Symbol}' (SupportedMasterMask=0x{Driver.SupportedMasterMask:X}).");
        }

        var windows = MemoryWindows;
        if (windows.Count > 0)
        {
            bool hasReachableRw = windows.Any(w =>
                (w.Access & MemoryAccess.ReadWrite) == MemoryAccess.ReadWrite &&
                (w.MasterMask & bit) != 0UL);
            if (!hasReachableRw)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"SPI bus '{Name}' {dirLabel} DMA master ID {masterId} cannot reach any read-write memory window on chip.");
            }
        }
    }
}
