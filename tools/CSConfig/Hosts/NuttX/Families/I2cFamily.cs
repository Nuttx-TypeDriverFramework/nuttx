using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public enum I2cPullUp : byte
{
    External = 0,
    InternalWeak = 1
}

public interface II2cBus : IDeviceNode
{
    uint SpeedHz { get; }
    uint MaxSessions { get; }
    bool AutoRecover { get; }
    ResourceKey ClaimSlaveAddress(ushort addr, SourceRef owner);
    void ValidateSlave(ushort addr, uint maxHz, SourceRef owner, ValidationContext ctx);
    void ValidateSlaveRange(ushort baseAddr, uint addrCount, uint maxHz, SourceRef owner, ValidationContext ctx);
}

public interface II2cDeviceNode : IDeviceNode
{
    uint RequiredI2cSessions => 1u;
}

public sealed class I2cFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const uint DefaultMaxSessions = 8u;
    public const uint MaxSupportedSessions = 16u;
    public const ushort Min7BitAddress = 0x08;
    public const ushort Max7BitAddress = 0x77;
    public const uint StandardModeMaxHz = 100_000u;
    public const uint FastModeMaxHz = 400_000u;
    public const uint FastModePlusMaxHz = 1_000_000u;

    private const string I2cPublicHeader = "<nuttx/typed/i2c.h>";
    private const string I2cBackendHeader = "<nuttx/typed/backend/i2c.h>";
    private const string I2cStorageHeader = "<nuttx/typed/backend/i2c_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_i2c_family_config_t", I2cBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("speed_hz", new CInt(FastModeMaxHz, CIntKind.U32)),
            new CField("max_sessions", new CInt(DefaultMaxSessions, CIntKind.U32)),
            new CField("auto_recover", new CBool(true)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "i2c",
        ConfigSymbol: "OS_I2C",
        DeviceType: new CType("os_i2c_bus", I2cStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: I2cPublicHeader,
        StorageHeader: I2cStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static I2cFamily Package { get; } = new();

    private I2cFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_I2C";

    public bool IsSessionParked => true;

    public string? ResetFunction => "os_i2c_family_reset";

    public int TeardownOrder => 22;

    public string? DescribeDevice(IDeviceNode node) =>
        node is I2cBusNodeBase i2c
            ? string.Create(CultureInfo.InvariantCulture, $"{i2c.SpeedHz / 1_000.0:0.##} kHz, {i2c.Transport}")
            : null;

    public static bool IsValid7BitAddress(ushort addr) =>
        addr is >= Min7BitAddress and <= Max7BitAddress;

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode transport = TransportMode.Irq,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsI2cFamily(driver.Family))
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
            if (IsI2cFamily(d.Family))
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
            if (IsI2cFamily(sup.Driver.Family))
                checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsI2cFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"I2C Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown I2C capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} I2C bus device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsI2cFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_i2c_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public void ValidateBoard(IPlatform platform, ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(platform);
        ArgumentNullException.ThrowIfNull(ctx);

        foreach (var device in platform.Devices)
        {
            if (device is not II2cBus bus)
                continue;

            ulong totalSessions = 0UL;
            foreach (var candidate in platform.Devices)
            {
                if (candidate is II2cDeviceNode slave && ReferenceEquals(slave.Parent, bus))
                {
                    totalSessions += slave.RequiredI2cSessions;
                }
            }

            if (bus.MaxSessions > 0u && totalSessions > bus.MaxSessions)
            {
                ctx.Error(bus.Source, "OSCFG_CONFIG_MISSING",
                    $"I2C bus '{bus.Name}' MaxSessions ({bus.MaxSessions}) is insufficient for attached I2C slave devices requiring {totalSessions} session(s). Increase MaxSessions to at least {totalSessions} (max {MaxSupportedSessions}).");
            }
        }
    }

    public static bool IsI2cFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "i2c", StringComparison.OrdinalIgnoreCase);
}

public abstract record I2cBusNodeBase : DeviceNode, II2cBus, IBindableDeviceNode, IDmaTransportNode
{
    protected I2cBusNodeBase(
        string name,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember, source)
    {
    }

    public override FamilyRef Family => I2cFamily.Ref;

    public uint SpeedHz { get; init; } = I2cFamily.StandardModeMaxHz;
    public abstract TransportMode Transport { get; }
    public uint MaxSessions { get; init; } = I2cFamily.DefaultMaxSessions;
    public bool AutoRecover { get; init; } = true;
    public bool UsesDmaTransport => Transport == TransportMode.Dma;

    public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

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

    public override CValue FamilyConfig => new CStruct(
        I2cFamily.Ref.FamilyConfigType,
        [
            new CField("speed_hz", new CInt(SpeedHz, CIntKind.U32)),
            new CField("max_sessions", new CInt(MaxSessions, CIntKind.U32)),
            new CField("auto_recover", new CBool(AutoRecover)),
            new CField("dma", DmaCaps.ToCStruct())
        ]);

    public ResourceKey ClaimSlaveAddress(ushort addr, SourceRef owner)
    {
        ArgumentNullException.ThrowIfNull(owner);
        return new ResourceKey("i2c-addr", $"{Name}:0x{addr:X2}");
    }

    public void ValidateSlave(ushort addr, uint maxHz, SourceRef owner, ValidationContext ctx) =>
        ValidateSlaveRange(addr, 1u, maxHz, owner, ctx);

    public void ValidateSlaveRange(ushort baseAddr, uint addrCount, uint maxHz, SourceRef owner, ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(owner);
        ArgumentNullException.ThrowIfNull(ctx);

        if (addrCount == 0u)
        {
            ctx.Error(owner, "OSCFG_VALUE_RANGE",
                $"I2C slave address range count on bus '{Name}' must be >= 1.");
            return;
        }

        for (uint offset = 0u; offset < addrCount; offset++)
        {
            uint candidate = baseAddr + offset;
            if (candidate > ushort.MaxValue || !I2cFamily.IsValid7BitAddress((ushort)candidate))
            {
                ctx.Error(owner, "OSCFG_VALUE_RANGE",
                    $"I2C slave address 0x{candidate:X2} on bus '{Name}' is reserved or out of valid 7-bit range 0x{I2cFamily.Min7BitAddress:X2}..0x{I2cFamily.Max7BitAddress:X2}.");
            }
            else
            {
                ushort addr = (ushort)candidate;
                ctx.Claim(
                    ClaimSlaveAddress(addr, owner),
                    owner,
                    ownerLabel: $"I2C slave 0x{addr:X2} on '{Name}'",
                    conflictCategory: "OSCFG_RESOURCE_CONFLICT");
            }
        }

        if (maxHz == 0u || maxHz < SpeedHz)
        {
            ctx.Error(owner, "OSCFG_CLOCK_CONFLICT",
                $"I2C slave on bus '{Name}' supports maxHz={maxHz} Hz, which is below bus nominal SpeedHz={SpeedHz} Hz.");
        }
    }

    public override void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);
        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (SpeedHz == 0u || SpeedHz > I2cFamily.FastModePlusMaxHz)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"I2C bus '{Name}' SpeedHz ({SpeedHz} Hz) must be within 1..{I2cFamily.FastModePlusMaxHz} Hz.");
        }

        if (MaxSessions is 0u or > I2cFamily.MaxSupportedSessions)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"I2C bus '{Name}' MaxSessions ({MaxSessions}) must be within 1..{I2cFamily.MaxSupportedSessions}.");
        }

        if (!Enum.IsDefined(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"I2C bus '{Name}' transport ({Transport}) is not a valid TransportMode value.");
            return;
        }

        if (!Driver.SupportsTransport(Transport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"I2C bus '{Name}' requests TransportMode.{Transport}, which is not supported by driver '{Driver.Symbol}' (Supports{Transport}=false).");
        }

        if (Transport == TransportMode.Dma)
        {
            if (TxDmaMasterId is null || RxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"I2C bus '{Name}' uses TransportMode.Dma and requires both TX and RX DMA master IDs.");
            }
            else
            {
                string devLabel = $"I2C bus '{Name}'";
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "TX", Driver, MemoryWindows, TxDmaMasterId.Value, TxDmaAlignBytes);
                FamilyDmaValidation.ValidateDirectionMaster(ctx, Source, devLabel, "RX", Driver, MemoryWindows, RxDmaMasterId.Value, RxDmaAlignBytes);
            }
        }
        else if (TxDmaMasterId is not null || RxDmaMasterId is not null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"I2C bus '{Name}' uses TransportMode.{Transport} and must not bind DMA master IDs.");
        }
    }
}
