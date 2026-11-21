// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.
#nullable enable
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using Nuttx.PlatformConfig.Schema;
namespace Nuttx.PlatformConfig;

public readonly record struct InterfaceId(ulong High, ulong Low);
internal static class GeneratedInterfaceCatalog
{
    internal static bool TryGet(uint familyId, out InterfaceId id)
    {
        switch (familyId)
        {
            case 1u: id = new(0x6E757474782E7479UL, 0x7065640000000001UL); return true;
            case 2u: id = new(0x6E757474782E7479UL, 0x7065640000000002UL); return true;
            case 3u: id = new(0x6E757474782E7479UL, 0x7065640000000003UL); return true;
            case 4u: id = new(0x6E757474782E7479UL, 0x7065640000000004UL); return true;
            case 5u: id = new(0x6E757474782E7479UL, 0x7065640000000005UL); return true;
            case 6u: id = new(0x6E757474782E7479UL, 0x7065640000000006UL); return true;
            case 7u: id = new(0x6E757474782E7479UL, 0x7065640000000007UL); return true;
            case 8u: id = new(0x6E757474782E7479UL, 0x7065640000000008UL); return true;
            case 9u: id = new(0x6E757474782E7479UL, 0x7065640000000009UL); return true;
            case 10u: id = new(0x6E757474782E7479UL, 0x706564000000000AUL); return true;
            case 11u: id = new(0x6E757474782E7479UL, 0x706564000000000BUL); return true;
            case 12u: id = new(0x6E757474782E7479UL, 0x706564000000000CUL); return true;
            case 13u: id = new(0x6E757474782E7479UL, 0x706564000000000DUL); return true;
            case 14u: id = new(0x6E757474782E7479UL, 0x706564000000000EUL); return true;
            case 15u: id = new(0x6E757474782E7479UL, 0x706564000000000FUL); return true;
            case 16u: id = new(0x6E757474782E7479UL, 0x7065640000000010UL); return true;
            case 17u: id = new(0x6E757474782E7479UL, 0x7065640000000011UL); return true;
            case 18u: id = new(0x6E757474782E7479UL, 0x7065640000000012UL); return true;
            case 19u: id = new(0x6E757474782E7479UL, 0x7065640000000013UL); return true;
            case 20u: id = new(0x6E757474782E7479UL, 0x7065640000000014UL); return true;
            case 21u: id = new(0x6E757474782E7479UL, 0x7065640000000015UL); return true;
            case 22u: id = new(0x6E757474782E7479UL, 0x7065640000000016UL); return true;
            case 23u: id = new(0x6E757474782E7479UL, 0x7065640000000017UL); return true;
            case 24u: id = new(0x6E757474782E7479UL, 0x7065640000000018UL); return true;
            case 25u: id = new(0x6E757474782E7479UL, 0x7065640000000019UL); return true;
            case 26u: id = new(0x6E757474782E7479UL, 0x706564000000001AUL); return true;
            case 27u: id = new(0x6E757474782E7479UL, 0x706564000000001BUL); return true;
            default: id = default; return false;
        }
    }
}
public sealed record ValidatorOwner(string ModuleTarget, string Symbol);
public enum ClaimPhase : uint { SESSION = 1, RX_PRODUCER = 2, TX_REQUEST = 3, PROVIDER_ACTIVE = 4 }
public enum ClaimUse : uint { RUN = 1u, RETENTION = 2u }
public enum ClaimConstraintSource : uint { FRAME_TARGET = 1, DMA_SELECTED_POLICY = 2 }
public sealed class ClaimRoleToken
{
    internal ClaimRoleToken(string name, uint bindingId, ushort schemaMajor,
        ushort schemaMinor, uint wireRole, uint resourceKind,
        ClaimPhase phase, ClaimUse use, ClaimConstraintSource constraintSource)
    { Name = name; BindingId = bindingId; SchemaMajor = schemaMajor;
      SchemaMinor = schemaMinor; WireRole = wireRole; ResourceKind = resourceKind;
      Phase = phase; Use = use; ConstraintSource = constraintSource; }
    public string Name { get; }
    public uint BindingId { get; }
    public ushort SchemaMajor { get; }
    public ushort SchemaMinor { get; }
    public uint WireRole { get; }
    public uint ResourceKind { get; }
    public ClaimPhase Phase { get; }
    public ClaimUse Use { get; }
    public ClaimConstraintSource ConstraintSource { get; }
}
public static class ClaimRoles
{
    public static ClaimRoleToken SPI_CONTROLLER_CLOCK { get; } = new("SPI_CONTROLLER_CLOCK", 65538u, 1, 0, 1u, 1u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken SPI_CONTROLLER_ACTIVE_PINS { get; } = new("SPI_CONTROLLER_ACTIVE_PINS", 65538u, 1, 0, 2u, 4u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_CONTROLLER_CLOCK { get; } = new("UART_CONTROLLER_CLOCK", 65540u, 1, 0, 1u, 1u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_CONTROLLER_RESET { get; } = new("UART_CONTROLLER_RESET", 65540u, 1, 0, 2u, 2u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_ACTIVE_PINS { get; } = new("UART_ACTIVE_PINS", 65540u, 1, 0, 3u, 4u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_CONTROLLER_IRQ { get; } = new("UART_CONTROLLER_IRQ", 65540u, 1, 0, 4u, 5u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_CONTROLLER_POWER { get; } = new("UART_CONTROLLER_POWER", 65540u, 1, 0, 5u, 3u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken UART_RX_DMA { get; } = new("UART_RX_DMA", 65540u, 1, 0, 6u, 6u, ClaimPhase.RX_PRODUCER, ClaimUse.RUN, ClaimConstraintSource.DMA_SELECTED_POLICY);
    public static ClaimRoleToken UART_TX_DMA { get; } = new("UART_TX_DMA", 65540u, 1, 0, 7u, 6u, ClaimPhase.TX_REQUEST, ClaimUse.RUN, ClaimConstraintSource.DMA_SELECTED_POLICY);
    public static ClaimRoleToken UART_CONTROLLER_REGULATOR { get; } = new("UART_CONTROLLER_REGULATOR", 65540u, 1, 0, 8u, 9u, ClaimPhase.SESSION, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken FMC_CLOCK { get; } = new("FMC_CLOCK", 65550u, 1, 0, 1u, 1u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken FMC_INIT_RESET { get; } = new("FMC_INIT_RESET", 65550u, 1, 0, 2u, 2u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken FMC_ACTIVE_PINS { get; } = new("FMC_ACTIVE_PINS", 65550u, 1, 0, 3u, 4u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken FMC_POWER { get; } = new("FMC_POWER", 65550u, 1, 0, 4u, 3u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
    public static ClaimRoleToken SPI_TARGET_CS { get; } = new("SPI_TARGET_CS", 268435969u, 1, 0, 1u, 4u, ClaimPhase.PROVIDER_ACTIVE, ClaimUse.RUN, ClaimConstraintSource.FRAME_TARGET);
}
internal static class GeneratedClaimRoleCatalog
{
    private static readonly IReadOnlyList<ClaimRoleToken> Roles =
        Array.AsReadOnly(new ClaimRoleToken[] {
            ClaimRoles.SPI_CONTROLLER_CLOCK,
            ClaimRoles.SPI_CONTROLLER_ACTIVE_PINS,
            ClaimRoles.UART_CONTROLLER_CLOCK,
            ClaimRoles.UART_CONTROLLER_RESET,
            ClaimRoles.UART_ACTIVE_PINS,
            ClaimRoles.UART_CONTROLLER_IRQ,
            ClaimRoles.UART_CONTROLLER_POWER,
            ClaimRoles.UART_RX_DMA,
            ClaimRoles.UART_TX_DMA,
            ClaimRoles.UART_CONTROLLER_REGULATOR,
            ClaimRoles.FMC_CLOCK,
            ClaimRoles.FMC_INIT_RESET,
            ClaimRoles.FMC_ACTIVE_PINS,
            ClaimRoles.FMC_POWER,
            ClaimRoles.SPI_TARGET_CS,
        });
    internal static IReadOnlyList<ClaimRoleToken> ForBinding(uint bindingId) =>
        Array.AsReadOnly(Roles.Where(role => role.BindingId == bindingId).ToArray());
    internal static ClaimRoleToken? Find(uint bindingId, string name) =>
        Roles.SingleOrDefault(role => role.BindingId == bindingId && role.Name == name);
}
public sealed record HostConnectionRole
{
    internal HostConnectionRole(uint bindingId, SourceKey? connectionRecord, uint parentBindingId)
    { BindingId = bindingId; ConnectionRecord = connectionRecord; ParentBindingId = parentBindingId; }
    public uint BindingId { get; }
    public SourceKey? ConnectionRecord { get; }
    public uint ParentBindingId { get; }
    public static HostConnectionRole None { get; } = new(0, null, 0);
}
internal sealed record RoleDescriptor(Type RoleType, string StableRoleKey,
    uint FamilyId,
    uint BindingRole, uint PrimaryBindingId, uint? ConnectionBindingId,
    SourceKey? ConnectionRecord, Type? ParentRoleType,
    HostConnectionRole Token);
internal sealed record DeferredRoleTemplate(Type RoleType, string StableRoleKey,
    uint FamilyId, uint BindingRole);
internal static class GeneratedRoleCatalog
{
    private static readonly IReadOnlyDictionary<Type, RoleDescriptor> Roles =
        new Dictionary<Type, RoleDescriptor>
        {
            [typeof(FmcController)] = new(typeof(FmcController), "Nuttx.PlatformConfig.FmcController", 14u, 1u, 65550u, null, null, null, new HostConnectionRole(65550u, null, 0u)),
            [typeof(FmcTarget)] = new(typeof(FmcTarget), "Nuttx.PlatformConfig.FmcTarget", 14u, 1u, 65550u, null, null, typeof(FmcController), new HostConnectionRole(65550u, null, 65550u)),
            [typeof(PlatformProvider)] = new(typeof(PlatformProvider), "Nuttx.PlatformConfig.PlatformProvider", 0u, 0u, 0u, null, null, null, new HostConnectionRole(0u, null, 0u)),
            [typeof(QspiController)] = new(typeof(QspiController), "Nuttx.PlatformConfig.QspiController", 13u, 1u, 65549u, null, null, null, new HostConnectionRole(65549u, null, 0u)),
            [typeof(SpiController)] = new(typeof(SpiController), "Nuttx.PlatformConfig.SpiController", 2u, 1u, 65538u, null, null, null, new HostConnectionRole(65538u, null, 0u)),
            [typeof(SpiTarget)] = new(typeof(SpiTarget), "Nuttx.PlatformConfig.SpiTarget", 2u, 1u, 268435969u, 268435969u, new SourceKey(0u, 1298u), typeof(SpiController), new HostConnectionRole(268435969u, new SourceKey(0u, 1298u), 65538u)),
        };
    internal static IReadOnlyList<RoleDescriptor> Concrete =>
        Array.AsReadOnly(Roles.Values.ToArray());
    internal static IReadOnlyList<DeferredRoleTemplate> Deferred { get; } =
        Array.AsReadOnly(new DeferredRoleTemplate[] {
            new(typeof(MtdDevice), "Nuttx.PlatformConfig.MtdDevice", 12u, 1u),
        });
    internal static bool TryGet(Type roleType, [MaybeNullWhen(false)] out RoleDescriptor descriptor) =>
        Roles.TryGetValue(roleType, out descriptor);
    internal static bool TryMatchBinding(uint familyId, uint bindingId,
        uint bindingRole, bool hasParent, [MaybeNullWhen(false)] out RoleDescriptor descriptor)
    {
        RoleDescriptor? matched = null;
        foreach (var candidate in Roles.Values)
        {
            if (candidate.FamilyId != familyId || candidate.PrimaryBindingId != bindingId ||
                candidate.BindingRole != bindingRole || (candidate.ParentRoleType is not null) != hasParent)
                continue;
            if (matched is not null)
                throw new InvalidDataException("OSCFG_BINDING_VERSION: ambiguous compiled instance role");
            matched = candidate;
        }
        descriptor = matched!;
        return matched is not null;
    }
    internal static bool TryMatch(DeviceIdentity identity,
        [MaybeNullWhen(false)] out RoleDescriptor descriptor)
    {
        RoleDescriptor? matched = null;
        foreach (var candidate in Roles.Values)
        {
            if (candidate.FamilyId != identity.FamilyId ||
                candidate.BindingRole != identity.BindingRole ||
                candidate.PrimaryBindingId != identity.BindingId ||
                candidate.Token.BindingId != identity.ConnectionRole.BindingId ||
                candidate.Token.ConnectionRecord != identity.ConnectionRole.ConnectionRecord ||
                candidate.Token.ParentBindingId != identity.ConnectionRole.ParentBindingId)
                continue;
            if (matched is not null)
                throw new InvalidDataException("OSCFG_BINDING_VERSION: ambiguous Host role");
            matched = candidate;
        }
        descriptor = matched!;
        return matched is not null;
    }
}
public sealed record DeviceIdentity(TargetIdentity Target, string StableName,
    uint FamilyId, uint BindingId, uint BindingRole, HostConnectionRole ConnectionRole);
public sealed record DefaultTemplate(uint Role, BindingIdentity Binding, IConfigRecord Root);
public interface IMemoryFact { SourceKey SourceKey { get; } }

public sealed record BusMasterDesc(uint Id, uint Kind, uint Instance, DeviceIdentity? ControllerId, uint CoherentDomainId, uint SourceNodeId) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1167u);
}
public static class BusMasterDescSource
{
    public static SourceKey Key { get; } = new(0u, 1167u);
}

public sealed record MasterAddressView(uint Id, uint BackingId, uint MasterId, ulong BackingOffset, ulong AddressBase, ulong Length) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1177u);
}
public static class MasterAddressViewSource
{
    public static SourceKey Key { get; } = new(0u, 1177u);
}

public sealed record MasterRegionEdge(uint MasterId, uint ViewId, uint Access, uint Known) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1178u);
}
public static class MasterRegionEdgeSource
{
    public static SourceKey Key { get; } = new(0u, 1178u);
}

public sealed record MemoryRegionDesc(uint Id, uint Kind, ulong PhysicalBase, ulong Length, uint DomainId, uint Readiness, uint AllocatorEligible, uint SourceNodeId) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1181u);
}
public static class MemoryRegionDescSource
{
    public static SourceKey Key { get; } = new(0u, 1181u);
}

public sealed record MemoryReservation(uint Id, uint BackingId, ulong Offset, ulong Length, uint Purpose, ulong OwnerId) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1182u);
}
public static class MemoryReservationSource
{
    public static SourceKey Key { get; } = new(0u, 1182u);
}

public sealed record TransportPathDesc(uint Id, DeviceIdentity DeviceId, uint MasterId, uint DirectionMask, uint WidthMask, uint AddressAlignment, uint LengthGranule, uint MaximumBytes, uint BurstBytes, uint BoundaryBytes, uint RouteId, uint ChannelGroupId, uint SupportsPio, uint SupportsIrq) : IMemoryFact
{
    public SourceKey SourceKey => new(0u, 1186u);
}
public static class TransportPathDescSource
{
    public static SourceKey Key { get; } = new(0u, 1186u);
}

internal static class GeneratedTargetFactFactory
{
    internal static IMemoryFact CreateMemory(SourceKey key,
        IReadOnlyDictionary<uint, ulong> values,
        Func<ulong, DeviceIdentity?> resolveDevice)
    {
        if (key == new SourceKey(0u, 1167u))
            return new BusMasterDesc(checked((uint)values[1u]), checked((uint)values[2u]), checked((uint)values[3u]), values[4u] == 0 ? null : resolveDevice(values[4u]) ?? throw new InvalidDataException("OSCFG_REFERENCE: missing controller device"), checked((uint)values[5u]), checked((uint)values[6u]));
        if (key == new SourceKey(0u, 1177u))
            return new MasterAddressView(checked((uint)values[1u]), checked((uint)values[2u]), checked((uint)values[3u]), values[4u], values[5u], values[6u]);
        if (key == new SourceKey(0u, 1178u))
            return new MasterRegionEdge(checked((uint)values[1u]), checked((uint)values[2u]), checked((uint)values[3u]), checked((uint)values[4u]));
        if (key == new SourceKey(0u, 1181u))
            return new MemoryRegionDesc(checked((uint)values[1u]), checked((uint)values[2u]), values[3u], values[4u], checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]));
        if (key == new SourceKey(0u, 1182u))
            return new MemoryReservation(checked((uint)values[1u]), checked((uint)values[2u]), values[3u], values[4u], checked((uint)values[5u]), values[6u]);
        if (key == new SourceKey(0u, 1186u))
            return new TransportPathDesc(checked((uint)values[1u]), resolveDevice(values[2u]) ?? throw new InvalidDataException("OSCFG_REFERENCE: missing device"), checked((uint)values[3u]), checked((uint)values[4u]), checked((uint)values[5u]), checked((uint)values[6u]), checked((uint)values[7u]), checked((uint)values[8u]), checked((uint)values[9u]), checked((uint)values[10u]), checked((uint)values[11u]), checked((uint)values[12u]), checked((uint)values[13u]), checked((uint)values[14u]));
        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported memory source {key}");
    }
}

public sealed class BindingIdentity
{
    internal BindingIdentity(uint bindingId, ushort schemaMajor, ushort schemaMinor,
        uint familyId, uint bindingRole, uint optionKind, IReadOnlyList<SourceKey> inputRoots,
        string moduleTarget, string moduleVersion, string nativeTarget, string adapterSymbol)
    {
        BindingId = bindingId; SchemaMajor = schemaMajor; SchemaMinor = schemaMinor;
        FamilyId = familyId; BindingRole = bindingRole; OptionKind = optionKind;
        InputRoots = Array.AsReadOnly(inputRoots.ToArray());
        ModuleTarget = moduleTarget; ModuleVersion = moduleVersion; NativeTarget = nativeTarget;
        AdapterSymbol = adapterSymbol;
    }
    public uint BindingId { get; }
    public ushort SchemaMajor { get; }
    public ushort SchemaMinor { get; }
    public uint FamilyId { get; }
    public uint BindingRole { get; }
    public uint OptionKind { get; }
    public IReadOnlyList<SourceKey> InputRoots { get; }
    public string ModuleTarget { get; }
    public string ModuleVersion { get; }
    public string NativeTarget { get; }
    internal string AdapterSymbol { get; }
}

public sealed class CompiledInterface
{
    internal CompiledInterface(InterfaceId interfaceId, ushort interfaceMajor, ushort interfaceMinor,
        uint familyId, uint bindingId, uint bindingRole, HostConnectionRole? connectionRole,
        SourceKey? defaultProfileRoot, uint defaultProfileBindingId, uint defaultProfileRole,
        ValidatorOwner? defaultProfileValidatorOwner, IReadOnlyList<SourceKey> capabilityRoots,
        string adapterSymbol)
    {
        InterfaceId = interfaceId; InterfaceMajor = interfaceMajor; InterfaceMinor = interfaceMinor;
        FamilyId = familyId; BindingId = bindingId; BindingRole = bindingRole;
        ConnectionRole = connectionRole; DefaultProfileRoot = defaultProfileRoot;
        DefaultProfileBindingId = defaultProfileBindingId; DefaultProfileRole = defaultProfileRole;
        DefaultProfileValidatorOwner = defaultProfileValidatorOwner;
        CapabilityRoots = Array.AsReadOnly(capabilityRoots.ToArray()); AdapterSymbol = adapterSymbol;
    }
    public InterfaceId InterfaceId { get; }
    public ushort InterfaceMajor { get; }
    public ushort InterfaceMinor { get; }
    public uint FamilyId { get; }
    public uint BindingId { get; }
    public uint BindingRole { get; }
    public HostConnectionRole? ConnectionRole { get; }
    public SourceKey? DefaultProfileRoot { get; }
    public uint DefaultProfileBindingId { get; }
    public uint DefaultProfileRole { get; }
    public ValidatorOwner? DefaultProfileValidatorOwner { get; }
    public IReadOnlyList<SourceKey> CapabilityRoots { get; }
    internal string AdapterSymbol { get; }
}

public sealed class ResourceCapabilities
{
    internal ResourceCapabilities(ResourceKey key, DeviceIdentity provider, uint providerIndex,
        uint flags, BindingIdentity? optionBinding, IReadOnlyList<SourceValue> providerCaps,
        IConfigRecord? optionTemplate)
    { Key = key; Provider = provider; ProviderIndex = providerIndex; Flags = flags;
      OptionBinding = optionBinding; ProviderCaps = Array.AsReadOnly(providerCaps.ToArray());
      OptionTemplate = optionTemplate; }
    public ResourceKey Key { get; }
    public DeviceIdentity Provider { get; }
    public uint ProviderIndex { get; }
    public uint Flags { get; }
    public BindingIdentity? OptionBinding { get; }
    public IReadOnlyList<SourceValue> ProviderCaps { get; }
    internal IConfigRecord? OptionTemplate { get; }
}

public sealed class DeviceCapabilities
{
    internal DeviceCapabilities(DeviceIdentity identity, DeviceIdentity? parent,
        IReadOnlyList<PlatformResourceRef> requiredResources,
        IReadOnlyList<DefaultTemplate> defaults, IReadOnlyList<SourceValue> familyCaps,
        IReadOnlyList<CompiledInterface> interfaces, string compatible,
        ulong registerBase, ulong registerLength)
    {
        Identity = identity; Parent = parent;
        RequiredResources = Array.AsReadOnly(requiredResources.ToArray());
        Defaults = Array.AsReadOnly(defaults.ToArray());
        FamilyCaps = Array.AsReadOnly(familyCaps.ToArray());
        Interfaces = Array.AsReadOnly(interfaces.ToArray());
        Compatible = compatible; RegisterBase = registerBase; RegisterLength = registerLength;
    }
    public DeviceIdentity Identity { get; }
    public DeviceIdentity? Parent { get; }
    public IReadOnlyList<PlatformResourceRef> RequiredResources { get; }
    public IReadOnlyList<DefaultTemplate> Defaults { get; }
    public IReadOnlyList<SourceValue> FamilyCaps { get; }
    public IReadOnlyList<CompiledInterface> Interfaces { get; }
    public string Compatible { get; }
    internal ulong RegisterBase { get; }
    internal ulong RegisterLength { get; }
}

public sealed class PlatformMemoryTopology
{
    internal PlatformMemoryTopology(IReadOnlyList<MemoryRegionDesc> regions,
        IReadOnlyList<BusMasterDesc> masters, IReadOnlyList<MasterAddressView> views,
        IReadOnlyList<MasterRegionEdge> edges, IReadOnlyList<MemoryReservation> reservations,
        IReadOnlyList<TransportPathDesc> transportPaths,
        IReadOnlyList<SourceValue> cpuStateConstraints)
    {
        Regions = Array.AsReadOnly(regions.ToArray()); Masters = Array.AsReadOnly(masters.ToArray());
        Views = Array.AsReadOnly(views.ToArray()); Edges = Array.AsReadOnly(edges.ToArray());
        Reservations = Array.AsReadOnly(reservations.ToArray());
        TransportPaths = Array.AsReadOnly(transportPaths.ToArray());
        CpuStateConstraints = Array.AsReadOnly(cpuStateConstraints.ToArray());
    }
    public IReadOnlyList<MemoryRegionDesc> Regions { get; }
    public IReadOnlyList<BusMasterDesc> Masters { get; }
    public IReadOnlyList<MasterAddressView> Views { get; }
    public IReadOnlyList<MasterRegionEdge> Edges { get; }
    public IReadOnlyList<MemoryReservation> Reservations { get; }
    public IReadOnlyList<TransportPathDesc> TransportPaths { get; }
    public IReadOnlyList<SourceValue> CpuStateConstraints { get; }
}

public sealed class TargetCapabilities
{
    internal TargetCapabilities(TargetIdentity target, ContractVersion schema,
        CapabilityProvenance provenance, ResourceBudgets budgets,
        IReadOnlyDictionary<ResourceKey, ResourceCapabilities> resources,
        IReadOnlyDictionary<string, DeviceCapabilities> devices,
        IReadOnlyDictionary<string, SpiChipSelectCapabilities> spiChipSelects,
        PlatformMemoryTopology memory, IReadOnlyList<BindingIdentity> compiledBindings,
        uint siliconPlatformId, IReadOnlyList<SourceValue> staticFacts)
    {
        Target = target; Schema = schema; Provenance = provenance; Budgets = budgets;
        Resources = new ReadOnlyDictionary<ResourceKey, ResourceCapabilities>(
            resources.ToDictionary(item => item.Key, item => item.Value));
        Devices = new ReadOnlyDictionary<string, DeviceCapabilities>(
            devices.ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal));
        SpiChipSelects = new ReadOnlyDictionary<string, SpiChipSelectCapabilities>(
            spiChipSelects.ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal));
        Memory = memory; CompiledBindings = Array.AsReadOnly(compiledBindings.ToArray());
        SiliconPlatformId = siliconPlatformId;
        StaticFacts = Array.AsReadOnly(staticFacts.ToArray());
    }
    public TargetIdentity Target { get; }
    public ContractVersion Schema { get; }
    public CapabilityProvenance Provenance { get; }
    public ResourceBudgets Budgets { get; }
    public IReadOnlyDictionary<ResourceKey, ResourceCapabilities> Resources { get; }
    public IReadOnlyDictionary<string, DeviceCapabilities> Devices { get; }
    public IReadOnlyDictionary<string, SpiChipSelectCapabilities> SpiChipSelects { get; }
    public PlatformMemoryTopology Memory { get; }
    public IReadOnlyList<BindingIdentity> CompiledBindings { get; }
    public uint SiliconPlatformId { get; }
    internal IReadOnlyList<SourceValue> StaticFacts { get; }
    public IReadOnlyList<T> StaticFactsOf<T>() where T : SourceValue
    {
        if (!GeneratedSourceValueCatalog.TryGet(typeof(T), out var key))
            throw new InvalidDataException("OSCFG_SCHEMA_VERSION: unregistered static fact type");
        return Array.AsReadOnly(StaticFacts.Where(value => value.Key == key)
            .Cast<T>().ToArray());
    }
}
