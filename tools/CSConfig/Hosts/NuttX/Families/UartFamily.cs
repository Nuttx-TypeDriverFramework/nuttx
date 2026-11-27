using System.Runtime.CompilerServices;
using System.Text;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public sealed record FamilyStoragePool(
    string Symbol,
    CType ElementType,
    uint Count,
    uint Align = 0,
    string? MemoryDomain = null,
    string? Section = null);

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
    Delimited = 1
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
    uint RingBytes,
    uint MaxPacketBytes = 0,
    uint Packets = 0,
    UartRxDelimiter Delimiter = UartRxDelimiter.None,
    bool Overflowed = false);

public static class UartRx
{
    public static UartRxMode Raw(uint ringBytes) =>
        new(UartRxKind.Raw, ringBytes);

    public static UartRxMode Delimited(
        uint maxPacket,
        uint packets = 4,
        UartRxDelimiter delimiter = UartRxDelimiter.Lf,
        uint? ringBytes = null)
    {
        bool overflowed = false;
        uint resolvedRing;
        if (ringBytes is uint explicitRing)
        {
            resolvedRing = explicitRing;
        }
        else
        {
            ulong product = (ulong)maxPacket * packets;
            if (product > uint.MaxValue)
            {
                overflowed = true;
                resolvedRing = uint.MaxValue;
            }
            else
            {
                resolvedRing = (uint)product;
            }
        }

        return new(UartRxKind.Delimited, resolvedRing, maxPacket, packets, delimiter, overflowed);
    }
}

public sealed class UartFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";
    public const string RxBytesBudgetKey = "rxBytes";

    private static readonly CType U8Type = new("uint8_t", "<stdint.h>");
    private static readonly CType LineStructType = new("os_uart_line", "<nuttx/typed/uart.h>");
    private static readonly CType FamilyConfigStructType = new("os_uart_family_config_t", "<nuttx/typed/backend/uart.h>");
    private static readonly StorageRequest PrototypeRxRing = new("uart_rx_ring_proto", 128, 32);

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
            new CField("rx_ring", new CRefStorage(PrototypeRxRing)),
            new CField("rx_ring_bytes", new CInt(128, CIntKind.U32)),
            new CField("rx_mode", new CInt(0, CIntKind.U32)),
            new CField("delimiter", new CInt(0, CIntKind.U32)),
            new CField("max_packet_bytes", new CInt(0, CIntKind.U32)),
            new CField("use_dma", new CBool(false))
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
        uint rxBytes = 0,
        bool useDma = false,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (driver.Family != Ref)
            throw new ArgumentException($"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.", nameof(driver));

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [RxBytesBudgetKey] = rxBytes },
            useDma ? ["OS_DMA"] : null,
            new SourceRef(file, member));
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
        if (rxBytes is uint rx)
            limits[RxBytesBudgetKey] = rx;
        if (limits.Count == 0)
            throw new ArgumentException("At least one UART capacity limit (devices or rxBytes) must be specified.");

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

            checked
            {
                count++;
                if (device is UartNodeBase uartNode)
                {
                    rxBytes += uartNode.RxMode.RingBytes;
                }
                else
                {
                    foreach (var storage in device.Storage)
                        rxBytes += storage.Bytes;
                }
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

            checked
            {
                minDevices += support.MaxDevices;
                if (support.Budgets != null && support.Budgets.TryGetValue(RxBytesBudgetKey, out uint supRxBytes))
                    minRxBytes += supRxBytes;
            }
        }

        uint finalDevices = minDevices;
        uint finalRxBytes = minRxBytes;

        foreach (var cap in explicitCapacities)
        {
            if (cap.Family != Ref || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                switch (key)
                {
                    case DevicesBudgetKey:
                        if (value < minDevices)
                        {
                            ctx.Error(src, "OSCFG_CONFIG_MISSING",
                                $"UART Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                        }
                        else
                        {
                            finalDevices = Math.Max(finalDevices, value);
                        }
                        break;

                    case RxBytesBudgetKey:
                        if (value < minRxBytes)
                        {
                            ctx.Error(src, "OSCFG_CONFIG_MISSING",
                                $"UART Firmware.Capacity rxBytes ({value}) cannot be less than main board + AlsoSupport requirement ({minRxBytes}).");
                        }
                        else
                        {
                            finalRxBytes = Math.Max(finalRxBytes, value);
                        }
                        break;

                    default:
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"Unknown UART capacity budget key '{key}'. Expected '{DevicesBudgetKey}' or '{RxBytesBudgetKey}'.");
                        break;
                }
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

        var usage = AggregateUsage(boardDevices);
        uint usedDevices = usage[DevicesBudgetKey];
        uint usedRxBytes = usage[RxBytesBudgetKey];
        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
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
                $"Board requires {usedRxBytes} UART RX ring bytes, exceeding firmware capacity ({maxRxBytes}).");
            ok = false;
        }

        return ok;
    }

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices) =>
        BuildStoragePools(firmwareCapacity, devices, headroomMemoryDomain: null);

    public IReadOnlyList<FamilyStoragePool> BuildStoragePools(
        IReadOnlyDictionary<string, uint> firmwareCapacity,
        IEnumerable<IDeviceNode> devices,
        string? headroomMemoryDomain)
    {
        ArgumentNullException.ThrowIfNull(firmwareCapacity);
        ArgumentNullException.ThrowIfNull(devices);

        var pools = new List<FamilyStoragePool>();
        var usedSymbols = new HashSet<string>(StringComparer.Ordinal);
        var usedSections = new HashSet<string>(StringComparer.Ordinal);

        uint maxDevices = firmwareCapacity.GetValueOrDefault(DevicesBudgetKey, 0u);
        uint maxRxBytes = firmwareCapacity.GetValueOrDefault(RxBytesBudgetKey, 0u);

        if (maxDevices > 0)
        {
            usedSymbols.Add("g_os_uart_devs");
            pools.Add(new FamilyStoragePool("g_os_uart_devs", Ref.DeviceType, maxDevices));
        }

        var domainBuckets = new List<(string? Domain, uint Bytes, uint MaxAlign)>();
        var domainIndex = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase);
        int nullDomainIndex = -1;
        uint totalAssignedRxBytes = 0;
        uint overallMaxAlign = 32u;
        string? effectiveHeadroomDomain = string.IsNullOrWhiteSpace(headroomMemoryDomain)
            ? null
            : headroomMemoryDomain.Trim();

        foreach (var device in devices)
        {
            if (device.Family != Ref)
                continue;

            string? domain = null;
            bool hasStorage = false;
            ulong storageSum = 0;
            uint deviceMaxAlign = 32u;

            foreach (var storage in device.Storage)
            {
                if (!hasStorage)
                {
                    domain = string.IsNullOrWhiteSpace(storage.MemoryDomain)
                        ? null
                        : storage.MemoryDomain.Trim();
                    hasStorage = true;
                }

                storageSum = checked(storageSum + storage.Bytes);
                if (storage.Align > deviceMaxAlign)
                    deviceMaxAlign = storage.Align;
            }

            domain ??= effectiveHeadroomDomain;

            if (deviceMaxAlign > overallMaxAlign)
                overallMaxAlign = deviceMaxAlign;

            uint bytes = device is UartNodeBase uartNode
                ? uartNode.RxMode.RingBytes
                : checked((uint)storageSum);

            if (bytes == 0)
                continue;

            totalAssignedRxBytes = checked(totalAssignedRxBytes + bytes);
            if (domain is null)
            {
                if (nullDomainIndex < 0)
                {
                    nullDomainIndex = domainBuckets.Count;
                    domainBuckets.Add((null, bytes, deviceMaxAlign));
                }
                else
                {
                    var existing = domainBuckets[nullDomainIndex];
                    domainBuckets[nullDomainIndex] = (
                        null,
                        checked(existing.Bytes + bytes),
                        Math.Max(existing.MaxAlign, deviceMaxAlign));
                }
            }
            else
            {
                if (!domainIndex.TryGetValue(domain, out int idx))
                {
                    idx = domainBuckets.Count;
                    domainIndex[domain] = idx;
                    domainBuckets.Add((domain, bytes, deviceMaxAlign));
                }
                else
                {
                    var existing = domainBuckets[idx];
                    domainBuckets[idx] = (
                        existing.Domain,
                        checked(existing.Bytes + bytes),
                        Math.Max(existing.MaxAlign, deviceMaxAlign));
                }
            }
        }

        foreach (var (domain, bytes, maxAlign) in domainBuckets)
        {
            if (bytes == 0)
                continue;

            if (domain is null)
            {
                string symbol = AllocateUniqueName("g_os_uart_rx_pool", usedSymbols);
                pools.Add(new FamilyStoragePool(
                    Symbol: symbol,
                    ElementType: U8Type,
                    Count: bytes,
                    Align: maxAlign));
            }
            else
            {
                string sanitized = SanitizeIdentifier(domain);
                (string symbol, string section) = AllocateUniqueSymbolAndSection(
                    $"g_os_uart_rx_pool_{sanitized}",
                    $".bss.dma_nc_{sanitized}",
                    usedSymbols,
                    usedSections);
                pools.Add(new FamilyStoragePool(
                    Symbol: symbol,
                    ElementType: U8Type,
                    Count: bytes,
                    Align: maxAlign,
                    MemoryDomain: domain,
                    Section: section));
            }
        }

        if (maxRxBytes > totalAssignedRxBytes)
        {
            uint headroom = maxRxBytes - totalAssignedRxBytes;
            uint headroomAlign = Math.Max(32u, overallMaxAlign);
            string headroomSymbol = AllocateUniqueName("g_os_uart_rx_headroom", usedSymbols);

            if (string.IsNullOrWhiteSpace(headroomMemoryDomain))
            {
                pools.Add(new FamilyStoragePool(
                    Symbol: headroomSymbol,
                    ElementType: U8Type,
                    Count: headroom,
                    Align: headroomAlign));
            }
            else
            {
                string trimmedDomain = headroomMemoryDomain.Trim();
                string sanitizedDomain = SanitizeIdentifier(trimmedDomain);
                string headroomSection = AllocateUniqueName($".bss.dma_nc_{sanitizedDomain}", usedSections);
                pools.Add(new FamilyStoragePool(
                    Symbol: headroomSymbol,
                    ElementType: U8Type,
                    Count: headroom,
                    Align: headroomAlign,
                    MemoryDomain: trimmedDomain,
                    Section: headroomSection));
            }
        }

        return pools;
    }

    private static string AllocateUniqueName(string baseName, HashSet<string> used)
    {
        if (used.Add(baseName))
            return baseName;

        for (uint n = 2; ; n++)
        {
            string candidate = $"{baseName}_{n}";
            if (used.Add(candidate))
                return candidate;
        }
    }

    private static (string Symbol, string Section) AllocateUniqueSymbolAndSection(
        string baseSymbol,
        string baseSection,
        HashSet<string> usedSymbols,
        HashSet<string> usedSections)
    {
        if (!usedSymbols.Contains(baseSymbol) && !usedSections.Contains(baseSection))
        {
            usedSymbols.Add(baseSymbol);
            usedSections.Add(baseSection);
            return (baseSymbol, baseSection);
        }

        for (uint n = 2; ; n++)
        {
            string symbolCandidate = $"{baseSymbol}_{n}";
            string sectionCandidate = $"{baseSection}_{n}";
            if (!usedSymbols.Contains(symbolCandidate) && !usedSections.Contains(sectionCandidate))
            {
                usedSymbols.Add(symbolCandidate);
                usedSections.Add(sectionCandidate);
                return (symbolCandidate, sectionCandidate);
            }
        }
    }

    private static string SanitizeIdentifier(string value)
    {
        var sb = new StringBuilder(value.Length);
        foreach (char c in value)
        {
            if (char.IsAsciiLetterOrDigit(c) || c == '_')
                sb.Append(char.ToLowerInvariant(c));
            else
                sb.Append('_');
        }
        return sb.Length > 0 ? sb.ToString() : "default";
    }
}

public abstract class UartNodeBase : IDeviceNode
{
    private static readonly CType LineStructType = new("os_uart_line", "<nuttx/typed/uart.h>");
    private StorageRequest? rxRingStorage;

    protected UartNodeBase(
        string name,
        UartLineConfig line,
        UartRxMode rxMode,
        bool useDma = false,
        string? rxMemoryDomain = null,
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        ArgumentNullException.ThrowIfNull(line);
        ArgumentNullException.ThrowIfNull(rxMode);

        Name = name;
        Line = line;
        RxMode = rxMode;
        UseDma = useDma;
        RxMemoryDomain = rxMemoryDomain;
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

    public UartLineConfig Line { get; }
    public UartRxMode RxMode { get; }
    public bool UseDma { get; }
    public string? RxMemoryDomain { get; }

    protected virtual IChip? Chip => null;
    protected virtual IReadOnlyList<MemoryWindow> MemoryWindows => Chip?.MemoryWindows ?? [];
    protected virtual uint? RxDmaMasterId => null;
    protected virtual uint CacheLineBytes => ResolveDefaultCacheLineBytes(MemoryWindows);

    protected StorageRequest RxRingStorage =>
        rxRingStorage ??= new StorageRequest(
            $"{Name}_rx_ring",
            RxMode.RingBytes,
            Align: Math.Max(32u, CacheLineBytes),
            MemoryDomain: string.IsNullOrWhiteSpace(RxMemoryDomain) ? null : RxMemoryDomain.Trim());

    public IEnumerable<StorageRequest> Storage => [RxRingStorage];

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
            new CField("rx_ring", new CRefStorage(RxRingStorage)),
            new CField("rx_ring_bytes", new CInt(RxMode.RingBytes, CIntKind.U32)),
            new CField("rx_mode", MapRxKind(RxMode.Kind)),
            new CField("delimiter", MapDelimiter(RxMode.Delimiter)),
            new CField("max_packet_bytes", new CInt(RxMode.MaxPacketBytes, CIntKind.U32)),
            new CField("use_dma", new CBool(UseDma))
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

        bool validDataBits = Line.DataBits is 7 or 8;
        if (!validDataBits)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' data_bits ({Line.DataBits}) must be 7 or 8.");
        }

        bool validParity = Enum.IsDefined(Line.Parity);
        if (!validParity)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' parity ({Line.Parity}) is not a valid UartParity value.");
        }

        bool validStopHalfBits = Line.StopHalfBits is 2 or 3 or 4;
        if (!validStopHalfBits)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' stop_half_bits ({Line.StopHalfBits}) must be 2, 3, or 4.");
        }

        if (RxMode.RingBytes == 0)
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' RX ring buffer size must be greater than 0.");
        }
        else if (Line.Baudrate > 0 && validDataBits && validParity && validStopHalfBits)
        {
            ulong frameHalfBits = 2UL * (1UL + Line.DataBits + (Line.Parity != UartParity.None ? 1UL : 0UL)) + Line.StopHalfBits;
            ulong denom = 50UL * frameHalfBits;
            ulong minRingBytes = ((ulong)Line.Baudrate + denom - 1UL) / denom;
            if (RxMode.RingBytes < minRingBytes)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' RX ring buffer ({RxMode.RingBytes} bytes) must hold at least 10 ms of data at {Line.Baudrate} bps (minimum {minRingBytes} bytes).");
            }
        }

        if (!Enum.IsDefined(RxMode.Kind))
        {
            ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                $"UART '{Name}' RX mode kind ({RxMode.Kind}) is invalid.");
        }
        else if (RxMode.Kind == UartRxKind.Delimited)
        {
            if (!Enum.IsDefined(RxMode.Delimiter) || RxMode.Delimiter == UartRxDelimiter.None)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' delimited RX mode requires a non-None delimiter.");
            }
            if (RxMode.Overflowed)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' delimited RX ring buffer size ({RxMode.MaxPacketBytes} * {RxMode.Packets}) overflows uint32.");
            }
            if (RxMode.Packets == 0)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' delimited RX packets ({RxMode.Packets}) must be greater than 0.");
            }
            if (RxMode.MaxPacketBytes == 0 || RxMode.MaxPacketBytes > RxMode.RingBytes)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' delimited maxPacket ({RxMode.MaxPacketBytes}) must satisfy 0 < maxPacket <= ringBytes ({RxMode.RingBytes}).");
            }
        }
        else
        {
            if (RxMode.Overflowed)
            {
                ctx.Error(Source, "OSCFG_CONFIG_MISSING",
                    $"UART '{Name}' raw RX mode size overflowed uint32.");
            }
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

        if (UseDma)
        {
            uint cacheLine = CacheLineBytes;
            if (cacheLine == 0 || RxMode.RingBytes % cacheLine != 0)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' DMA RX ring buffer ({RxMode.RingBytes} bytes) must be an exact multiple of cache line size ({cacheLine} bytes).");
            }

            uint? masterId = RxDmaMasterId;
            if (masterId is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' uses DMA for RX, but no RX DMA master ID is bound.");
            }

            if (string.IsNullOrWhiteSpace(RxMemoryDomain))
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' uses DMA for RX, but RxMemoryDomain is not specified.");
            }
            else
            {
                var window = FindMemoryWindow(MemoryWindows, RxMemoryDomain);
                if (window is null)
                {
                    ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                        $"UART '{Name}' RxMemoryDomain '{RxMemoryDomain}' was not found in chip MemoryWindows.");
                }
                else
                {
                    if ((window.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                    {
                        ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                            $"UART '{Name}' RxMemoryDomain '{RxMemoryDomain}' must support read and write access (Access={window.Access}).");
                    }
                    if (masterId is uint mid && (mid >= 64u || (window.MasterMask & (1UL << (int)mid)) == 0UL))
                    {
                        ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                            $"UART '{Name}' RX DMA master ID {mid} cannot reach RxMemoryDomain '{RxMemoryDomain}' (MasterMask=0x{window.MasterMask:X}).");
                    }
                    if (RxMode.RingBytes > window.Size)
                    {
                        ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                            $"UART '{Name}' RX ring buffer ({RxMode.RingBytes} bytes) exceeds RxMemoryDomain '{RxMemoryDomain}' window size ({window.Size} bytes).");
                    }
                }
            }
        }
        else if (!string.IsNullOrWhiteSpace(RxMemoryDomain))
        {
            var window = FindMemoryWindow(MemoryWindows, RxMemoryDomain);
            if (window is null)
            {
                ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                    $"UART '{Name}' RxMemoryDomain '{RxMemoryDomain}' was not found in chip MemoryWindows.");
            }
            else
            {
                if ((window.Access & MemoryAccess.ReadWrite) != MemoryAccess.ReadWrite)
                {
                    ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                        $"UART '{Name}' RxMemoryDomain '{RxMemoryDomain}' must support read and write access (Access={window.Access}).");
                }
                if (RxMode.RingBytes > window.Size)
                {
                    ctx.Error(Source, "OSCFG_DMA_DOMAIN",
                        $"UART '{Name}' RX ring buffer ({RxMode.RingBytes} bytes) exceeds RxMemoryDomain '{RxMemoryDomain}' window size ({window.Size} bytes).");
                }
            }
        }
    }

    private static MemoryWindow? FindMemoryWindow(IReadOnlyList<MemoryWindow> windows, string domain)
    {
        string trimmed = domain.Trim();
        for (int i = 0; i < windows.Count; i++)
        {
            if (string.Equals(windows[i].Name.Trim(), trimmed, StringComparison.OrdinalIgnoreCase))
                return windows[i];
        }
        return null;
    }

    private static uint ResolveDefaultCacheLineBytes(IReadOnlyList<MemoryWindow> windows)
    {
        uint max = 0;
        for (int i = 0; i < windows.Count; i++)
        {
            if (windows[i].CacheLineBytes > max)
                max = windows[i].CacheLineBytes;
        }
        return max > 0 ? max : 32u;
    }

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

    private static CIdent MapParity(UartParity parity) => parity switch
    {
        UartParity.None => new CIdent("OS_UART_PARITY_NONE", "<nuttx/typed/uart.h>", 0, CIntKind.U32),
        UartParity.Even => new CIdent("OS_UART_PARITY_EVEN", "<nuttx/typed/uart.h>", 1, CIntKind.U32),
        UartParity.Odd => new CIdent("OS_UART_PARITY_ODD", "<nuttx/typed/uart.h>", 2, CIntKind.U32),
        _ => new CIdent("OS_UART_PARITY_NONE", "<nuttx/typed/uart.h>", 0, CIntKind.U32)
    };

    private static CIdent MapRxKind(UartRxKind kind) => kind switch
    {
        UartRxKind.Raw => new CIdent("OS_UART_RX_RAW", "<nuttx/typed/backend/uart.h>", 0, CIntKind.U32),
        UartRxKind.Delimited => new CIdent("OS_UART_RX_DELIMITED", "<nuttx/typed/backend/uart.h>", 1, CIntKind.U32),
        _ => new CIdent("OS_UART_RX_RAW", "<nuttx/typed/backend/uart.h>", 0, CIntKind.U32)
    };

    private static CIdent MapDelimiter(UartRxDelimiter delimiter) => delimiter switch
    {
        UartRxDelimiter.None => new CIdent("OS_UART_DELIMITER_NONE", "<nuttx/typed/backend/uart.h>", 0, CIntKind.U32),
        UartRxDelimiter.Cr => new CIdent("OS_UART_DELIMITER_CR", "<nuttx/typed/backend/uart.h>", 1, CIntKind.U32),
        UartRxDelimiter.Lf => new CIdent("OS_UART_DELIMITER_LF", "<nuttx/typed/backend/uart.h>", 2, CIntKind.U32),
        UartRxDelimiter.CrLf => new CIdent("OS_UART_DELIMITER_CRLF", "<nuttx/typed/backend/uart.h>", 3, CIntKind.U32),
        _ => new CIdent("OS_UART_DELIMITER_NONE", "<nuttx/typed/backend/uart.h>", 0, CIntKind.U32)
    };
}
