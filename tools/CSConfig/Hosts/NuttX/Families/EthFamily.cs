using System.Globalization;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IEthMacNode : IDeviceNode
{
    bool Rmii { get; }
    ushort Mtu { get; }
    byte TxDescCount { get; }
    byte RxDescCount { get; }
    string NetifPrefix { get; }
    string? MacAddress { get; }
}

public sealed class EthFamily : IFamilyPackage
{
    public const string DevicesBudgetKey = "devices";

    public const byte MinDescCount = 2;
    public const byte MaxDescCount = 16;
    public const byte DefaultTxDescCount = 4;
    public const byte DefaultRxDescCount = 8;

    public const ushort MinMtu = 68;
    public const ushort MaxMtu = 1500;
    public const ushort DefaultMtu = 1500;
    public const uint MacBytesLength = 6u;
    public const uint MaxNetifPrefixLength = 7u;

    private const string EthPublicHeader = "<nuttx/typed/eth.h>";
    private const string EthBackendHeader = "<nuttx/typed/backend/eth.h>";
    private const string EthStorageHeader = "<nuttx/typed/backend/eth_storage.h>";

    private static readonly CType FamilyConfigStructType =
        new("os_eth_family_config_t", EthBackendHeader);

    private static readonly CValue FamilyConfigSchemaPrototype = new CStruct(
        FamilyConfigStructType,
        [
            new CField("netif_prefix", new CStr("eth")),
            new CField("mac", new CBytes([0x02, 0x00, 0x00, 0x00, 0x00, 0x01], MaxBytes: MacBytesLength)),
            new CField("has_mac", new CBool(false)),
            new CField("rmii", new CBool(true)),
            new CField("mtu", new CInt(DefaultMtu, CIntKind.U16)),
            new CField("tx_desc_count", new CInt(DefaultTxDescCount, CIntKind.U8)),
            new CField("rx_desc_count", new CInt(DefaultRxDescCount, CIntKind.U8))
        ]);

    public static FamilyRef Ref { get; } = new(
        Name: "eth",
        ConfigSymbol: "OS_ETH",
        DeviceType: new CType("os_eth_dev", EthStorageHeader),
        FamilyConfigType: FamilyConfigStructType,
        PublicHeader: EthPublicHeader,
        StorageHeader: EthStorageHeader,
        ConfigSchema: FamilyConfigSchemaPrototype);

    public static EthFamily Package { get; } = new();

    private EthFamily() { }

    public FamilyRef Family => Ref;

    public string CFamilyEnumMacro => "OS_FAMILY_ETH";

    public string? FingerprintCapTag => "eth_cap";

    public string? ResetFunction => "os_eth_family_reset";

    public int TeardownOrder => 26;

    public string? DescribeDevice(IDeviceNode node)
    {
        if (node is not IEthMacNode eth)
            return null;

        string phyMode = eth.Rmii ? "RMII" : "MII";
        string macInfo = string.IsNullOrWhiteSpace(eth.MacAddress) ? "MAC=UID-LAA" : $"MAC={eth.MacAddress}";
        return string.Create(
            CultureInfo.InvariantCulture,
            $"{phyMode}, prefix '{eth.NetifPrefix}', {macInfo}, MTU {eth.Mtu}, RX={eth.RxDescCount}/TX={eth.TxDescCount}");
    }

    public static DriverSupport Support(
        DriverRef driver,
        uint maxDevices = 1,
        IReadOnlyList<string>? extraConfigSymbols = null,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "")
    {
        ArgumentNullException.ThrowIfNull(driver);
        if (!IsEthFamily(driver.Family))
        {
            throw new ArgumentException(
                $"Driver '{driver.Symbol}' belongs to family '{driver.Family.Name}', expected '{Ref.Name}'.",
                nameof(driver));
        }

        if (maxDevices == 0u)
        {
            throw new ArgumentOutOfRangeException(
                nameof(maxDevices),
                maxDevices,
                "OSCFG_CONFIG_MISSING: ETH DriverSupport maxDevices must be greater than 0.");
        }

        return new DriverSupport(
            driver,
            maxDevices,
            new Dictionary<string, uint>(StringComparer.Ordinal) { [DevicesBudgetKey] = maxDevices },
            extraConfigSymbols ?? ["OS_DMA"],
            new SourceRef(file, member),
            driver.SupportsDma ? [TransportMode.Dma] : null);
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
        uint count = 0u;
        foreach (var d in devices)
        {
            if (IsEthFamily(d.Family))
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
            if (!IsEthFamily(sup.Driver.Family))
                continue;

            var supSrc = sup.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.AlsoSupport");
            if (sup.MaxDevices == 0u)
            {
                ctx.Error(supSrc, "OSCFG_CONFIG_MISSING",
                    $"ETH Firmware.AlsoSupport MaxDevices for driver '{sup.Driver.Symbol}' must be greater than 0.");
            }
            checked { minDevices += sup.MaxDevices; }
        }

        uint finalDevices = minDevices;
        foreach (var cap in explicitCapacities)
        {
            if (!IsEthFamily(cap.Family) || cap.Limits is null)
                continue;

            var src = cap.Source ?? defaultCapacitySource ?? new SourceRef("board.cs", "Firmware.Capacity");
            foreach (var (key, value) in cap.Limits)
            {
                if (key == DevicesBudgetKey)
                {
                    if (value < minDevices)
                    {
                        ctx.Error(src, "OSCFG_CONFIG_MISSING",
                            $"ETH Firmware.Capacity devices ({value}) cannot be less than main board + AlsoSupport requirement ({minDevices}).");
                    }
                    else
                    {
                        finalDevices = Math.Max(finalDevices, value);
                    }
                }
                else
                {
                    ctx.Error(src, "OSCFG_CONFIG_MISSING",
                        $"Unknown ETH capacity budget key '{key}'. Expected '{DevicesBudgetKey}'.");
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
                $"Board uses {used} ETH device(s), exceeding firmware capacity ({max}).");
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

        var devType = devices.FirstOrDefault(d => IsEthFamily(d.Family))?.Family.DeviceType ?? Ref.DeviceType;
        return
        [
            new FamilyStoragePool(
                Symbol: "g_os_eth_devs",
                ElementType: devType,
                Count: maxDevices,
                IsDevicePool: true,
                FamilyName: Ref.Name,
                CFamilyEnumMacro: CFamilyEnumMacro)
        ];
    }

    public static bool IsEthFamily(FamilyRef? f) =>
        f is not null && string.Equals(f.Name, "eth", StringComparison.OrdinalIgnoreCase);

    public static bool TryParseUnicastMac(string macText, out byte[] bytes, out string error)
    {
        bytes = [];
        error = string.Empty;

        if (string.IsNullOrWhiteSpace(macText))
        {
            error = "MAC address string must not be empty or whitespace.";
            return false;
        }

        string trimmed = macText.Trim();
        char sep = trimmed.Contains(':') ? ':' : '-';
        string[] parts = trimmed.Split(sep);
        if (parts.Length != 6)
        {
            error = $"MAC address '{macText}' must contain 6 hex octets separated by ':' or '-'.";
            return false;
        }

        var parsed = new byte[6];
        bool allZero = true;
        bool allFf = true;
        for (int i = 0; i < 6; i++)
        {
            if (parts[i].Length != 2 ||
                !byte.TryParse(parts[i], NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out byte b))
            {
                error = $"MAC address '{macText}' has invalid hex octet '{parts[i]}' at index {i}.";
                return false;
            }

            parsed[i] = b;
            if (b != 0x00) allZero = false;
            if (b != 0xFF) allFf = false;
        }

        if (allZero || allFf)
        {
            error = $"MAC address '{macText}' must not be all-zeros or broadcast.";
            return false;
        }

        if ((parsed[0] & 0x01) != 0)
        {
            error = $"MAC address '{macText}' must be a unicast address (bit 0 of first octet must be 0).";
            return false;
        }

        bytes = parsed;
        return true;
    }
}

public abstract class EthMacNodeBase : IEthMacNode, IDmaTransportNode
{
    protected EthMacNodeBase(
        string name,
        bool rmii = true,
        ushort mtu = EthFamily.DefaultMtu,
        byte txDescCount = EthFamily.DefaultTxDescCount,
        byte rxDescCount = EthFamily.DefaultRxDescCount,
        string? macAddress = null,
        string netifPrefix = "eth",
        SourceRef? source = null,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
    {
        Name = name;
        Rmii = rmii;
        Mtu = mtu;
        TxDescCount = txDescCount;
        RxDescCount = rxDescCount;
        MacAddress = macAddress;
        NetifPrefix = netifPrefix ?? string.Empty;
        Source = source ?? new SourceRef(
            string.IsNullOrWhiteSpace(callerFile) ? "board.cs" : callerFile,
            string.IsNullOrWhiteSpace(callerMember) ? name : callerMember);
    }

    public string Name { get; }
    public virtual IDeviceNode? Parent => null;
    public FamilyRef Family => EthFamily.Ref;
    public abstract DriverRef Driver { get; }
    public SourceRef Source { get; }
    public virtual InitLevel Level => InitLevel.Bus;
    public abstract IEnumerable<ResourceUse> Resources { get; }
    public abstract CValue HwConfig { get; }
    public virtual IEnumerable<StorageRequest> Storage => [];

    public bool Rmii { get; }
    public ushort Mtu { get; }
    public byte TxDescCount { get; }
    public byte RxDescCount { get; }
    public string NetifPrefix { get; }
    public string? MacAddress { get; }

    public virtual bool UsesDmaTransport => true;

    public CValue FamilyConfig
    {
        get
        {
            bool hasMac = false;
            byte[] macBytes = [];
            if (MacAddress is not null && EthFamily.TryParseUnicastMac(MacAddress, out byte[] parsed, out _))
            {
                hasMac = true;
                macBytes = parsed;
            }

            return new CStruct(
                EthFamily.Ref.FamilyConfigType,
                [
                    new CField("netif_prefix", new CStr(NetifPrefix)),
                    new CField("mac", new CBytes(macBytes, MaxBytes: EthFamily.MacBytesLength)),
                    new CField("has_mac", new CBool(hasMac)),
                    new CField("rmii", new CBool(Rmii)),
                    new CField("mtu", new CInt(Mtu, CIntKind.U16)),
                    new CField("tx_desc_count", new CInt(TxDescCount, CIntKind.U8)),
                    new CField("rx_desc_count", new CInt(RxDescCount, CIntKind.U8))
                ]);
        }
    }

    public virtual void Validate(ValidationContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        FamilyDmaValidation.ValidateStandaloneDeviceName(ctx, Source, Name);

        if (string.IsNullOrEmpty(NetifPrefix) || NetifPrefix.Length > EthFamily.MaxNetifPrefixLength ||
            !NetifPrefix.All(static c => c is (>= 'A' and <= 'Z') or (>= 'a' and <= 'z')))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ETH '{Name}' netifPrefix '{NetifPrefix}' must be 1..{EthFamily.MaxNetifPrefixLength} ASCII letters ([A-Za-z]).");
        }

        if (Mtu < EthFamily.MinMtu || Mtu > EthFamily.MaxMtu)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ETH '{Name}' mtu ({Mtu}) must be within [{EthFamily.MinMtu}, {EthFamily.MaxMtu}].");
        }

        if (TxDescCount < EthFamily.MinDescCount || TxDescCount > EthFamily.MaxDescCount)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ETH '{Name}' txDescCount ({TxDescCount}) must be within [{EthFamily.MinDescCount}, {EthFamily.MaxDescCount}].");
        }

        if (RxDescCount < EthFamily.MinDescCount || RxDescCount > EthFamily.MaxDescCount)
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ETH '{Name}' rxDescCount ({RxDescCount}) must be within [{EthFamily.MinDescCount}, {EthFamily.MaxDescCount}].");
        }

        if (MacAddress is not null && !EthFamily.TryParseUnicastMac(MacAddress, out _, out string macErr))
        {
            ctx.Error(Source, "OSCFG_VALUE_RANGE",
                $"ETH '{Name}' {macErr}");
        }
    }
}
