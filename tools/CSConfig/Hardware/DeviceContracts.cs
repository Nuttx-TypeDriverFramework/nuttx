namespace CSConfig.Hardware;

public sealed record FamilyRef(
    string Name,
    string ConfigSymbol,
    CType DeviceType,
    CType FamilyConfigType,
    string PublicHeader,
    string StorageHeader,
    CValue? ConfigSchema = null);

public enum TransportMode
{
    Poll = 0,
    Irq = 1,
    Dma = 2
}

public sealed record DriverRef(
    string Symbol,
    string Compatible,
    string Header,
    string ConfigSymbol,
    FamilyRef Family,
    CValue? ConfigSchema = null,
    ulong SupportedMasterMask = 0UL,
    bool SupportsPoll = true,
    bool SupportsIrq = true,
    bool SupportsDma = true,
    CType? PrivStateType = null)
{
    public CType ConfigType => new($"{Symbol}_config_t", Header);

    public bool SupportsTransport(TransportMode mode) => mode switch
    {
        TransportMode.Poll => SupportsPoll,
        TransportMode.Irq => SupportsIrq,
        TransportMode.Dma => SupportsDma,
        _ => false
    };
}

public enum ResourceKind
{
    Clock,
    Pin,
    Irq,
    Dma
}

public interface IPin
{
    string Name { get; }
}

public interface IProviderNode
{
    string Symbol { get; }
    string Header { get; }
    ResourceKind Kind { get; }
    CType ConfigType => new($"{Symbol}_config_t", Header);
    CValue? ConfigSchema => null;
}

public sealed record ResourceKey(string Domain, string Key);
public sealed record ResourceUse(IProviderNode Provider, CValue Config, IReadOnlyList<ResourceKey> Claims);
public sealed record StorageRequest(string Name, uint Bytes, uint Align, string? MemoryDomain = null);
public sealed record SourceRef(string File, string Member);

public enum InitLevel
{
    SocCore = 10,
    SocInfra = 20,
    Bus = 30,
    External = 40,
    Filesystem = 50,
    Service = 60
}

public interface IDeviceNode
{
    string Name { get; }
    IDeviceNode? Parent { get; }
    FamilyRef Family { get; }
    DriverRef Driver { get; }
    SourceRef Source { get; }
    InitLevel Level { get; }
    IEnumerable<ResourceUse> Resources { get; }
    CValue HwConfig { get; }
    CValue FamilyConfig { get; }
    IEnumerable<StorageRequest> Storage { get; }
    bool SupportsAlias => Family is not null &&
        !string.Equals(Family.Name, "none", StringComparison.OrdinalIgnoreCase);
    void Validate(ValidationContext ctx);
}

public interface IValidatedStorageNode
{
    bool IsStorageValidated(StorageRequest request);
}
