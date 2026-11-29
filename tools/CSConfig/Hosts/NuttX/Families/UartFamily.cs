using System.Numerics;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public sealed record FamilyStoragePool(
    string Symbol,
    CType ElementType,
    uint Count,
    uint Align = 0,
    string? MemoryDomain = null);

public sealed record FamilyDmaCaps(
    TransportMode TxMode = TransportMode.Irq,
    byte TxMasterId = 0,
    ushort TxAlignBytes = 1,
    uint TxMaxStepBytes = 0,
    TransportMode RxMode = TransportMode.Irq,
    byte RxMasterId = 0,
    ushort RxAlignBytes = 1,
    uint RxMaxStepBytes = 0)
{
    public static readonly CType CStructType = new("os_family_dma_caps", "<nuttx/typed/dma.h>");

    public static readonly CStruct SchemaPrototype = new(
        CStructType,
        [
            new CField("tx_mode", MapTransportMode(TransportMode.Irq)),
            new CField("tx_master_id", new CInt(0, CIntKind.U8)),
            new CField("tx_align_bytes", new CInt(1, CIntKind.U16)),
            new CField("tx_max_step_bytes", new CInt(0, CIntKind.U32)),
            new CField("rx_mode", MapTransportMode(TransportMode.Irq)),
            new CField("rx_master_id", new CInt(0, CIntKind.U8)),
            new CField("rx_align_bytes", new CInt(1, CIntKind.U16)),
            new CField("rx_max_step_bytes", new CInt(0, CIntKind.U32))
        ]);

    public CStruct ToCStruct() => new(
        CStructType,
        [
            new CField("tx_mode", MapTransportMode(TxMode)),
            new CField("tx_master_id", new CInt(TxMasterId, CIntKind.U8)),
            new CField("tx_align_bytes", new CInt(TxAlignBytes > 0 ? TxAlignBytes : 1u, CIntKind.U16)),
            new CField("tx_max_step_bytes", new CInt(TxMaxStepBytes, CIntKind.U32)),
            new CField("rx_mode", MapTransportMode(RxMode)),
            new CField("rx_master_id", new CInt(RxMasterId, CIntKind.U8)),
            new CField("rx_align_bytes", new CInt(RxAlignBytes > 0 ? RxAlignBytes : 1u, CIntKind.U16)),
            new CField("rx_max_step_bytes", new CInt(RxMaxStepBytes, CIntKind.U32))
        ]);

    public static CIdent MapTransportMode(TransportMode mode) => mode switch
    {
        TransportMode.Poll => new CIdent("OS_TRANSPORT_POLL", "<nuttx/typed/dma.h>", 0UL, CIntKind.U8),
        TransportMode.Dma => new CIdent("OS_TRANSPORT_DMA", "<nuttx/typed/dma.h>", 2UL, CIntKind.U8),
        _ => new CIdent("OS_TRANSPORT_IRQ", "<nuttx/typed/dma.h>", 1UL, CIntKind.U8)
    };
}

public interface IFamilyPackage
{
    FamilyRef Family { get; }

    IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices);

    IReadOnlyDictionary<string, uint> MergeCapacity(
        IEnumerable<IDeviceNode> mainDevices,
        IEnumerable<DriverSupport> alsoSupport,
        IEnumerable<FamilyCapacity> explicitCapacities,
        ValidationContext ctx,
        SourceRef? defaultCapacitySource = null);

    bool CheckSubset(
        IEnumerable<IDeviceNode> boardDevices,
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        ValidationContext ctx,
        SourceRef boardSource);

    IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices);
}

public enum UartParity
{
    None = 0,
    Even = 1,
    Odd = 2
}

public sealed record UartLineConfig(
    uint Baudrate,
    byte DataBits = 8,
    UartParity Parity = UartParity.None,
    byte StopHalfBits = 2);

public enum UartRxKind
{
    Raw = 0,
    Delimited = 1,
    Disabled = 2
}

public enum UartRxDelimiter
{
    None = 0,
    Cr = 1,
    Lf = 2,
    CrLf = 3
}

public sealed record UartRxMode(
    UartRxKind Kind,
    uint MaxPacketBytes = 0,
    UartRxDelimiter Delimiter = UartRxDelimiter.None,
    uint RingBytes = UartRx.DefaultRingBytes,
    bool HasExplicitRingBytes = false);

public static class UartRx
{
    public const uint DefaultRingBytes = 512u;
    public const uint CacheLineBytes = 32u;

    public static UartRxMode Disabled { get; } =
        new(UartRxKind.Disabled, MaxPacketBytes: 0, Delimiter: UartRxDelimiter.None, RingBytes: 0u, HasExplicitRingBytes: true);

    public static UartRxMode Raw(uint? ringBytes = null) =>
        new(
            UartRxKind.Raw,
            MaxPacketBytes: 0,
            Delimiter: UartRxDelimiter.None,
            RingBytes: ringBytes ?? DefaultRingBytes,
            HasExplicitRingBytes: ringBytes.HasValue);

    public static UartRxMode Delimited(
        uint maxPacket,
        UartRxDelimiter delimiter = UartRxDelimiter.Lf,
        uint? ringBytes = null)
    {
        uint resolvedRing = ringBytes ?? (maxPacket > 0u
            ? Math.Max(DefaultRingBytes, AlignUp(maxPacket, CacheLineBytes))
            : DefaultRingBytes);
        return new(
            UartRxKind.Delimited,
            MaxPacketBytes: maxPacket,
            Delimiter: delimiter,
            RingBytes: resolvedRing,
            HasExplicitRingBytes: ringBytes.HasValue);
    }

    private static uint AlignUp(uint value, uint align) =>
        checked(((value + align - 1u) / align) * align);
}

public sealed class UartFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string RxBytesBudgetKey = "rxBytes";

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType LineStructType = new("os_uart_line", "<nuttx/typed/uart.h>");
    private static readonly CType FamilyConfigStructType = new("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>");

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("initial_line", new CStruct(LineStructType,
            [
                new CField("baudrate", new CInt(115200, CIntKind.U32)),
                new CField("data_bits", new CInt(8, CIntKind.U8)),
                new CField("parity", new CInt(0, CIntKind.U32)),
                new CField("stop_half_bits", new CInt(2, CIntKind.U8))
            ])),
            new CField("rx_ring", new CRefStorage(new StorageRequest("proto_uart_rx", UartRx.DefaultRingBytes, UartRx.CacheLineBytes))),
            new CField("rx_ring_bytes", new CInt(UartRx.DefaultRingBytes, CIntKind.U32)),
            new CField("rx_mode", new CInt(0, CIntKind.U32)),
            new CField("delimiter", new CInt(0, CIntKind.U32)),
            new CField("max_packet_bytes", new CInt(0, CIntKind.U32)),
            new CField("dma", FamilyDmaCaps.SchemaPrototype)
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "uart",
        ConfigSymbol: "OS_UART",
        DeviceType: new CType("os_uart_dev", "<nuttx/typed/backend/uart_storage.h>"),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: "<nuttx/typed/uart.h>",
        StorageHeader: "<nuttx/typed/backend/uart_storage.h>",
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static UartFamily Package { get; } = new();

    private UartFamily() { }

    public FamilyRef Family => Ref;

    public static UartLineConfig Line(
        uint baudrate,
        UartParity parity = UartParity.None,
        byte dataBits = 8,
        byte stopHalfBits = 2) =>
        new(baudrate, dataBits, parity, stopHalfBits);

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        TransportMode txTransport = TransportMode.Irq,
        TransportMode rxTransport = TransportMode.Irq,
        uint? rxBytes = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (driver.Family != Ref)
            throw new ArgumentException($"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.", nameof(driver));

        uint effectiveRxBytes = rxBytes ?? (rxTransport == TransportMode.Poll ? 0u : checked(maxDevices * UartRx.DefaultRingBytes));
        bool usesDma = txTransport == TransportMode.Dma || rxTransport == TransportMode.Dma;
        TransportMode[] requested = txTransport == rxTransport ? [txTransport] : [txTransport, rxTransport];
        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [RxBytesBudgetKey] = effectiveRxBytes },
            usesDma ? ["OS_DMA"] : null,
            new SourceRef(file, member),
            requested);
    }

    public static FamilyCapacity Max(
        uint? devices = null,
        uint? rxBytes = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        var limits = new Dictionary<string, uint>(StringComparer.Ordinal);
        if (devices is uint d)
            limits[DevicesBudgetKey] = d;
        if (rxBytes is uint r)
            limits[RxBytesBudgetKey] = r;
        return new FamilyCapacity(Ref, limits, new SourceRef(file, member));
    }

    public IReadOnlyDictionary<string, uint> AggregateUsage(IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(devices);
        uint count = 0;
        uint rxBytes = 0;

        foreach (var device in devices)
        {
            if (device.Family != Ref)
                continue;

            checked { count++; }
            foreach (var st in device.Storage)
            {
                if (string.IsNullOrWhiteSpace(st.MemoryDomain))
                    checked { rxBytes += st.Bytes; }
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = count,
            [RxBytesBudgetKey] = rxBytes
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

        var mainUsage = AggregateUsage(mainDevices);
        uint minDevices = mainUsage[DevicesBudgetKey];
        uint minRxBytes = mainUsage[RxBytesBudgetKey];

        foreach (var support in alsoSupport)
        {
            if (support.Driver.Family != Ref)
                continue;

            checked { minDevices += support.MaxDevices; }
            uint supRx = support.Budgets is not null && support.Budgets.TryGetValue(RxBytesBudgetKey, out uint b)
                ? b
                : checked(support.MaxDevices * UartRx.DefaultRingBytes);
            if (supRx > 0u && (supRx % UartRx.CacheLineBytes) != 0u)
            {
                var supSrc = support.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
                ctx.Error(supSrc, "OSCFG_DMA_DOMAIN",
                    $"UART Firmware.AlsoSupport rxBytes ({supRx}) must be 0 or a multiple of {UartRx.CacheLineBytes}-byte cache line.");
            }
            checked { minRxBytes += supRx; }
        }

        uint finalDevices = minDevices;
        uint finalRxBytes = minRxBytes;
        bool hasExplicitRxBytes = false;

        foreach (var cap in explicitCapacities)
        {
            if (cap.Family != Ref || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"UART Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else if (key == RxBytesBudgetKey)
                {
                    hasExplicitRxBytes = true;
                    if (value > 0u && (value % UartRx.CacheLineBytes) != 0u)
                    {
                        ctx.Error(src, "OSCFG_DMA_DOMAIN",
                            $"UART Firmware.Capacity rxBytes ({value}) must be 0 or a multiple of {UartRx.CacheLineBytes}-byte cache line.");
                    }
                    else if (value < minRxBytes)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"UART Firmware.Capacity rxBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minRxBytes}).");
                    }
                    else
                    {
                        finalRxBytes = Math.Max(finalRxBytes, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown UART capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{RxBytesBudgetKey}'.");
                }
            }
        }

        if (!hasExplicitRxBytes && finalDevices > minDevices)
        {
            checked
            {
                finalRxBytes += (finalDevices - minDevices) * UartRx.DefaultRingBytes;
            }
        }

        return new Dictionary<string, uint>(StringComparer.Ordinal)
        {
            [DevicesBudgetKey] = finalDevices,
            [RxBytesBudgetKey] = finalRxBytes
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

        var used = AggregateUsage(boardDevices);
        uint usedDevices = used[DevicesBudgetKey];
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint usedRxBytes = used[RxBytesBudgetKey];
        uint maxRxBytes = firmwareCapacity.GetValueOrDefault(RxBytesBudgetKey, 0u);
        bool ok = true;

        if (usedDevices > maxDevices)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedDevices} UART device(s), exceeding firmware capacity ({maxDevices}).");
            ok = false;
        }

        if (usedRxBytes > maxRxBytes)
        {
            ctx.Error(boardSource, "OSCFG_CONFIG_MISSING",
                $"Board uses {usedRxBytes} UART RX ring byte(s), exceeding firmware capacity ({maxRxBytes}).");
            ok = false;
        }

        return ok;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var pools = new List<FamilyStoragePool>();
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        if (maxDevices > 0u)
        {
            pools.Add(new FamilyStoragePool("g_os_uart_devs", Ref.DeviceType, maxDevices));
        }

        uint maxRxBytes = firmwareCapacity.GetValueOrDefault(RxBytesBudgetKey, 0u);
        if (maxRxBytes > 0u)
        {
            pools.Add(new FamilyStoragePool(
                Symbol: "g_os_uart_rx_pool",
                ElementType: U8Type,
                Count: maxRxBytes,
                Align: 64u,
                MemoryDomain: null));
        }

        uint extraPoolIdx = 0u;
        foreach (var device in devices)
        {
            if (device.Family != Ref)
                continue;

            foreach (var storage in device.Storage)
            {
                if (storage.Bytes == 0u || string.IsNullOrWhiteSpace(storage.MemoryDomain))
                    continue;

                extraPoolIdx++;
                string sym = extraPoolIdx == 1u ? "g_os_uart_storage" : $"g_os_uart_storage_{extraPoolIdx}";
                pools.Add(new FamilyStoragePool(
                    Symbol: sym,
                    ElementType: U8Type,
                    Count: storage.Bytes,
                    Align: Math.Max(UartRx.CacheLineBytes, storage.Align),
                    MemoryDomain: storage.MemoryDomain.Trim()));
            }
        }

        return pools;
    }
}

public abstract class UartNodeBase : IDeviceNode
{
    private static readonly CType LineStructType = new("os_uart_line", "<nuttx/typed/uart.h>");
    private StorageRequest? rxRingStorage;

    protected UartNodeBase(
        string name,
        UartLineConfig line,
        UartRxMode? rxMode = null,
        TransportMode txTransport = TransportMode.Irq,
        TransportMode rxTransport = TransportMode.Irq,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(line);

        Name = name;
        Line = line;
        RxMode = rxMode ?? UartRx.Raw();
        TxTransport = txTransport;
        RxTransport = rxTransport;
        Source = source ?? new SourceRef(callerFile, callerMember);
    }

    public string Name { get; }
    public virtual IDeviceNode? Parent => null;
    public FamilyRef Family => UartFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage =>
        RxRingStorage is { } s ? [s] : [];

    public UartLineConfig Line { get; }
    public UartRxMode RxMode { get; }
    public TransportMode TxTransport { get; }
    public TransportMode RxTransport { get; }
    public bool IsRxEnabled => RxMode.Kind != UartRxKind.Disabled;
    public uint EffectiveRxRingBytes => (!IsRxEnabled || RxTransport == TransportMode.Poll) ? 0u : RxMode.RingBytes;

    protected virtual IChip? Chip => null;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    protected virtual string? RxRingMemoryDomain => null;
    protected virtual uint? TxDmaMasterId => null;
    protected virtual uint? RxDmaMasterId => null;
    protected virtual ushort TxDmaAlignBytes => 1;
    protected virtual ushort RxDmaAlignBytes => 1;
    protected virtual uint TxDmaMaxStepBytes => 0;
    protected virtual uint RxDmaMaxStepBytes => 0;

    private StorageRequest? RxRingStorage =>
        EffectiveRxRingBytes > 0u
            ? (rxRingStorage ??= new StorageRequest($"{Name}_rx_ring", EffectiveRxRingBytes, UartRx.CacheLineBytes, RxRingMemoryDomain))
            : null;

    public FamilyDmaCaps DmaCaps
    {
        get
        {
            TransportMode effectiveRxMode = IsRxEnabled ? RxTransport : TransportMode.Poll;
            bool useTxDma = TxTransport == TransportMode.Dma && TxDmaMasterId is < 64u;
            bool useRxDma = effectiveRxMode == TransportMode.Dma && EffectiveRxRingBytes > 0u && RxDmaMasterId is < 64u;
            return new FamilyDmaCaps(
                TxMode: TxTransport,
                TxMasterId: (byte)(useTxDma ? TxDmaMasterId!.Value : 0u),
                TxAlignBytes: TxDmaAlignBytes,
                TxMaxStepBytes: useTxDma ? TxDmaMaxStepBytes : 0u,
                RxMode: effectiveRxMode,
                RxMasterId: (byte)(useRxDma ? RxDmaMasterId!.Value : 0u),
                RxAlignBytes: RxDmaAlignBytes,
                RxMaxStepBytes: useRxDma ? RxDmaMaxStepBytes : 0u);
        }
    }

    public CValue FamilyConfig => new CStruct(
        UartFamily.Ref.FamilyConfigType,
        [
            new CField("initial_line", new CStruct(LineStructType,
            [
                new CField("baudrate", new CInt(Line.Baudrate, CIntKind.U32)),
                new CField("data_bits", new CInt(Line.DataBits, CIntKind.U8)),
                new CField("parity", MapParity(Line.Parity)),
                new CField("stop_half_bits", new CInt(Line.StopHalfBits, CIntKind.U8))
            ])),
            new CField("rx_ring", RxRingStorage is { } s ? new CRefStorage(s) : CNull.Value),
            new CField("rx_ring_bytes", new CInt(EffectiveRxRingBytes, CIntKind.U32)),
            new CField("rx_mode", MapRxKind(RxMode.Kind)),
            new CField("delimiter", MapDelimiter(RxMode.Delimiter)),
            new CField("max_packet_bytes", new CInt(RxMode.MaxPacketBytes, CIntKind.U32)),
            new CField("dma", DmaCaps.ToCStruct())
        ]);

    public virtual void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        if (!IsValidCIdentifier(Name))
        {
            ctx.Error(Source, "OSCFG_TOPOLOGY",
                $"UART device name '{Name}' must be a valid C identifier fragment.");
        }

        if (Line.Baudrate == 0)
        {
            ctx.Error(Source, "OSCFG_CLOCK_CONFLICT",
                $"UART '{Name}' baudrate must be greater than 0.");
        }

        if (Line.DataBits is not (7 or 8))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' data_bits ({Line.DataBits}) must be 7 or 8.");
        }

        if (!Enum.IsDefined(Line.Parity))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' parity ({Line.Parity}) is not a valid UartParity value.");
        }

        if (Line.StopHalfBits is not (2 or 3 or 4))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' stop_half_bits ({Line.StopHalfBits}) must be 2, 3, or 4.");
        }

        if (!Enum.IsDefined(TxTransport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' TX transport ({TxTransport}) is not a valid TransportMode value.");
        }
        else if (!Driver.SupportsTransport(TxTransport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' TX requests TransportMode.{TxTransport}, which is not supported by driver '{Driver.Symbol}' (Supports{TxTransport}=false).");
        }

        if (!Enum.IsDefined(RxTransport))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' RX transport ({RxTransport}) is not a valid TransportMode value.");
        }

        if (!Enum.IsDefined(RxMode.Kind))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' RX mode kind ({RxMode.Kind}) is invalid.");
        }
        else if (RxMode.Kind == UartRxKind.Disabled)
        {
            if (RxMode.RingBytes != 0u || RxMode.MaxPacketBytes != 0u || RxMode.Delimiter != UartRxDelimiter.None)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' disabled RX mode (TX-only) must have RingBytes=0, MaxPacketBytes=0, and Delimiter=None.");
            }
            if (RxTransport == TransportMode.Dma || RxDmaMasterId is not null)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' has RX disabled (UartRx.Disabled) and must not request RX DMA or bind an RX DMA channel.");
            }
        }
        else
        {
            if (Enum.IsDefined(RxTransport) && !Driver.SupportsTransport(RxTransport))
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' RX requests TransportMode.{RxTransport}, which is not supported by driver '{Driver.Symbol}' (Supports{RxTransport}=false).");
            }

            if (RxTransport == TransportMode.Poll)
            {
                if (RxMode.HasExplicitRingBytes && RxMode.RingBytes > 0u)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' uses TransportMode.Poll RX which has no background RX ring; omit ringBytes or pass ringBytes: 0.");
                }
            }
            else
            {
                if (RxMode.RingBytes == 0u)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' RX with TransportMode.{RxTransport} requires RingBytes > 0; use UartRx.Disabled for TX-only or TransportMode.Poll for ringless polling RX.");
                }
                else if (RxMode.RingBytes < UartRx.CacheLineBytes || (RxMode.RingBytes % UartRx.CacheLineBytes) != 0u)
                {
                    ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                        $"UART '{Name}' RX ring size ({RxMode.RingBytes} bytes) must be a multiple of {UartRx.CacheLineBytes}-byte cache line.");
                }
            }

            if (RxMode.Kind == UartRxKind.Delimited)
            {
                if (!Enum.IsDefined(RxMode.Delimiter) || RxMode.Delimiter == UartRxDelimiter.None)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' delimited RX mode requires a non-None delimiter.");
                }
                if (RxMode.MaxPacketBytes == 0)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' delimited maxPacket ({RxMode.MaxPacketBytes}) must be greater than 0.");
                }
                else if (EffectiveRxRingBytes > 0u && RxMode.MaxPacketBytes > EffectiveRxRingBytes)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' delimited maxPacket ({RxMode.MaxPacketBytes}) cannot exceed RX ring size ({EffectiveRxRingBytes}).");
                }
            }
            else
            {
                if (RxMode.Delimiter != UartRxDelimiter.None)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' raw RX mode must use UartRxDelimiter.None.");
                }
                if (RxMode.MaxPacketBytes != 0)
                {
                    ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                        $"UART '{Name}' raw RX mode must have MaxPacketBytes == 0 (got {RxMode.MaxPacketBytes}).");
                }
            }

            if (RxTransport == TransportMode.Dma)
            {
                if (RxDmaMasterId is null)
                {
                    ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                        $"UART '{Name}' RX uses TransportMode.Dma, but no RX DMA master ID is bound.");
                }
                else
                {
                    uint rxMid = RxDmaMasterId.Value;
                    ValidateDirectionMaster(ctx, "RX", rxMid, RxDmaAlignBytes);
                    if (EffectiveRxRingBytes > 0u && rxMid < 64u)
                        ValidateRxRingReachability(ctx, rxMid);
                }
            }
            else if (RxDmaMasterId is not null)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' RX uses TransportMode.{RxTransport} and must not bind an RX DMA channel.");
            }
        }

        if (TxTransport == TransportMode.Dma)
        {
            if (TxDmaMasterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' TX uses TransportMode.Dma, but no TX DMA master ID is bound.");
            }
            else
            {
                ValidateDirectionMaster(ctx, "TX", TxDmaMasterId.Value, TxDmaAlignBytes);
            }
        }
        else if (TxDmaMasterId is not null)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' TX uses TransportMode.{TxTransport} and must not bind a TX DMA channel.");
        }
    }

    private void ValidateRxRingReachability(ValidationContext ctx, uint rxMasterId)
    {
        var windows = MemoryWindows;
        if (windows.Count == 0)
            return;

        ulong bit = 1UL << (int)rxMasterId;
        if (!string.IsNullOrWhiteSpace(RxRingMemoryDomain))
        {
            string domain = RxRingMemoryDomain.Trim();
            var win = windows.FirstOrDefault(w => string.Equals(w.Name.Trim(), domain, StringComparison.OrdinalIgnoreCase));
            if (win is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' RX ring memory domain '{domain}' was not found in chip/board memory windows.");
            }
            else if ((win.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite || (win.MasterMask & bit) == 0UL)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' RX DMA master ID {rxMasterId} cannot reach RX ring memory domain '{win.Name}'.");
            }
            return;
        }

        if (Chip?.Identity.TryGetValue("ram_base", out string? ramBaseText) == true &&
            EmitterHelpers.TryParseUInt64(ramBaseText, out ulong ramBase))
        {
            var ramWin = windows.FirstOrDefault(w =>
                ramBase >= w.CpuBase && w.Size > 0UL && (ramBase - w.CpuBase) < w.Size);
            if (ramWin is not null && (ramWin.MasterMask & bit) == 0UL)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' RX DMA master ID {rxMasterId} cannot reach default RAM window '{ramWin.Name}' (0x{ramWin.CpuBase:x8}).");
            }
        }
    }

    private void ValidateDirectionMaster(ValidationContext ctx, string dirLabel, uint masterId, ushort alignBytes)
    {
        if (alignBytes == 0 || !BitOperations.IsPow2((uint)alignBytes))
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"UART '{Name}' {dirLabel} DMA alignment ({alignBytes}) must be a non-zero power of two.");
        }

        if (masterId >= 64u)
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"UART '{Name}' {dirLabel} DMA master ID ({masterId}) must be in range 0..63.");
            return;
        }

        ulong bit = 1UL << (int)masterId;
        if (Driver.SupportedMasterMask != 0UL && (Driver.SupportedMasterMask & bit) == 0UL)
        {
            ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                $"UART '{Name}' {dirLabel} DMA master ID {masterId} is not supported by driver '{Driver.Symbol}' (SupportedMasterMask=0x{Driver.SupportedMasterMask:X}).");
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
                    $"UART '{Name}' {dirLabel} DMA master ID {masterId} cannot reach any read-write memory window on chip.");
            }
        }
    }

    private static CIdent MapParity(UartParity parity) => parity switch
    {
        UartParity.Even => new CIdent("OS_UART_PARITY_EVEN", "<nuttx/typed/uart.h>", 1UL, CIntKind.U32),
        UartParity.Odd => new CIdent("OS_UART_PARITY_ODD", "<nuttx/typed/uart.h>", 2UL, CIntKind.U32),
        _ => new CIdent("OS_UART_PARITY_NONE", "<nuttx/typed/uart.h>", 0UL, CIntKind.U32)
    };

    private static CIdent MapRxKind(UartRxKind kind) => kind switch
    {
        UartRxKind.Delimited => new CIdent("OS_UART_RX_DELIMITED", "<nuttx/typed/backend/uart.h>", 1UL, CIntKind.U32),
        UartRxKind.Disabled => new CIdent("OS_UART_RX_DISABLED", "<nuttx/typed/backend/uart.h>", 2UL, CIntKind.U32),
        _ => new CIdent("OS_UART_RX_RAW", "<nuttx/typed/backend/uart.h>", 0UL, CIntKind.U32)
    };

    private static CIdent MapDelimiter(UartRxDelimiter delimiter) => delimiter switch
    {
        UartRxDelimiter.Cr => new CIdent("OS_UART_DELIMITER_CR", "<nuttx/typed/backend/uart.h>", 1UL, CIntKind.U32),
        UartRxDelimiter.Lf => new CIdent("OS_UART_DELIMITER_LF", "<nuttx/typed/backend/uart.h>", 2UL, CIntKind.U32),
        UartRxDelimiter.CrLf => new CIdent("OS_UART_DELIMITER_CRLF", "<nuttx/typed/backend/uart.h>", 3UL, CIntKind.U32),
        _ => new CIdent("OS_UART_DELIMITER_NONE", "<nuttx/typed/backend/uart.h>", 0UL, CIntKind.U32)
    };

    private static bool IsValidCIdentifier(string? name)
    {
        if (string.IsNullOrEmpty(name))
            return false;
        if (!(char.IsAsciiLetter(name[0]) || name[0] == '_'))
            return false;
        for (int i = 1; i < name.Length; i++)
        {
            if (!(char.IsAsciiLetterOrDigit(name[i]) || name[i] == '_'))
                return false;
        }
        return true;
    }
}
