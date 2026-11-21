using System.Text;

namespace Nuttx.PlatformConfig.Schema;

public static class TargetCatalogGenerator
{
    public static string GenerateTargetCatalogTypes(AbiSchema schema)
    {
        var resourceUseRun = schema.Headers.SelectMany(header => header.Constants)
            .Single(item => item.Key == "OS_RESOURCE_USE_RUN").Value;
        var resourceUseRetention = schema.Headers.SelectMany(header => header.Constants)
            .Single(item => item.Key == "OS_RESOURCE_USE_RETENTION").Value;
        var c = new StringBuilder();
        c.AppendLine("// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.")
            .AppendLine("#nullable enable")
            .AppendLine("using System;")
            .AppendLine("using System.Collections.Generic;")
            .AppendLine("using System.Collections.ObjectModel;")
            .AppendLine("using System.Diagnostics.CodeAnalysis;")
            .AppendLine("using System.IO;")
            .AppendLine("using System.Linq;")
            .AppendLine("using Nuttx.PlatformConfig.Schema;")
            .AppendLine("namespace Nuttx.PlatformConfig;")
            .AppendLine();
        c.AppendLine("public readonly record struct InterfaceId(ulong High, ulong Low);")
            .AppendLine("internal static class GeneratedInterfaceCatalog")
            .AppendLine("{")
            .AppendLine("    internal static bool TryGet(uint familyId, out InterfaceId id)")
            .AppendLine("    {")
            .AppendLine("        switch (familyId)")
            .AppendLine("        {");
        foreach (var item in schema.Interfaces.OrderBy(item => item.Id))
        {
            var hex = Convert.ToHexString(item.Bytes);
            c.Append("            case ").Append(item.Id).Append("u: id = new(0x")
                .Append(hex[..16]).Append("UL, 0x").Append(hex[16..])
                .AppendLine("UL); return true;");
        }
        c.AppendLine("            default: id = default; return false;")
            .AppendLine("        }")
            .AppendLine("    }")
            .AppendLine("}")
            .AppendLine("public sealed record ValidatorOwner(string ModuleTarget, string Symbol);")
            .AppendLine("public enum ClaimPhase : uint { SESSION = 1, RX_PRODUCER = 2, TX_REQUEST = 3, PROVIDER_ACTIVE = 4 }")
            .Append("public enum ClaimUse : uint { RUN = ")
            .Append(resourceUseRun).Append("u, RETENTION = ")
            .Append(resourceUseRetention).AppendLine("u }")
            .AppendLine("public enum ClaimConstraintSource : uint { FRAME_TARGET = 1, DMA_SELECTED_POLICY = 2 }")
            .AppendLine("public sealed class ClaimRoleToken")
            .AppendLine("{")
            .AppendLine("    internal ClaimRoleToken(string name, uint bindingId, ushort schemaMajor,")
            .AppendLine("        ushort schemaMinor, uint wireRole, uint resourceKind,")
            .AppendLine("        ClaimPhase phase, ClaimUse use, ClaimConstraintSource constraintSource)")
            .AppendLine("    { Name = name; BindingId = bindingId; SchemaMajor = schemaMajor;")
            .AppendLine("      SchemaMinor = schemaMinor; WireRole = wireRole; ResourceKind = resourceKind;")
            .AppendLine("      Phase = phase; Use = use; ConstraintSource = constraintSource; }")
            .AppendLine("    public string Name { get; }")
            .AppendLine("    public uint BindingId { get; }")
            .AppendLine("    public ushort SchemaMajor { get; }")
            .AppendLine("    public ushort SchemaMinor { get; }")
            .AppendLine("    public uint WireRole { get; }")
            .AppendLine("    public uint ResourceKind { get; }")
            .AppendLine("    public ClaimPhase Phase { get; }")
            .AppendLine("    public ClaimUse Use { get; }")
            .AppendLine("    public ClaimConstraintSource ConstraintSource { get; }")
            .AppendLine("}")
            .AppendLine("public static class ClaimRoles")
            .AppendLine("{");
        foreach (var role in schema.ClaimRoles.OrderBy(item => item.BindingId)
            .ThenBy(item => item.WireRole))
            c.Append("    public static ClaimRoleToken ").Append(role.RoleToken)
                .Append(" { get; } = new(\"").Append(role.RoleToken).Append("\", ")
                .Append(role.BindingId).Append("u, ")
                .Append(role.SchemaMajor).Append(", ")
                .Append(role.SchemaMinor).Append(", ")
                .Append(role.WireRole)
                .Append("u, ").Append(role.ResourceKind)
                .Append("u, ClaimPhase.").Append(role.Phase)
                .Append(", ClaimUse.").Append(role.ClaimUse)
                .Append(", ClaimConstraintSource.").Append(role.ConstraintSource)
                .AppendLine(");");
        c.AppendLine("}")
            .AppendLine("internal static class GeneratedClaimRoleCatalog")
            .AppendLine("{")
            .AppendLine("    private static readonly IReadOnlyList<ClaimRoleToken> Roles =")
            .AppendLine("        Array.AsReadOnly(new ClaimRoleToken[] {");
        foreach (var role in schema.ClaimRoles.OrderBy(item => item.BindingId)
            .ThenBy(item => item.WireRole))
            c.Append("            ClaimRoles.").Append(role.RoleToken).AppendLine(",");
        c.AppendLine("        });")
            .AppendLine("    internal static IReadOnlyList<ClaimRoleToken> ForBinding(uint bindingId) =>")
            .AppendLine("        Array.AsReadOnly(Roles.Where(role => role.BindingId == bindingId).ToArray());")
            .AppendLine("    internal static ClaimRoleToken? Find(uint bindingId, string name) =>")
            .AppendLine("        Roles.SingleOrDefault(role => role.BindingId == bindingId && role.Name == name);")
            .AppendLine("}")
            .AppendLine("public sealed record HostConnectionRole")
            .AppendLine("{")
            .AppendLine("    internal HostConnectionRole(uint bindingId, SourceKey? connectionRecord, uint parentBindingId)")
            .AppendLine("    { BindingId = bindingId; ConnectionRecord = connectionRecord; ParentBindingId = parentBindingId; }")
            .AppendLine("    public uint BindingId { get; }")
            .AppendLine("    public SourceKey? ConnectionRecord { get; }")
            .AppendLine("    public uint ParentBindingId { get; }")
            .AppendLine("    public static HostConnectionRole None { get; } = new(0, null, 0);")
            .AppendLine("}")
            .AppendLine("internal sealed record RoleDescriptor(Type RoleType, string StableRoleKey,")
            .AppendLine("    uint FamilyId,")
            .AppendLine("    uint BindingRole, uint PrimaryBindingId, uint? ConnectionBindingId,")
            .AppendLine("    SourceKey? ConnectionRecord, Type? ParentRoleType,")
            .AppendLine("    HostConnectionRole Token);")
            .AppendLine("internal sealed record DeferredRoleTemplate(Type RoleType, string StableRoleKey,")
            .AppendLine("    uint FamilyId, uint BindingRole);")
            .AppendLine("internal static class GeneratedRoleCatalog")
            .AppendLine("{")
            .AppendLine("    private static readonly IReadOnlyDictionary<Type, RoleDescriptor> Roles =")
            .AppendLine("        new Dictionary<Type, RoleDescriptor>")
            .AppendLine("        {");
        foreach (var role in schema.HostRoles.Where(role => role.PrimaryBindingId is not null)
            .OrderBy(role => role.RoleType, StringComparer.Ordinal))
        {
            var parent = role.ParentRoleType is null ? null : schema.HostRoles.Single(item =>
                item.RoleType == role.ParentRoleType);
            var connectionKey = role.ConnectionRecord is SourceKey key ?
                $"new SourceKey({key.NamespaceBindingId}u, {key.RecordId}u)" : "null";
            c.Append("            [typeof(").Append(role.RoleType).Append(")] = new(typeof(")
                .Append(role.RoleType).Append("), \"")
                .Append(role.StableRoleKey).Append("\", ")
                .Append(role.FamilyId).Append("u, ")
                .Append(role.BindingRole).Append("u, ").Append(role.PrimaryBindingId!.Value)
                .Append("u, ").Append(role.ConnectionBindingId is uint connectionId ?
                    $"{connectionId}u" : "null")
                .Append(", ").Append(connectionKey).Append(", ")
                .Append(role.ParentRoleType is null ? "null" : $"typeof({role.ParentRoleType})")
                .Append(", new HostConnectionRole(").Append(role.PrimaryBindingId!.Value)
                .Append("u, ").Append(connectionKey).Append(", ")
                .Append(parent is null ? "0u" : $"{parent.PrimaryBindingId!.Value}u")
                .AppendLine(")),");
        }
        c.AppendLine("        };")
            .AppendLine("    internal static IReadOnlyList<RoleDescriptor> Concrete =>")
            .AppendLine("        Array.AsReadOnly(Roles.Values.ToArray());")
            .AppendLine("    internal static IReadOnlyList<DeferredRoleTemplate> Deferred { get; } =")
            .AppendLine("        Array.AsReadOnly(new DeferredRoleTemplate[] {");
        foreach (var role in schema.HostRoles.Where(role => role.PrimaryBindingId is null)
            .OrderBy(role => role.RoleType, StringComparer.Ordinal))
            c.Append("            new(typeof(").Append(role.RoleType).Append("), \"")
                .Append(role.StableRoleKey).Append("\", ")
                .Append(role.FamilyId).Append("u, ")
                .Append(role.BindingRole).AppendLine("u),");
        c.AppendLine("        });")
            .AppendLine("    internal static bool TryGet(Type roleType, [MaybeNullWhen(false)] out RoleDescriptor descriptor) =>")
            .AppendLine("        Roles.TryGetValue(roleType, out descriptor);")
            .AppendLine("    internal static bool TryMatchBinding(uint familyId, uint bindingId,")
            .AppendLine("        uint bindingRole, bool hasParent, [MaybeNullWhen(false)] out RoleDescriptor descriptor)")
            .AppendLine("    {")
            .AppendLine("        RoleDescriptor? matched = null;")
            .AppendLine("        foreach (var candidate in Roles.Values)")
            .AppendLine("        {")
            .AppendLine("            if (candidate.FamilyId != familyId || candidate.PrimaryBindingId != bindingId ||")
            .AppendLine("                candidate.BindingRole != bindingRole || (candidate.ParentRoleType is not null) != hasParent)")
            .AppendLine("                continue;")
            .AppendLine("            if (matched is not null)")
            .AppendLine("                throw new InvalidDataException(\"OSCFG_BINDING_VERSION: ambiguous compiled instance role\");")
            .AppendLine("            matched = candidate;")
            .AppendLine("        }")
            .AppendLine("        descriptor = matched!;")
            .AppendLine("        return matched is not null;")
            .AppendLine("    }")
            .AppendLine("    internal static bool TryMatch(DeviceIdentity identity,")
            .AppendLine("        [MaybeNullWhen(false)] out RoleDescriptor descriptor)")
            .AppendLine("    {")
            .AppendLine("        RoleDescriptor? matched = null;")
            .AppendLine("        foreach (var candidate in Roles.Values)")
            .AppendLine("        {")
            .AppendLine("            if (candidate.FamilyId != identity.FamilyId ||")
            .AppendLine("                candidate.BindingRole != identity.BindingRole ||")
            .AppendLine("                candidate.PrimaryBindingId != identity.BindingId ||")
            .AppendLine("                candidate.Token.BindingId != identity.ConnectionRole.BindingId ||")
            .AppendLine("                candidate.Token.ConnectionRecord != identity.ConnectionRole.ConnectionRecord ||")
            .AppendLine("                candidate.Token.ParentBindingId != identity.ConnectionRole.ParentBindingId)")
            .AppendLine("                continue;")
            .AppendLine("            if (matched is not null)")
            .AppendLine("                throw new InvalidDataException(\"OSCFG_BINDING_VERSION: ambiguous Host role\");")
            .AppendLine("            matched = candidate;")
            .AppendLine("        }")
            .AppendLine("        descriptor = matched!;")
            .AppendLine("        return matched is not null;")
            .AppendLine("    }")
            .AppendLine("}")
            .AppendLine("public sealed record DeviceIdentity(TargetIdentity Target, string StableName,")
            .AppendLine("    uint FamilyId, uint BindingId, uint BindingRole, HostConnectionRole ConnectionRole);")
            .AppendLine("public sealed record DefaultTemplate(uint Role, BindingIdentity Binding, IConfigRecord Root);")
            .AppendLine("public interface IMemoryFact { SourceKey SourceKey { get; } }")
            .AppendLine();
        var aliases = schema.Aliases.ToDictionary(item => item.Key, item => item.Value,
            StringComparer.Ordinal);
        foreach (var alias in schema.Headers.SelectMany(header => header.Declarations)
            .Where(item => item.Kind == "alias"))
        {
            var match = System.Text.RegularExpressions.Regex.Match(alias.C,
                @"^typedef\s+([A-Za-z_][A-Za-z0-9_]*)\s+os_[A-Za-z0-9_]+\s*;$");
            if (!match.Success) throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: invalid catalog alias {alias.Symbol}");
            aliases.Add(alias.Symbol, match.Groups[1].Value);
        }
        foreach (var record in HostProjection.TargetMirrorRecords(schema)
            .Where(item => item.CatalogClass.StartsWith("MEMORY_", StringComparison.Ordinal))
            .OrderBy(item => item.Key.RecordId))
        {
            c.Append("public sealed record ").Append(record.HostName).Append('(')
                .Append(string.Join(", ", record.Fields.Select(field =>
                    $"{CatalogType(field, aliases)} {field.HostName}")))
                .AppendLine(") : IMemoryFact")
                .AppendLine("{")
                .Append("    public SourceKey SourceKey => new(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u);")
                .AppendLine("}")
                .Append("public static class ").Append(record.HostName).AppendLine("Source")
                .AppendLine("{")
                .Append("    public static SourceKey Key { get; } = new(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u);")
                .AppendLine("}").AppendLine();
        }
        c.AppendLine("internal static class GeneratedTargetFactFactory")
            .AppendLine("{")
            .AppendLine("    internal static IMemoryFact CreateMemory(SourceKey key,")
            .AppendLine("        IReadOnlyDictionary<uint, ulong> values,")
            .AppendLine("        Func<ulong, DeviceIdentity?> resolveDevice)")
            .AppendLine("    {");
        foreach (var record in HostProjection.TargetMirrorRecords(schema)
            .Where(item => item.CatalogClass.StartsWith("MEMORY_", StringComparison.Ordinal))
            .OrderBy(item => item.Key.RecordId))
        {
            c.Append("        if (key == new SourceKey(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u))")
                .Append("            return new ").Append(record.HostName).Append('(')
                .Append(string.Join(", ", record.Fields.Select(field =>
                    MemoryValue(field, CatalogType(field, aliases)))))
                .AppendLine(");");
        }
        c.AppendLine("        throw new InvalidDataException($\"OSCFG_SCHEMA_VERSION: unsupported memory source {key}\");")
            .AppendLine("    }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class BindingIdentity")
            .AppendLine("{")
            .AppendLine("    internal BindingIdentity(uint bindingId, ushort schemaMajor, ushort schemaMinor,")
            .AppendLine("        uint familyId, uint bindingRole, uint optionKind, IReadOnlyList<SourceKey> inputRoots,")
            .AppendLine("        string moduleTarget, string moduleVersion, string nativeTarget, string adapterSymbol)")
            .AppendLine("    {")
            .AppendLine("        BindingId = bindingId; SchemaMajor = schemaMajor; SchemaMinor = schemaMinor;")
            .AppendLine("        FamilyId = familyId; BindingRole = bindingRole; OptionKind = optionKind;")
            .AppendLine("        InputRoots = Array.AsReadOnly(inputRoots.ToArray());")
            .AppendLine("        ModuleTarget = moduleTarget; ModuleVersion = moduleVersion; NativeTarget = nativeTarget;")
            .AppendLine("        AdapterSymbol = adapterSymbol;")
            .AppendLine("    }")
            .AppendLine("    public uint BindingId { get; }")
            .AppendLine("    public ushort SchemaMajor { get; }")
            .AppendLine("    public ushort SchemaMinor { get; }")
            .AppendLine("    public uint FamilyId { get; }")
            .AppendLine("    public uint BindingRole { get; }")
            .AppendLine("    public uint OptionKind { get; }")
            .AppendLine("    public IReadOnlyList<SourceKey> InputRoots { get; }")
            .AppendLine("    public string ModuleTarget { get; }")
            .AppendLine("    public string ModuleVersion { get; }")
            .AppendLine("    public string NativeTarget { get; }")
            .AppendLine("    internal string AdapterSymbol { get; }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class CompiledInterface")
            .AppendLine("{")
            .AppendLine("    internal CompiledInterface(InterfaceId interfaceId, ushort interfaceMajor, ushort interfaceMinor,")
            .AppendLine("        uint familyId, uint bindingId, uint bindingRole, HostConnectionRole? connectionRole,")
            .AppendLine("        SourceKey? defaultProfileRoot, uint defaultProfileBindingId, uint defaultProfileRole,")
            .AppendLine("        ValidatorOwner? defaultProfileValidatorOwner, IReadOnlyList<SourceKey> capabilityRoots,")
            .AppendLine("        string adapterSymbol)")
            .AppendLine("    {")
            .AppendLine("        InterfaceId = interfaceId; InterfaceMajor = interfaceMajor; InterfaceMinor = interfaceMinor;")
            .AppendLine("        FamilyId = familyId; BindingId = bindingId; BindingRole = bindingRole;")
            .AppendLine("        ConnectionRole = connectionRole; DefaultProfileRoot = defaultProfileRoot;")
            .AppendLine("        DefaultProfileBindingId = defaultProfileBindingId; DefaultProfileRole = defaultProfileRole;")
            .AppendLine("        DefaultProfileValidatorOwner = defaultProfileValidatorOwner;")
            .AppendLine("        CapabilityRoots = Array.AsReadOnly(capabilityRoots.ToArray()); AdapterSymbol = adapterSymbol;")
            .AppendLine("    }")
            .AppendLine("    public InterfaceId InterfaceId { get; }")
            .AppendLine("    public ushort InterfaceMajor { get; }")
            .AppendLine("    public ushort InterfaceMinor { get; }")
            .AppendLine("    public uint FamilyId { get; }")
            .AppendLine("    public uint BindingId { get; }")
            .AppendLine("    public uint BindingRole { get; }")
            .AppendLine("    public HostConnectionRole? ConnectionRole { get; }")
            .AppendLine("    public SourceKey? DefaultProfileRoot { get; }")
            .AppendLine("    public uint DefaultProfileBindingId { get; }")
            .AppendLine("    public uint DefaultProfileRole { get; }")
            .AppendLine("    public ValidatorOwner? DefaultProfileValidatorOwner { get; }")
            .AppendLine("    public IReadOnlyList<SourceKey> CapabilityRoots { get; }")
            .AppendLine("    internal string AdapterSymbol { get; }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class ResourceCapabilities")
            .AppendLine("{")
            .AppendLine("    internal ResourceCapabilities(ResourceKey key, DeviceIdentity provider, uint providerIndex,")
            .AppendLine("        uint flags, BindingIdentity? optionBinding, IReadOnlyList<SourceValue> providerCaps,")
            .AppendLine("        IConfigRecord? optionTemplate)")
            .AppendLine("    { Key = key; Provider = provider; ProviderIndex = providerIndex; Flags = flags;")
            .AppendLine("      OptionBinding = optionBinding; ProviderCaps = Array.AsReadOnly(providerCaps.ToArray());")
            .AppendLine("      OptionTemplate = optionTemplate; }")
            .AppendLine("    public ResourceKey Key { get; }")
            .AppendLine("    public DeviceIdentity Provider { get; }")
            .AppendLine("    public uint ProviderIndex { get; }")
            .AppendLine("    public uint Flags { get; }")
            .AppendLine("    public BindingIdentity? OptionBinding { get; }")
            .AppendLine("    public IReadOnlyList<SourceValue> ProviderCaps { get; }")
            .AppendLine("    internal IConfigRecord? OptionTemplate { get; }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class DeviceCapabilities")
            .AppendLine("{")
            .AppendLine("    internal DeviceCapabilities(DeviceIdentity identity, DeviceIdentity? parent,")
            .AppendLine("        IReadOnlyList<PlatformResourceRef> requiredResources,")
            .AppendLine("        IReadOnlyList<DefaultTemplate> defaults, IReadOnlyList<SourceValue> familyCaps,")
            .AppendLine("        IReadOnlyList<CompiledInterface> interfaces, string compatible,")
            .AppendLine("        ulong registerBase, ulong registerLength)")
            .AppendLine("    {")
            .AppendLine("        Identity = identity; Parent = parent;")
            .AppendLine("        RequiredResources = Array.AsReadOnly(requiredResources.ToArray());")
            .AppendLine("        Defaults = Array.AsReadOnly(defaults.ToArray());")
            .AppendLine("        FamilyCaps = Array.AsReadOnly(familyCaps.ToArray());")
            .AppendLine("        Interfaces = Array.AsReadOnly(interfaces.ToArray());")
            .AppendLine("        Compatible = compatible; RegisterBase = registerBase; RegisterLength = registerLength;")
            .AppendLine("    }")
            .AppendLine("    public DeviceIdentity Identity { get; }")
            .AppendLine("    public DeviceIdentity? Parent { get; }")
            .AppendLine("    public IReadOnlyList<PlatformResourceRef> RequiredResources { get; }")
            .AppendLine("    public IReadOnlyList<DefaultTemplate> Defaults { get; }")
            .AppendLine("    public IReadOnlyList<SourceValue> FamilyCaps { get; }")
            .AppendLine("    public IReadOnlyList<CompiledInterface> Interfaces { get; }")
            .AppendLine("    public string Compatible { get; }")
            .AppendLine("    internal ulong RegisterBase { get; }")
            .AppendLine("    internal ulong RegisterLength { get; }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class PlatformMemoryTopology")
            .AppendLine("{")
            .AppendLine("    internal PlatformMemoryTopology(IReadOnlyList<MemoryRegionDesc> regions,")
            .AppendLine("        IReadOnlyList<BusMasterDesc> masters, IReadOnlyList<MasterAddressView> views,")
            .AppendLine("        IReadOnlyList<MasterRegionEdge> edges, IReadOnlyList<MemoryReservation> reservations,")
            .AppendLine("        IReadOnlyList<TransportPathDesc> transportPaths,")
            .AppendLine("        IReadOnlyList<SourceValue> cpuStateConstraints)")
            .AppendLine("    {")
            .AppendLine("        Regions = Array.AsReadOnly(regions.ToArray()); Masters = Array.AsReadOnly(masters.ToArray());")
            .AppendLine("        Views = Array.AsReadOnly(views.ToArray()); Edges = Array.AsReadOnly(edges.ToArray());")
            .AppendLine("        Reservations = Array.AsReadOnly(reservations.ToArray());")
            .AppendLine("        TransportPaths = Array.AsReadOnly(transportPaths.ToArray());")
            .AppendLine("        CpuStateConstraints = Array.AsReadOnly(cpuStateConstraints.ToArray());")
            .AppendLine("    }")
            .AppendLine("    public IReadOnlyList<MemoryRegionDesc> Regions { get; }")
            .AppendLine("    public IReadOnlyList<BusMasterDesc> Masters { get; }")
            .AppendLine("    public IReadOnlyList<MasterAddressView> Views { get; }")
            .AppendLine("    public IReadOnlyList<MasterRegionEdge> Edges { get; }")
            .AppendLine("    public IReadOnlyList<MemoryReservation> Reservations { get; }")
            .AppendLine("    public IReadOnlyList<TransportPathDesc> TransportPaths { get; }")
            .AppendLine("    public IReadOnlyList<SourceValue> CpuStateConstraints { get; }")
            .AppendLine("}").AppendLine();
        c.AppendLine("public sealed class TargetCapabilities")
            .AppendLine("{")
            .AppendLine("    internal TargetCapabilities(TargetIdentity target, ContractVersion schema,")
            .AppendLine("        CapabilityProvenance provenance, ResourceBudgets budgets,")
            .AppendLine("        IReadOnlyDictionary<ResourceKey, ResourceCapabilities> resources,")
            .AppendLine("        IReadOnlyDictionary<string, DeviceCapabilities> devices,")
            .AppendLine("        IReadOnlyDictionary<string, SpiChipSelectCapabilities> spiChipSelects,")
            .AppendLine("        PlatformMemoryTopology memory, IReadOnlyList<BindingIdentity> compiledBindings,")
            .AppendLine("        uint siliconPlatformId, IReadOnlyList<SourceValue> staticFacts)")
            .AppendLine("    {")
            .AppendLine("        Target = target; Schema = schema; Provenance = provenance; Budgets = budgets;")
            .AppendLine("        Resources = new ReadOnlyDictionary<ResourceKey, ResourceCapabilities>(")
            .AppendLine("            resources.ToDictionary(item => item.Key, item => item.Value));")
            .AppendLine("        Devices = new ReadOnlyDictionary<string, DeviceCapabilities>(")
            .AppendLine("            devices.ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal));")
            .AppendLine("        SpiChipSelects = new ReadOnlyDictionary<string, SpiChipSelectCapabilities>(")
            .AppendLine("            spiChipSelects.ToDictionary(item => item.Key, item => item.Value, StringComparer.Ordinal));")
            .AppendLine("        Memory = memory; CompiledBindings = Array.AsReadOnly(compiledBindings.ToArray());")
            .AppendLine("        SiliconPlatformId = siliconPlatformId;")
            .AppendLine("        StaticFacts = Array.AsReadOnly(staticFacts.ToArray());")
            .AppendLine("    }")
            .AppendLine("    public TargetIdentity Target { get; }")
            .AppendLine("    public ContractVersion Schema { get; }")
            .AppendLine("    public CapabilityProvenance Provenance { get; }")
            .AppendLine("    public ResourceBudgets Budgets { get; }")
            .AppendLine("    public IReadOnlyDictionary<ResourceKey, ResourceCapabilities> Resources { get; }")
            .AppendLine("    public IReadOnlyDictionary<string, DeviceCapabilities> Devices { get; }")
            .AppendLine("    public IReadOnlyDictionary<string, SpiChipSelectCapabilities> SpiChipSelects { get; }")
            .AppendLine("    public PlatformMemoryTopology Memory { get; }")
            .AppendLine("    public IReadOnlyList<BindingIdentity> CompiledBindings { get; }")
            .AppendLine("    public uint SiliconPlatformId { get; }")
            .AppendLine("    internal IReadOnlyList<SourceValue> StaticFacts { get; }")
            .AppendLine("    public IReadOnlyList<T> StaticFactsOf<T>() where T : SourceValue")
            .AppendLine("    {")
            .AppendLine("        if (!GeneratedSourceValueCatalog.TryGet(typeof(T), out var key))")
            .AppendLine("            throw new InvalidDataException(\"OSCFG_SCHEMA_VERSION: unregistered static fact type\");")
            .AppendLine("        return Array.AsReadOnly(StaticFacts.Where(value => value.Key == key)")
            .AppendLine("            .Cast<T>().ToArray());")
            .AppendLine("    }")
            .AppendLine("}");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    private static string CatalogType(SourceFieldProjection field,
        IReadOnlyDictionary<string, string> aliases)
    {
        if (field.CatalogHostType.Length != 0) return field.CatalogHostType;
        var type = field.CType;
        var visited = new HashSet<string>(StringComparer.Ordinal);
        while (aliases.TryGetValue(type, out var target))
        {
            if (!visited.Add(type))
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: cyclic catalog alias {type}");
            type = target;
        }
        return type switch
        {
            "u8" or "uint8_t" => "byte", "u16" or "uint16_t" => "ushort",
            "u32" or "uint32_t" => "uint", "u64" or "uint64_t" => "ulong",
            "int8_t" => "sbyte", "int16_t" => "short", "int32_t" => "int",
            "int64_t" => "long",
            _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported catalog type {field.Key}")
        };
    }

    private static string MemoryValue(SourceFieldProjection field, string hostType)
    {
        var value = $"values[{field.Key.FieldId}u]";
        return hostType switch
        {
            "byte" or "ushort" or "uint" or "sbyte" or "short" or "int" or "long" =>
                $"checked(({hostType}){value})",
            "ulong" => value,
            "DeviceIdentity?" => $"{value} == 0 ? null : resolveDevice({value}) ?? " +
                "throw new InvalidDataException(\"OSCFG_REFERENCE: missing controller device\")",
            "DeviceIdentity" => $"resolveDevice({value}) ?? " +
                "throw new InvalidDataException(\"OSCFG_REFERENCE: missing device\")",
            _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported memory value {field.Key}")
        };
    }

    public static string GenerateSourceValues(AbiSchema schema)
    {
        var c = new StringBuilder();
        c.AppendLine("// Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit.")
            .AppendLine("#nullable enable")
            .AppendLine("using System;")
            .AppendLine("using System.Collections.Generic;")
            .AppendLine("using System.IO;")
            .AppendLine("using System.Linq;")
            .AppendLine("using Nuttx.PlatformConfig.Schema;")
            .AppendLine("namespace Nuttx.PlatformConfig;")
            .AppendLine()
            .AppendLine("public abstract class SourceValue")
            .AppendLine("{")
            .AppendLine("    private protected SourceValue() { }")
            .AppendLine("    public abstract SourceKey Key { get; }")
            .AppendLine("}")
            .AppendLine();
        foreach (var record in HostProjection.CapabilityRecords(schema))
        {
            var fields = record.Fields.Where(field => field.CType != "os_abi_header").ToArray();
            var caseName = record.HostName + "Value";
            if (fields.Select(field => field.HostName).Distinct(StringComparer.Ordinal).Count() != fields.Length)
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: duplicate capability field {record.SourceCType}");
            c.Append("public sealed class ").Append(caseName).AppendLine(" : SourceValue")
                .AppendLine("{")
                .Append("    public override SourceKey Key => new(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u);");
            foreach (var field in fields)
                c.Append("    public ").Append(HostType(field.CType)).Append(' ')
                    .Append(field.HostName).AppendLine(" { get; }");
            c.Append("    public ").Append(caseName).Append('(')
                .Append(string.Join(", ", fields.Select(field =>
                    $"{HostType(field.CType)} {Parameter(field.HostName)}")))
                .AppendLine(")")
                .AppendLine("    {");
            foreach (var field in fields)
            {
                var parameter = Parameter(field.HostName);
                c.Append("        ").Append(field.HostName).Append(" = ");
                if (field.CType.EndsWith(" *", StringComparison.Ordinal))
                    c.Append(parameter).Append(" is null ? throw new ArgumentNullException(nameof(")
                        .Append(parameter).Append(")) : Array.AsReadOnly(")
                        .Append(parameter).AppendLine(".ToArray());");
                else c.Append(parameter).AppendLine(";");
            }
            foreach (var field in fields.Where(field => field.CType.EndsWith(" *", StringComparison.Ordinal)))
            {
                var countField = fields.SingleOrDefault(candidate => candidate.SourceName == field.Span);
                if (countField is null || HostType(countField.CType) is not ("uint" or "ushort" or "byte"))
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: capability span missing {record.SourceCType}.{field.SourceName}");
                c.Append("        if ((ulong)").Append(field.HostName).Append(".Count != (ulong)")
                    .Append(countField.HostName)
                    .AppendLine(") throw new ArgumentException(\"capability span count mismatch\");");
            }
            c.AppendLine("    }").AppendLine("}").AppendLine();
        }
        c.AppendLine("internal static class GeneratedSourceValueCatalog")
            .AppendLine("{")
            .AppendLine("    private static readonly IReadOnlyDictionary<Type, SourceKey> Keys =")
            .AppendLine("        new Dictionary<Type, SourceKey>")
            .AppendLine("        {");
        foreach (var record in HostProjection.CapabilityRecords(schema))
            c.Append("            [typeof(").Append(record.HostName).Append("Value)] = new(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u),");
        c.AppendLine("        };")
            .AppendLine("    internal static bool TryGet(Type type, out SourceKey key) => Keys.TryGetValue(type, out key);")
            .AppendLine("}")
            .AppendLine("internal static class GeneratedScalarSourceValueFactory")
            .AppendLine("{")
            .AppendLine("    internal static SourceValue Create(SourceKey key, IReadOnlyDictionary<uint, ulong> values)")
            .AppendLine("    {");
        foreach (var record in HostProjection.CapabilityRecords(schema)
            .Where(record => record.Fields.Where(field => field.CType != "os_abi_header")
                .All(field => !HostType(field.CType).StartsWith("IReadOnlyList<", StringComparison.Ordinal))))
        {
            var fields = record.Fields.Where(field => field.CType != "os_abi_header").ToArray();
            c.Append("        if (key == new SourceKey(")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).AppendLine("u))")
                .Append("            return new ").Append(record.HostName).Append("Value(")
                .Append(string.Join(", ", fields.Select(field =>
                {
                    var type = HostType(field.CType);
                    return type == "ulong" ? $"values[{field.Key.FieldId}u]" :
                        $"checked(({type})values[{field.Key.FieldId}u])";
                })))
                .AppendLine(");");
        }
        c.AppendLine("        throw new InvalidDataException($\"OSCFG_SCHEMA_VERSION: unsupported static fact {key}\");")
            .AppendLine("    }")
            .AppendLine("}");
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    private static string HostType(string cType) => cType switch
    {
        "uint8_t" => "byte", "uint16_t" => "ushort", "uint32_t" => "uint",
        "uint64_t" => "ulong", "int32_t" => "int",
        "os_clock_output_id" => "uint",
        "const uint32_t *" or "const os_clock_output_id *" => "IReadOnlyList<uint>",
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported capability field type {cType}")
    };

    private static string Parameter(string hostName) =>
        char.ToLowerInvariant(hostName[0]) + hostName[1..];
}
