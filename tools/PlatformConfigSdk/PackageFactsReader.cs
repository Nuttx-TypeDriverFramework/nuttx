using System.Buffers.Binary;
using System.Globalization;
using System.Text.Json;
using System.Text.RegularExpressions;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record SelectedTargetFacts(TargetCapabilities Target,
    ProductProfileCompiler.SelectedMemoryFacts Memory,
    IReadOnlyList<SelectedClockTemplate> ClockTemplates,
    EffectiveRoleCatalog Roles, SelectedPackageHost? SelectedPackageHost,
    IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
        ProductInterfaceTemplate> InterfaceTemplates);
internal sealed record SelectedPackageFacts(
    PlatformMemoryTopology Memory,
    IReadOnlyList<BindingIdentity> CompiledBindings,
    IReadOnlyDictionary<uint, string?> ExecutionRoutes,
    IReadOnlyList<SelectedInstanceTemplate> Instances,
    IReadOnlyList<SelectedResourceTemplate> Resources,
    IReadOnlyList<SpiChipSelectCapabilities> SpiChipSelects,
    IReadOnlyList<SelectedClockTemplate> ClockTemplates,
    uint ExpectedSiliconPlatformId,
    IReadOnlyList<SourceValue> StaticFacts,
    ProductProfileCompiler.SelectedMemoryFacts MemoryFacts);
internal sealed record SelectedInstanceTemplate(string StableName,
    uint BindingId, string? ParentStableName, string Compatible,
    IReadOnlyList<SourceKey> CapabilityRoots,
    IReadOnlyList<SourceValue> FamilyCaps,
    IReadOnlyList<PlatformResourceRef> RequiredResources,
    IConfigRecord? DefaultRoot);
internal sealed record SelectedResourceTemplate(string StableName,
    ResourceKey Key, string ProviderStableName, uint ProviderIndex,
    uint Flags, string ModuleTarget, string NativeTarget,
    string ProviderHeader, string ProviderRegisterSymbol,
    IConfigRecord? OptionRoot);
internal sealed record SelectedClockTemplate(string StableName,
    SourceKey SourceKey, IConfigRecord Root);
internal sealed record SelectedReportEnvelope(
    ProductProfileCompiler.MemoryReportLimits BootOnly,
    ProductProfileCompiler.MemoryReportLimits Ready,
    ProductProfileCompiler.MemoryReportLimits DynamicMax);
internal sealed record ProductInterfaceRow(InterfaceId InterfaceId,
    ushort InterfaceMajor, ushort InterfaceMinor, uint FamilyId,
    uint BindingId, uint BindingRole, uint ProfileBindingId, uint ProfileRole,
    SourceKey? ProfileRoot, uint AdapterModuleId, uint AdapterBindingId,
    string? ProfileValidatorSymbol, uint BindingFlags);
internal sealed record ProductInterfaceTemplate(uint ModuleId,
    uint PrimaryBindingId, uint PrimaryFamilyId, uint PrimaryRole,
    IReadOnlyList<ProductInterfaceRow> Entries);

// The package file supplies selected instances and typed source values. Record
// fields, units, widths and generated Host types remain owned by AbiSchema.
internal static class PackageFactsReader
{
    internal static SelectedPackageFacts ReadBase(AbiSchema schema,
        ResolvedModuleSet selected, TargetAbiCatalog targetAbi)
    {
        var declarations = HostProjection.FromSourceRecords(schema)
            .ToDictionary(record => record.Key);
        var resourceRefSource = declarations.Values.Single(record =>
            record.SourceCType == "os_platform_resource_ref");
        var resourceIdField = resourceRefSource.Fields.Single(field =>
            field.SourceName == "resource_id");
        var parameterField = resourceRefSource.Fields.Single(field =>
            field.SourceName == "parameter");
        var resourceSource = declarations.Values.Single(record =>
            record.SourceCType == "os_platform_resource");
        var selectedResourceIdField = resourceSource.Fields.Single(field =>
            field.SourceName == "id");
        var selectedProviderIndexField = resourceSource.Fields.Single(field =>
            field.SourceName == "provider_index");
        var selectedFlagsField = resourceSource.Fields.Single(field =>
            field.SourceName == "flags");
        var aliases = Aliases(schema);
        var memoryRows = new List<IMemoryFact>();
        var staticFacts = new List<SourceValue>();
        var instances = new List<SelectedInstanceTemplate>();
        var resources = new List<SelectedResourceTemplate>();
        var spiChipSelects = new List<SpiChipSelectCapabilities>();
        var clockTemplates = new List<SelectedClockTemplate>();
        var hooks = new List<uint>();
        var seenStableNames = new HashSet<string>(StringComparer.Ordinal);
        uint? siliconId = null;
        SelectedReportEnvelope? report = null;
        var siliconField = Role(schema, "SiliconPlatformId").Field;
        var hookField = Role(schema, "MemoryHookId").Field;

        foreach (var module in selected.Modules)
        {
            var moduleRoot = Path.GetDirectoryName(module.MetadataPath)!;
            var path = Path.Combine(moduleRoot, module.Definition.SchemaDir,
                "target-instances.json");
            using var document = JsonDocument.Parse(File.ReadAllBytes(path));
            var root = document.RootElement;
            if (root.GetProperty("formatVersion").GetUInt32() != 1 ||
                root.GetProperty("moduleTarget").GetString() !=
                    module.Definition.Target ||
                (root.TryGetProperty("moduleVersion", out var factsVersion) &&
                    factsVersion.GetString() != module.Definition.Version) ||
                module.Definition.Kind == "DRIVER" &&
                    !root.TryGetProperty("moduleVersion", out _))
                throw Bad($"selected facts owner differs: {path}");

            var instanceRows = root.GetProperty("instances");
            if (instanceRows.ValueKind != JsonValueKind.Array)
                throw Bad($"selected instances must be an array: {path}");
            foreach (var instance in instanceRows.EnumerateArray())
            {
                var stableName = instance.GetProperty("stableName").GetString() ?? "";
                var bindingId = instance.GetProperty("bindingId").GetUInt32();
                var parent = instance.TryGetProperty("parentStableName", out var parentValue) &&
                    parentValue.ValueKind != JsonValueKind.Null ? parentValue.GetString() : null;
                var compatible = instance.GetProperty("compatible").GetString() ?? "";
                var refs = instance.GetProperty("requiredResources");
                var caps = instance.GetProperty("capabilityFacts");
                var limits = instance.GetProperty("claimLimits");
                var binding = module.SelectedBindings.SingleOrDefault(item =>
                    item.BindingId == bindingId);
                if (stableName.Length == 0 || compatible.Length == 0 ||
                    !seenStableNames.Add(stableName) || binding is null ||
                    refs.ValueKind != JsonValueKind.Array ||
                    caps.ValueKind != JsonValueKind.Array ||
                    limits.ValueKind != JsonValueKind.Array ||
                    parent == stableName)
                    throw Bad($"invalid selected compiled instance {stableName}");
                var roles = GeneratedClaimRoleCatalog.ForBinding(bindingId);
                if (roles.Any(role => role.SchemaMajor != binding.SchemaMajor ||
                    role.SchemaMinor > binding.SchemaMinor))
                    throw Bad($"selected claim role version differs {stableName}");
                var allowed = new Dictionary<string, (uint Min, uint Max)>(
                    StringComparer.Ordinal);
                foreach (var limit in limits.EnumerateArray())
                {
                    var token = limit.GetProperty("roleToken").GetString() ?? "";
                    var min = limit.GetProperty("minCount").GetUInt32();
                    var max = limit.GetProperty("maxCount").GetUInt32();
                    if (GeneratedClaimRoleCatalog.Find(bindingId, token) is null ||
                        min > max || !allowed.TryAdd(token, (min, max)))
                        throw Bad($"invalid selected claim limit {stableName}:{token}");
                }
                if (!roles.Select(role => role.Name).ToHashSet(StringComparer.Ordinal)
                    .SetEquals(allowed.Keys))
                    throw Bad($"incomplete selected claim limits {stableName}");
                var requiredResources = new List<PlatformResourceRef>();
                var seenRefs = new HashSet<(uint Role, uint Kind, uint Id)>();
                foreach (var claim in refs.EnumerateArray())
                {
                    var token = claim.GetProperty("roleToken").GetString() ?? "";
                    var claimName = claim.GetProperty("stableName").GetString() ?? "";
                    var role = GeneratedClaimRoleCatalog.Find(bindingId, token);
                    if (role is null || claimName.Length == 0 ||
                        !seenStableNames.Add(claimName))
                        throw Bad($"unknown selected resource role {stableName}:{token}");
                    var id = claim.GetProperty("resourceId");
                    var parameter = claim.GetProperty("parameter");
                    if (FieldKey(id.GetProperty("sourceFieldKey")) != resourceIdField.Key ||
                        FieldKey(parameter.GetProperty("sourceFieldKey")) != parameterField.Key)
                        throw Bad($"selected resource field differs {stableName}:{token}");
                    var rawId = Value(id.GetProperty("value"), resourceIdField,
                        module, moduleRoot, claimName, bindingId, targetAbi, aliases);
                    var rawParameter = Value(parameter.GetProperty("value"), parameterField,
                        module, moduleRoot, claimName, bindingId, targetAbi, aliases);
                    if (rawId is 0 or > uint.MaxValue || rawParameter > uint.MaxValue ||
                        role.ConstraintSource == ClaimConstraintSource.DMA_SELECTED_POLICY &&
                            rawParameter != 0 ||
                        !seenRefs.Add((role.WireRole, role.ResourceKind, (uint)rawId)))
                        throw Bad($"invalid selected resource ref {stableName}:{token}");
                    requiredResources.Add(new PlatformResourceRef
                    {
                        Kind = role.ResourceKind, ResourceId = (uint)rawId,
                        Role = role.WireRole, Parameter = (uint)rawParameter
                    });
                }
                foreach (var role in roles)
                {
                    var count = requiredResources.Count(reference =>
                        reference.Role == role.WireRole);
                    var (min, max) = allowed[role.Name];
                    if (count < min || count > max)
                        throw Bad($"selected resource count differs {stableName}:{role.Name}");
                }
                foreach (var reference in requiredResources)
                    ConfigRecordGuard.Freeze(reference);
                var capabilityValues = new List<SourceValue>();
                foreach (var capability in caps.EnumerateArray())
                {
                    var capabilityName = capability.GetProperty("stableName").GetString() ?? "";
                    var entries = capability.GetProperty("fields").EnumerateArray().ToArray();
                    if (capabilityName.Length == 0 || entries.Length == 0 ||
                        !seenStableNames.Add(capabilityName))
                        throw Bad($"invalid selected capability row {stableName}");
                    var key = FieldKey(entries[0].GetProperty("sourceFieldKey")).Record;
                    if (!binding.CapacityRoots.Contains(key) ||
                        !declarations.TryGetValue(key, out var source) ||
                        source.CatalogClass != "CAPABILITY" ||
                        entries.Any(entry => FieldKey(entry.GetProperty("sourceFieldKey")).Record != key))
                        throw Bad($"unknown selected capability root {stableName}:{key}");
                    var values = Values(entries, source, module, moduleRoot,
                        capabilityName, targetAbi, aliases, bindingId);
                    Complete(source, values, excludeAbi: true);
                    capabilityValues.Add(GeneratedScalarSourceValueFactory.Create(key, values));
                }
                if (capabilityValues.Select(value => value.Key).Distinct().Count() !=
                    capabilityValues.Count ||
                    !binding.CapacityRoots.ToHashSet().SetEquals(
                        capabilityValues.Select(value => value.Key)))
                    throw Bad($"incomplete selected capability roots {stableName}");
                var defaultRoot = instance.TryGetProperty("defaultTemplate", out var template) ?
                    DefaultTree(template, binding.InputRoot, declarations,
                        module, moduleRoot, stableName, bindingId,
                        targetAbi, aliases,
                        seenStableNames) : null;
                if (defaultRoot is not null) FreezeTree(defaultRoot);
                instances.Add(new(stableName, bindingId, parent, compatible,
                    binding.CapacityRoots, capabilityValues,
                    requiredResources, defaultRoot));
            }
            if (root.TryGetProperty("spiChipSelects", out var chipSelectRows))
            {
                if (module.Definition.Kind != "BOARD" ||
                    chipSelectRows.ValueKind != JsonValueKind.Array)
                    throw Bad("SPI chip-select facts must belong to selected Board");
                var declaration = declarations[new SourceKey(0, 2130)];
                foreach (var chipSelect in chipSelectRows.EnumerateArray())
                {
                    var name = chipSelect.GetProperty("stableName").GetString() ?? "";
                    var controller = chipSelect.GetProperty("controllerStableName").GetString() ?? "";
                    if (name.Length == 0 || controller.Length == 0 ||
                        !seenStableNames.Add(name))
                        throw Bad("duplicate or incomplete selected SPI chip-select");
                    var entries = chipSelect.GetProperty("fields").EnumerateArray().ToArray();
                    if (entries.Length != declaration.Fields.Count ||
                        entries.Any(item => item.GetProperty("value")
                            .GetProperty("kind").GetString() != "nativeScalarRef"))
                        throw Bad("SPI chip-select fields require native scalar probes");
                    var values = Values(entries, declaration, module, moduleRoot,
                        name, targetAbi, aliases);
                    Complete(declaration, values, excludeAbi: false);
                    var macroNames = entries.ToDictionary(item =>
                        FieldKey(item.GetProperty("sourceFieldKey")).FieldId,
                        item => item.GetProperty("value").GetProperty("macro")
                            .GetString() ?? "");
                    var nativeHeaders = entries.Select(item =>
                        Path.GetFullPath(Path.Combine(moduleRoot,
                            item.GetProperty("value").GetProperty("header")
                                .GetString() ?? "")))
                        .Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
                    if (nativeHeaders.Length != 1 ||
                        macroNames.Values.Any(value => value.Length == 0))
                        throw Bad("SPI chip-select fields lack one native fact header");
                    uint Field(uint id) => checked((uint)values[id]);
                    var selectedCs = new SpiChipSelectCapabilities(
                        module.Definition.Target, module.Definition.Version,
                        name, controller, Field(1), Field(2), Field(3),
                        Field(4), Field(5), Field(6), Field(7), Field(8), Field(9),
                        path, nativeHeaders[0], macroNames);
                    if (selectedCs.Selector == 0 || selectedCs.Kind != 2 ||
                        selectedCs.PinProviderResourceId == 0 ||
                        selectedCs.ActiveLevel > 1 ||
                        selectedCs.ModeMask == 0 || selectedCs.WordBits == 0 ||
                        selectedCs.ExecutionMask == 0 || selectedCs.MaxRateHz == 0)
                        throw Bad($"invalid selected SPI chip-select {name}");
                    spiChipSelects.Add(selectedCs);
                }
            }
            foreach (var fact in root.GetProperty("facts").EnumerateArray())
            {
                var stableName = fact.GetProperty("stableName").GetString() ?? "";
                if (stableName.Length == 0 || !seenStableNames.Add(stableName))
                    throw Bad($"duplicate selected fact stableName: {stableName}");
                var entries = fact.GetProperty("fields").EnumerateArray().ToArray();
                if (entries.Length == 0) throw Bad($"empty selected fact: {stableName}");
                var first = FieldKey(entries[0].GetProperty("sourceFieldKey"));
                if (!declarations.TryGetValue(first.Record, out var source) ||
                    entries.Any(entry => FieldKey(entry.GetProperty("sourceFieldKey")).Record != first.Record))
                    throw Bad($"mixed or unknown source record: {stableName}");
                var values = Values(entries, source, module,
                    moduleRoot, stableName, targetAbi, aliases);
                if (first.Record == siliconField.Record)
                {
                    if (values.Count != 1 || !values.TryGetValue(siliconField.FieldId,
                        out var raw) || raw is 0 or > uint.MaxValue ||
                        siliconId is not null)
                        throw Bad("missing or duplicate static silicon platform ID");
                    siliconId = (uint)raw;
                }
                else if (source.CatalogClass.StartsWith("MEMORY_", StringComparison.Ordinal))
                {
                    Complete(source, values, excludeAbi: false);
                    memoryRows.Add(GeneratedTargetFactFactory.CreateMemory(
                        source.Key, values, _ => null));
                }
                else if (source.CatalogClass == "CAPABILITY" &&
                    source.RecordClass == "input_default")
                {
                    Complete(source, values, excludeAbi: true);
                    staticFacts.Add(GeneratedScalarSourceValueFactory.Create(
                        source.Key, values));
                }
                else throw Bad($"source record is not a static target fact: {source.Key}");
            }

            if (root.TryGetProperty("resources", out var resourceRows))
            {
                if (resourceRows.ValueKind != JsonValueKind.Array)
                    throw Bad($"invalid selected resource table: {path}");
                foreach (var row in resourceRows.EnumerateArray())
                {
                    var stableName = row.GetProperty("stableName").GetString() ?? "";
                    var providerName = row.GetProperty("providerStableName").GetString() ?? "";
                    var providerHeader = row.GetProperty("providerHeader").GetString() ?? "";
                    var providerSymbol = row.GetProperty("providerRegisterSymbol").GetString() ?? "";
                    var resourceConstant = row.GetProperty("resourceConstant").GetString() ?? "";
                    var kind = schema.ResourceKindBindings.SingleOrDefault(item =>
                        item.ResourceConstant == resourceConstant);
                    if (stableName.Length == 0 || providerName.Length == 0 ||
                        providerHeader.Length == 0 ||
                        !Regex.IsMatch(providerSymbol, "^[A-Za-z_][A-Za-z0-9_]*$") ||
                        Path.IsPathRooted(providerHeader) ||
                        providerHeader.Replace('\\', '/').Split('/').Any(part =>
                            part is "" or "." or "..") ||
                        !seenStableNames.Add(stableName) || kind is null)
                        throw Bad($"invalid selected resource identity {stableName}");
                    ulong ReadResourceField(string name, SourceFieldProjection sourceField)
                    {
                        var selectedField = row.GetProperty(name);
                        if (FieldKey(selectedField.GetProperty("sourceFieldKey")) != sourceField.Key)
                            throw Bad($"selected resource field differs {stableName}:{name}");
                        return Value(selectedField.GetProperty("value"), sourceField,
                            module, moduleRoot, stableName, null, targetAbi, aliases);
                    }
                    var id = ReadResourceField("resourceId", selectedResourceIdField);
                    var index = ReadResourceField("providerIndex", selectedProviderIndexField);
                    var flags = ReadResourceField("flags", selectedFlagsField);
                    if (id is 0 or > uint.MaxValue || index > uint.MaxValue ||
                        flags > uint.MaxValue)
                        throw Bad($"invalid selected resource values {stableName}");
                    IConfigRecord? optionRoot = null;
                    if (kind.BindingId is uint optionBindingId)
                    {
                        var optionSource = declarations.Values.Single(source =>
                            source.RootInput?.BindingId == optionBindingId);
                        optionRoot = row.TryGetProperty("optionTemplate", out var option) ?
                            DefaultTree(option, optionSource.Key, declarations,
                                module, moduleRoot, stableName,
                                optionBindingId, targetAbi, aliases,
                                seenStableNames) :
                            GeneratedRecordCatalog.CreateRoot(optionSource.Key);
                        FreezeTree(optionRoot);
                    }
                    else if (row.TryGetProperty("optionTemplate", out _))
                        throw Bad($"clock resource cannot carry RESOURCE option {stableName}");
                    resources.Add(new(stableName,
                        new ResourceKey(kind.ResourceKind, new ResourceId((uint)id)),
                        providerName, (uint)index, (uint)flags,
                        module.Definition.Target, module.Definition.NativeTarget,
                        providerHeader, providerSymbol, optionRoot));
                }
            }

            if (root.TryGetProperty("clockTemplates", out var clockRows))
            {
                if (clockRows.ValueKind != JsonValueKind.Array)
                    throw Bad($"invalid selected clock template table: {path}");
                foreach (var clock in clockRows.EnumerateArray())
                {
                    var keyValue = clock.GetProperty("sourceKey");
                    var key = new SourceKey(
                        keyValue.GetProperty("namespaceBindingId").GetUInt32(),
                        keyValue.GetProperty("recordId").GetUInt32());
                    var declared = declarations.GetValueOrDefault(key);
                    if (declared is null || declared.RootInput is not { } clockRoot ||
                        clockRoot.OptionKind != schema.OptionKinds["CLOCK_PLAN"] &&
                        clockRoot.OptionKind != schema.OptionKinds["CLOCK_OUTPUT"] ||
                        schema.BindingCatalog.Core.All(binding =>
                            binding.Id != clockRoot.BindingId ||
                            binding.OptionsType != declared.SourceCType))
                        throw Bad($"invalid selected clock root {key}");
                    var template = DefaultTree(clock, key, declarations,
                        module, moduleRoot, module.Definition.Target,
                        clockRoot.BindingId,
                        targetAbi, aliases, seenStableNames);
                    FreezeTree(template);
                    var stableName = clock.GetProperty("stableName").GetString()!;
                    clockTemplates.Add(new(stableName, key, template));
                }
            }

            if (!root.TryGetProperty("memoryHooks", out var hookArray) ||
                hookArray.ValueKind != JsonValueKind.Array)
                throw Bad($"missing selected hook closure: {path}");
            foreach (var hook in hookArray.EnumerateArray())
            {
                var stableName = hook.GetProperty("stableName").GetString() ?? "";
                if (stableName.Length == 0 || !seenStableNames.Add(stableName) ||
                    FieldKey(hook.GetProperty("sourceFieldKey")) != hookField)
                    throw Bad("invalid selected memory hook identity");
                var source = declarations[hookField.Record];
                var field = source.Fields.Single(item => item.Key == hookField);
                var value = Value(hook.GetProperty("value"), field,
                    module, moduleRoot, stableName, null, targetAbi, aliases);
                if (value is 0 or > uint.MaxValue || hooks.Contains((uint)value))
                    throw Bad("duplicate or zero selected memory hook ID");
                hooks.Add((uint)value);
            }

            if (root.TryGetProperty("reportEnvelope", out var envelope))
            {
                if (report is not null)
                    throw Bad("more than one selected report envelope");
                report = Envelope(schema, envelope, module, moduleRoot,
                    targetAbi, aliases, seenStableNames);
            }
        }

        if (siliconId is null || report is null ||
            hooks.Count > Role(schema, "MemoryHookId").MaximumCount)
            throw Bad("incomplete selected silicon/memory envelope");
        if (resources.GroupBy(item => item.Key).Any(group => group.Count() != 1) ||
            instances.SelectMany(instance => instance.RequiredResources)
                .Any(reference => !resources.Any(resource =>
                    resource.Key.Kind == reference.Kind &&
                    resource.Key.Id.Value == reference.ResourceId)) ||
            spiChipSelects.Any(item =>
                !instances.Any(instance => instance.StableName ==
                    item.ControllerStableName) ||
                resources.Count(resource =>
                    resource.Key.Kind == (uint)PlatformResourceKind.PinState &&
                    resource.Key.Id.Value == item.PinProviderResourceId) != 1) ||
            spiChipSelects.GroupBy(item => (item.ControllerStableName,
                item.Selector)).Any(group => group.Count() != 1) ||
            spiChipSelects.GroupBy(item => (item.PinProviderResourceId,
                item.PinId)).Any(group => group.Count() != 1))
            throw Bad("selected resource reference lacks unique resource fact");

        var regions = memoryRows.OfType<MemoryRegionDesc>()
            .OrderBy(item => item.Id).ToArray();
        var masters = memoryRows.OfType<BusMasterDesc>()
            .OrderBy(item => item.Id).ToArray();
        var views = memoryRows.OfType<MasterAddressView>()
            .OrderBy(item => item.Id).ToArray();
        var edges = memoryRows.OfType<MasterRegionEdge>()
            .OrderBy(item => item.MasterId).ThenBy(item => item.ViewId).ToArray();
        var reservations = memoryRows.OfType<MemoryReservation>()
            .OrderBy(item => item.Id).ToArray();
        var paths = memoryRows.OfType<TransportPathDesc>()
            .OrderBy(item => item.Id).ToArray();
        if (regions.GroupBy(item => item.Id).Any(group => group.Count() != 1) ||
            masters.GroupBy(item => item.Id).Any(group => group.Count() != 1) ||
            views.GroupBy(item => item.Id).Any(group => group.Count() != 1) ||
            views.Any(view => !regions.Any(region => region.Id == view.BackingId &&
                view.BackingOffset <= region.Length &&
                view.Length <= region.Length - view.BackingOffset) ||
                !masters.Any(master => master.Id == view.MasterId)) ||
            edges.Any(edge => !views.Any(view => view.Id == edge.ViewId &&
                view.MasterId == edge.MasterId)) ||
            paths.Length != 0)
            throw Bad("invalid or incomplete selected memory topology");

        var memory = new PlatformMemoryTopology(regions, masters, views,
            edges, reservations, paths, Array.Empty<SourceValue>());
        var bindings = selected.Modules.SelectMany(module =>
            module.SelectedBindings.Select(binding => new BindingIdentity(
                binding.BindingId, binding.SchemaMajor, binding.SchemaMinor,
                binding.FamilyId, binding.BindingRole, binding.OptionKind,
                new[] { binding.InputRoot }, module.Definition.Target,
                module.Definition.Version, module.Definition.NativeTarget,
                binding.AdapterSymbol))).ToArray();
        var executionRoutes = selected.Modules.SelectMany(module =>
            module.SelectedBindings).ToDictionary(binding => binding.BindingId,
            binding => binding.ExecutionRoute);
        var dmaResourceKind = schema.ResourceKindBindings.Single(item =>
            item.ResourceConstant == "OS_RESOURCE_DMA_ROUTE").ResourceKind;
        var memoryFacts = new ProductProfileCompiler.SelectedMemoryFacts(
            regions.Length != 0,
            resources.Any(resource => resource.Key.Kind == dmaResourceKind),
            hooks.Order().ToArray(),
            report.BootOnly, report.Ready, report.DynamicMax,
            regions.Select(region => new BackingWindow(region.Id,
                region.Length)).ToArray(),
            reservations.Select(item => new BackingReservation(item.BackingId,
                item.Offset, item.Length, false)).ToArray(),
            Array.Empty<PathConstraint>());
        return new(memory, bindings, executionRoutes, instances, resources,
            spiChipSelects, clockTemplates,
            siliconId.Value,
            staticFacts, memoryFacts);
    }

    private static IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
        ProductInterfaceTemplate> ReadInterfaceTemplates(AbiSchema schema,
        string path, IReadOnlyList<BindingIdentity> selectedBindings,
        IReadOnlyDictionary<uint, string?> executionRoutes)
    {
        if (!Path.IsPathFullyQualified(path) || !File.Exists(path))
            throw Bad($"selected product interface manifest is missing: {path}");
        using var document = JsonDocument.Parse(File.ReadAllBytes(path));
        var root = document.RootElement;
        if (root.GetProperty("formatVersion").GetUInt32() != 1)
            throw Bad("unsupported product interface manifest version");
        var forwardedFlag = schema.Headers.Single(header =>
            header.Path == "include/nuttx/typed/platform.h")
            .Constants["OS_PLATFORM_BINDING_FLAG_FORWARDED"];
        var rows = root.GetProperty("entries").EnumerateArray().Select(item =>
        {
            var hex = item.GetProperty("interfaceIdHex").GetString() ?? "";
            if (!Regex.IsMatch(hex, "^[0-9a-fA-F]{32}$"))
                throw Bad("invalid product interface ID literal");
            var bytes = Convert.FromHexString(hex);
            var profileBinding = item.GetProperty("profileBindingId").GetUInt32();
            var profileRole = item.GetProperty("profileRole").GetUInt32();
            var profileNamespace = item.GetProperty("profileNamespaceBindingId").GetUInt32();
            var profileRecord = item.GetProperty("profileRecordId").GetUInt32();
            var emptyProfile = profileBinding == 0 && profileRole == 0 &&
                profileNamespace == 0 && profileRecord == 0;
            if (!emptyProfile && (profileBinding == 0 || profileRole == 0 ||
                profileRecord == 0))
                throw Bad("partial product interface profile tuple");
            var validator = item.TryGetProperty("profileValidatorSymbol", out var symbol) &&
                symbol.ValueKind != JsonValueKind.Null ? symbol.GetString() : null;
            if (validator is not null &&
                !Regex.IsMatch(validator, "^[A-Za-z_][A-Za-z0-9_]*$"))
                throw Bad("invalid product profile validator symbol");
            var major = checked((ushort)item.GetProperty("interfaceMajor").GetUInt32());
            var minor = checked((ushort)item.GetProperty("interfaceMinor").GetUInt32());
            if (major == 0 || item.GetProperty("familyId").GetUInt32() == 0 ||
                item.GetProperty("bindingId").GetUInt32() == 0 ||
                item.GetProperty("bindingRole").GetUInt32() == 0 ||
                item.GetProperty("adapterModuleId").GetUInt32() == 0 ||
                item.GetProperty("adapterBindingId").GetUInt32() == 0 ||
                !schema.Interfaces.Any(identity => identity.Bytes.SequenceEqual(bytes)))
                throw Bad("invalid product interface row");
            return new ProductInterfaceRow(new(
                BinaryPrimitives.ReadUInt64BigEndian(bytes.AsSpan(0, 8)),
                BinaryPrimitives.ReadUInt64BigEndian(bytes.AsSpan(8, 8))),
                major, minor, item.GetProperty("familyId").GetUInt32(),
                item.GetProperty("bindingId").GetUInt32(),
                item.GetProperty("bindingRole").GetUInt32(),
                profileBinding, profileRole,
                emptyProfile ? null : new(profileNamespace, profileRecord),
                item.GetProperty("adapterModuleId").GetUInt32(),
                item.GetProperty("adapterBindingId").GetUInt32(), validator,
                item.TryGetProperty("bindingFlags", out var flags) ?
                    flags.GetUInt32() : 0);
        }).ToArray();
        var templates = new List<ProductInterfaceTemplate>();
        uint next = 0;
        (uint ModuleId, uint BindingId, uint FamilyId, uint Role)? prior = null;
        foreach (var item in root.GetProperty("indices").EnumerateArray())
        {
            var module = item.GetProperty("moduleId").GetUInt32();
            var binding = item.GetProperty("primaryBindingId").GetUInt32();
            var family = item.GetProperty("primaryFamilyId").GetUInt32();
            var role = item.GetProperty("primaryRole").GetUInt32();
            var first = item.GetProperty("first").GetUInt32();
            var count = item.GetProperty("count").GetUInt32();
            var key = (module, binding, family, role);
            if (module == 0 || binding == 0 || family == 0 || role == 0 ||
                prior is { } previous &&
                    Comparer<(uint ModuleId, uint BindingId, uint FamilyId,
                        uint Role)>.Default.Compare(key, previous) <= 0 ||
                first != next || first > (uint)rows.Length ||
                count > (uint)rows.Length - first)
                throw Bad("invalid product interface template index");
            var slice = rows.Skip(checked((int)first)).Take(checked((int)count)).ToArray();
            if (slice.Any(row => row.FamilyId != family ||
                    row.BindingId != binding || row.BindingRole != role ||
                    row.AdapterModuleId != module || row.AdapterBindingId != binding) ||
                slice.Zip(slice.Skip(1)).Any(pair =>
                    pair.First.InterfaceId.High > pair.Second.InterfaceId.High ||
                    pair.First.InterfaceId.High == pair.Second.InterfaceId.High &&
                    pair.First.InterfaceId.Low >= pair.Second.InterfaceId.Low))
                throw Bad("product interface rows differ from template index");
            templates.Add(new(module, binding, family, role, slice));
            next = checked(next + count);
            prior = key;
        }
        if (next != (uint)rows.Length)
            throw Bad("unindexed product interface row");
        var packageCount = root.GetProperty("selectedPackageCount").GetUInt32();
        if (packageCount > 1 ||
            (uint)templates.Count !=
                checked((uint)schema.CompiledInterfaceTemplates.Count + packageCount))
            throw Bad("selected package interface count differs from manifest");
        foreach (var core in schema.CompiledInterfaceTemplates)
        {
            var selected = templates.SingleOrDefault(template =>
                template.ModuleId == core.ModuleId &&
                template.PrimaryBindingId == core.PrimaryBindingId &&
                template.PrimaryFamilyId == core.PrimaryFamilyId &&
                template.PrimaryRole == core.PrimaryRole);
            if (selected is null || selected.Entries.Count != core.Entries.Count ||
                selected.Entries.Zip(core.Entries).Any(pair =>
                {
                    var row = pair.First;
                    var expected = pair.Second;
                    return row.InterfaceId != new InterfaceId(
                            BinaryPrimitives.ReadUInt64BigEndian(expected.InterfaceId.AsSpan(0, 8)),
                            BinaryPrimitives.ReadUInt64BigEndian(expected.InterfaceId.AsSpan(8, 8))) ||
                        row.InterfaceMajor != expected.InterfaceMajor ||
                        row.InterfaceMinor != expected.InterfaceMinor ||
                        row.FamilyId != expected.FamilyId ||
                        row.BindingId != expected.BindingId ||
                        row.BindingRole != expected.BindingRole ||
                        row.ProfileBindingId != expected.ProfileBindingId ||
                        row.ProfileRole != expected.ProfileRole ||
                        row.ProfileRoot != expected.ProfileRoot ||
                        row.AdapterModuleId != expected.AdapterModuleId ||
                        row.AdapterBindingId != expected.AdapterBindingId ||
                        row.BindingFlags != 0;
                }))
                throw Bad($"selected core interface template differs {core.PrimaryBindingId}");
        }
        foreach (var template in templates.Where(template =>
            schema.CompiledInterfaceTemplates.All(core =>
                core.ModuleId != template.ModuleId ||
                core.PrimaryBindingId != template.PrimaryBindingId ||
                core.PrimaryFamilyId != template.PrimaryFamilyId ||
                core.PrimaryRole != template.PrimaryRole)))
        {
            var selected = selectedBindings.SingleOrDefault(binding =>
                binding.BindingId == template.PrimaryBindingId &&
                binding.FamilyId == template.PrimaryFamilyId &&
                binding.BindingRole == template.PrimaryRole);
            if (selected is null || selected.InputRoots.Count != 1 ||
                template.Entries.Count == 0 || template.Entries.Any(row =>
                    row.ProfileRoot != selected.InputRoots[0] ||
                    row.ProfileBindingId != selected.BindingId ||
                    row.ProfileRole != selected.BindingRole ||
                    row.BindingFlags != (executionRoutes.GetValueOrDefault(
                        selected.BindingId) == "FORWARDED" ?
                        forwardedFlag : 0) ||
                    row.ProfileValidatorSymbol is not { Length: > 0 }))
                throw Bad($"unsupported selected package interface {template.PrimaryBindingId}");
        }
        if (templates.GroupBy(item => (item.PrimaryFamilyId,
                item.PrimaryBindingId, item.PrimaryRole)).Any(group => group.Count() != 1))
            throw Bad("ambiguous selected interface binding owner");
        return templates.ToDictionary(item => (item.PrimaryFamilyId,
            item.PrimaryBindingId, item.PrimaryRole));
    }

    internal static SelectedTargetFacts BuildTarget(AbiSchema schema,
        SelectedPackageFacts source, TargetIdentity target,
        CapabilityProvenance provenance, ResourceBudgets budgets,
        IReadOnlyList<BindingIdentity> compiledBindings,
        string coreValidatorModuleTarget, string productInterfaceManifestPath,
        ResolvedModuleSet modules,
        IReadOnlyList<GeneratedPackageBinding> requestedPackages)
    {
        if (compiledBindings.Select(item => item.BindingId).Distinct().Count() !=
            compiledBindings.Count ||
            source.CompiledBindings.Any(package => !compiledBindings.Any(item =>
                item.BindingId == package.BindingId &&
                item.ModuleTarget == package.ModuleTarget &&
                item.AdapterSymbol == package.AdapterSymbol)))
            throw Bad("selected compiled binding catalog differs from package pins");
        if (coreValidatorModuleTarget.Length == 0)
            throw Bad("missing selected core validator module");
        var roots = HostProjection.InputRoots(schema).ToDictionary(item => item.Key);
        IReadOnlyDictionary<(uint FamilyId, uint BindingId, uint Role),
            ProductInterfaceTemplate> interfaceTemplates;
        try
        {
            interfaceTemplates = ReadInterfaceTemplates(schema,
                productInterfaceManifestPath, source.CompiledBindings,
                source.ExecutionRoutes);
        }
        catch (Exception error) when (error is JsonException or KeyNotFoundException or
            InvalidOperationException or FormatException or OverflowException)
        {
            throw Bad($"invalid selected product interface manifest: {error.Message}");
        }
        SelectedPackageHost? packageHost;
        try
        {
            packageHost = SelectedPackageHostReader.Read(schema, modules,
                compiledBindings, interfaceTemplates, productInterfaceManifestPath,
                requestedPackages);
        }
        catch (Exception error) when (error is JsonException or
            KeyNotFoundException or InvalidOperationException or
            FormatException or OverflowException or ArgumentException)
        {
            throw Bad($"invalid selected package Host projection: {error.Message}");
        }
        var roles = new EffectiveRoleCatalog(packageHost?.Role);
        var devices = new Dictionary<string, DeviceCapabilities>(StringComparer.Ordinal);
        var identities = new Dictionary<string, DeviceIdentity>(StringComparer.Ordinal);
        if (!roles.TryMatchBinding(0, 0, 0, false,
            out var providerRole))
            throw Bad("missing compiled platform provider role");
        foreach (var provider in source.Resources.GroupBy(item =>
            item.ProviderStableName, StringComparer.Ordinal))
        {
            var first = provider.First();
            if (provider.Any(item => item.ModuleTarget != first.ModuleTarget ||
                item.NativeTarget != first.NativeTarget ||
                item.ProviderRegisterSymbol != first.ProviderRegisterSymbol ||
                item.ProviderHeader != first.ProviderHeader))
                throw Bad($"inconsistent selected provider {provider.Key}");
            var identity = new DeviceIdentity(target, provider.Key, 0, 0, 0,
                providerRole.Token);
            identities.Add(provider.Key, identity);
            devices.Add(provider.Key, new DeviceCapabilities(identity, null,
                Array.Empty<PlatformResourceRef>(), Array.Empty<DefaultTemplate>(),
                Array.Empty<SourceValue>(), Array.Empty<CompiledInterface>(),
                string.Empty, 0, 0));
        }
        foreach (var instance in source.Instances)
        {
            var binding = compiledBindings.Single(item => item.BindingId == instance.BindingId);
            if (!roles.TryMatchBinding(binding.FamilyId,
                binding.BindingId, binding.BindingRole,
                instance.ParentStableName is not null, out var role))
                throw Bad($"missing compiled instance role {instance.StableName}");
            identities.Add(instance.StableName, new DeviceIdentity(target,
                instance.StableName, binding.FamilyId, binding.BindingId,
                binding.BindingRole, role.Token));
        }
        foreach (var instance in source.Instances)
        {
            var identity = identities[instance.StableName];
            var binding = compiledBindings.Single(item => item.BindingId == instance.BindingId);
            DeviceIdentity? parent = null;
            if (instance.ParentStableName is not null &&
                (!identities.TryGetValue(instance.ParentStableName, out parent) ||
                parent.Target != target))
                throw Bad($"missing compiled instance parent {instance.StableName}");
            if (binding.InputRoots.Count != 1 ||
                !interfaceTemplates.TryGetValue((binding.FamilyId,
                    binding.BindingId, binding.BindingRole), out var selectedTemplate))
                throw Bad($"unsupported compiled interface template {instance.StableName}");
            if (roots.TryGetValue(binding.InputRoots[0], out var bindingRoot) &&
                (bindingRoot.RootInput is null ||
                 bindingRoot.RootInput.OptionKind != binding.OptionKind ||
                 bindingRoot.RootInput.SchemaMajor != binding.SchemaMajor ||
                 bindingRoot.RootInput.SchemaMinor > binding.SchemaMinor))
                throw Bad($"invalid compiled default {instance.StableName}");
            var defaultRoot = instance.DefaultRoot;
            if (defaultRoot is not null &&
                (defaultRoot is not IConfigRecordIdentity identified ||
                 identified.SourceKey != binding.InputRoots[0]))
                throw Bad($"selected default root differs {instance.StableName}");
            DefaultTemplate[] templates = defaultRoot is null ?
                Array.Empty<DefaultTemplate>() :
                [new DefaultTemplate(binding.BindingRole, binding,
                    defaultRoot)];
            var interfaces = selectedTemplate.Entries.Select(row =>
            {
                ValidatorOwner? validator = null;
                if (row.ProfileRoot is SourceKey key)
                {
                    if (roots.TryGetValue(key, out var coreRoot) &&
                        coreRoot.RootInput is { } rootInput)
                        validator = new(coreValidatorModuleTarget,
                            rootInput.ValidatorSymbol);
                    else if (key == binding.InputRoots[0] &&
                        row.ProfileValidatorSymbol is { Length: > 0 } symbol)
                        validator = new(binding.ModuleTarget, symbol);
                    else throw Bad($"unsupported interface profile {instance.StableName}");
                }
                return new CompiledInterface(row.InterfaceId,
                    row.InterfaceMajor, row.InterfaceMinor, row.FamilyId,
                    row.BindingId, row.BindingRole, identity.ConnectionRole,
                    row.ProfileRoot, row.ProfileBindingId, row.ProfileRole,
                    validator!, instance.CapabilityRoots, binding.AdapterSymbol);
            }).ToArray();
            devices.Add(instance.StableName, new DeviceCapabilities(identity,
                parent, instance.RequiredResources, templates,
                instance.FamilyCaps, interfaces, instance.Compatible, 0, 0));
        }
        var resources = new Dictionary<ResourceKey, ResourceCapabilities>();
        foreach (var selectedResource in source.Resources)
        {
            var kind = schema.ResourceKindBindings.Single(item =>
                item.ResourceKind == selectedResource.Key.Kind);
            BindingIdentity? optionBinding = null;
            if (kind.BindingId is uint bindingId)
            {
                optionBinding = compiledBindings.SingleOrDefault(item =>
                    item.BindingId == bindingId &&
                    item.OptionKind == schema.OptionKinds["RESOURCE"]);
                if (optionBinding is null)
                    throw Bad($"resource option binding is not compiled {selectedResource.Key}");
            }
            else if (kind.ResourceConstant != "OS_RESOURCE_CLOCK")
                throw Bad($"non-clock resource has no option binding {selectedResource.Key}");
            if (!identities.TryGetValue(selectedResource.ProviderStableName,
                out var providerIdentity) || providerIdentity.FamilyId != 0)
                throw Bad($"resource provider is not selected {selectedResource.Key}");
            if (!resources.TryAdd(selectedResource.Key, new ResourceCapabilities(
                selectedResource.Key, providerIdentity,
                selectedResource.ProviderIndex, selectedResource.Flags,
                optionBinding, Array.Empty<SourceValue>(),
                selectedResource.OptionRoot)))
                throw Bad($"duplicate selected resource {selectedResource.Key}");
        }
        var chipSelects = new Dictionary<string, SpiChipSelectCapabilities>(
            StringComparer.Ordinal);
        var clockClaim = GeneratedClaimRoleCatalog.Find(
            roles.TryGet(typeof(SpiController), out var controllerRole) ?
                controllerRole.PrimaryBindingId : 0, "SPI_CONTROLLER_CLOCK");
        var busPinsClaim = GeneratedClaimRoleCatalog.Find(
            controllerRole?.PrimaryBindingId ?? 0,
            "SPI_CONTROLLER_ACTIVE_PINS");
        var targetCsClaim = GeneratedClaimRoleCatalog.Find(
            roles.TryGet(typeof(SpiTarget), out var targetRole) ?
                targetRole.PrimaryBindingId : 0, "SPI_TARGET_CS");
        if (source.SpiChipSelects.Count != 0 &&
            (clockClaim is null || busPinsClaim is null || targetCsClaim is null ||
             clockClaim.ResourceKind != (uint)PlatformResourceKind.Clock ||
             busPinsClaim.ResourceKind != (uint)PlatformResourceKind.PinState ||
             targetCsClaim.ResourceKind != (uint)PlatformResourceKind.PinState))
            throw Bad("selected SPI resource claim catalog is incomplete");
        foreach (var chipSelect in source.SpiChipSelects)
        {
            var csKey = new ResourceKey((uint)PlatformResourceKind.PinState,
                new ResourceId(chipSelect.PinProviderResourceId));
            if (!devices.TryGetValue(chipSelect.ControllerStableName,
                    out var controller) ||
                !roles.TryMatch(controller.Identity, out var role) ||
                role.RoleType != typeof(SpiController) ||
                !resources.TryGetValue(csKey, out var csResource) ||
                !chipSelects.TryAdd(chipSelect.StableName, chipSelect))
                throw Bad($"SPI chip-select lacks selected controller/provider {chipSelect.StableName}");
            var clockRefs = controller.RequiredResources.Where(item =>
                item.Role == clockClaim!.WireRole &&
                item.Kind == clockClaim.ResourceKind).ToArray();
            var busRefs = controller.RequiredResources.Where(item =>
                item.Role == busPinsClaim!.WireRole &&
                item.Kind == busPinsClaim.ResourceKind).ToArray();
            if (clockRefs.Length != 1 || busRefs.Length != 1 ||
                !resources.ContainsKey(new ResourceKey(clockRefs[0].Kind,
                    new ResourceId(clockRefs[0].ResourceId))) ||
                !resources.TryGetValue(new ResourceKey(busRefs[0].Kind,
                    new ResourceId(busRefs[0].ResourceId)), out var busResource) ||
                busRefs[0].ResourceId == chipSelect.PinProviderResourceId ||
                csResource.OptionTemplate is not PinStatePairOptions csPair ||
                busResource.OptionTemplate is not PinStatePairOptions busPair ||
                csPair.Active is null || busPair.Active is null ||
                csPair.Active.ResourceId.Value != chipSelect.PinProviderResourceId ||
                busPair.Active.ResourceId.Value != busRefs[0].ResourceId ||
                csPair.Active.SharedIdentical || busPair.Active.SharedIdentical ||
                csPair.Active.Settings.Count != 1 ||
                csPair.Active.Settings[0].PinId != chipSelect.PinId ||
                csPair.Active.Settings[0].OutputInitial !=
                    (chipSelect.ActiveLevel == 0 ? 1u : 0u) ||
                busPair.Active.Settings.Count == 0 ||
                busPair.Active.Settings.Any(item =>
                    item.PinId == chipSelect.PinId &&
                    busResource.Provider == csResource.Provider))
                throw Bad($"SPI controller/CS pin and clock closure differs {chipSelect.StableName}");
        }
        var capabilities = new TargetCapabilities(target,
            new ContractVersion(schema.Major, schema.Minor), provenance, budgets,
            resources,
            devices,
            chipSelects,
            source.Memory, compiledBindings,
            source.ExpectedSiliconPlatformId, source.StaticFacts);
        return new(capabilities, source.MemoryFacts, source.ClockTemplates,
            roles, packageHost, interfaceTemplates);
    }

    private static IConfigRecord DefaultTree(JsonElement node, SourceKey expected,
        IReadOnlyDictionary<SourceKey, SourceRecordProjection> declarations,
        ResolvedModule module, string moduleRoot, string parentName,
        uint? bindingId,
        TargetAbiCatalog targetAbi, IReadOnlyDictionary<string, string> aliases,
        HashSet<string> seenStableNames, bool requireName = false)
    {
        var keyValue = node.GetProperty("sourceKey");
        var key = new SourceKey(keyValue.GetProperty("namespaceBindingId").GetUInt32(),
            keyValue.GetProperty("recordId").GetUInt32());
        if (key != expected || !declarations.TryGetValue(key, out var source) ||
            source.RecordClass != "input_default" ||
            source.InputKind is not ("ROOT" or "NESTED"))
            throw Bad($"invalid selected default root {expected}");
        var stableName = parentName;
        if (node.TryGetProperty("stableName", out var nameValue))
        {
            stableName = nameValue.GetString() ?? "";
            if (stableName.Length == 0 || !seenStableNames.Add(stableName))
                throw Bad($"duplicate selected default fact {stableName}");
        }
        else if (requireName)
            throw Bad($"nested selected default lacks stableName {expected}");
        var record = GeneratedRecordCatalog.CreateRecord(key);
        var seenFields = new HashSet<uint>();
        foreach (var entry in node.GetProperty("fields").EnumerateArray())
        {
            var fieldKey = FieldKey(entry.GetProperty("sourceFieldKey"));
            var field = source.Fields.SingleOrDefault(item => item.Key == fieldKey);
            if (field is null || !seenFields.Add(fieldKey.FieldId) ||
                !field.HostWritable)
                throw Bad($"invalid selected default field {fieldKey}");
            var value = entry.GetProperty("value");
            if (field.ValueKind is "UNSIGNED" or "SIGNED" or "BOOL" or "ENUM")
            {
                var raw = Value(value, field, module, moduleRoot,
                    stableName, bindingId, targetAbi, aliases);
                if (field.ValueKind == "BOOL" && raw > 1)
                    throw Bad($"invalid selected boolean {fieldKey}");
                GeneratedRecordCatalog.SetScalar(record, fieldKey.FieldId, raw);
            }
            else if (field.ValueKind == "RECORD")
            {
                if (field.ElementRecordRef is not SourceKey childKey)
                    throw Bad($"missing selected child record {fieldKey}");
                var child = value.ValueKind == JsonValueKind.Null ? null :
                    DefaultTree(value, childKey, declarations, module,
                        moduleRoot, stableName, bindingId, targetAbi, aliases,
                        seenStableNames, requireName: true);
                if (child is null && field.Required)
                    throw Bad($"required selected child is null {fieldKey}");
                GeneratedRecordCatalog.SetChild(record, fieldKey.FieldId, child);
            }
            else if (field.ValueKind == "LIST" &&
                field.ElementRecordRef is SourceKey nativeElement &&
                value.ValueKind == JsonValueKind.Object &&
                value.GetProperty("kind").GetString() == "nativeRecordArrayRef")
            {
                var children = NativeRecordArray(value, fieldKey, nativeElement,
                    module, stableName, bindingId, targetAbi);
                GeneratedRecordCatalog.SetChildren(record, fieldKey.FieldId,
                    children);
            }
            else if (field.ValueKind == "LIST" &&
                field.ElementRecordRef is SourceKey listKey &&
                value.ValueKind == JsonValueKind.Array)
            {
                var children = value.EnumerateArray().Select(child =>
                    DefaultTree(child, listKey, declarations, module,
                        moduleRoot, stableName, bindingId, targetAbi, aliases,
                        seenStableNames, requireName: true)).ToArray();
                GeneratedRecordCatalog.SetChildren(record, fieldKey.FieldId,
                    children);
            }
            else throw Bad($"unsupported selected default field {fieldKey}");
        }
        return record;
    }

    private static IConfigRecord[] NativeRecordArray(JsonElement value,
        SourceFieldKey listField, SourceKey element, ResolvedModule module,
        string stableName, uint? bindingId, TargetAbiCatalog targetAbi)
    {
        var arrayId = value.GetProperty("arrayId").GetUInt32();
        if (arrayId == 0 || bindingId is null or 0 ||
            listField != new SourceFieldKey(new SourceKey(0, 1235), 5) ||
            element != new SourceKey(0, 1233))
            throw Bad($"unsupported selected native record array {listField}");
        var arrays = targetAbi.RecordArrays.Where(item =>
            item.Source.ArrayId == arrayId &&
            item.Source.ModuleTarget == module.Definition.Target &&
            item.Source.BindingId == bindingId &&
            item.Source.StableName == stableName &&
            item.Source.ListField == listField &&
            item.Source.Element == element).ToArray();
        if (arrays.Length != 1 || arrays[0].Count == 0 ||
            arrays[0].Rows.Count != arrays[0].Count)
            throw Bad($"incomplete selected native record array {listField}");
        var children = new IConfigRecord[arrays[0].Rows.Count];
        var pins = new HashSet<uint>();
        for (var index = 0; index < children.Length; ++index)
        {
            var row = arrays[0].Rows[index];
            if (row.Count != 8 || Enumerable.Range(1, 8).Any(id =>
                    !row.ContainsKey((uint)id)) || row[8] != 0 ||
                row[1] == 0 || !pins.Add(row[1]))
                throw Bad($"invalid selected native record array element {listField}:{index}");
            var child = GeneratedRecordCatalog.CreateRecord(element);
            for (uint fieldId = 1; fieldId <= 7; ++fieldId)
                GeneratedRecordCatalog.SetScalar(child, fieldId, row[fieldId]);
            children[index] = child;
        }
        return children;
    }

    private static void FreezeTree(IConfigRecord root)
    {
        if (root is IConfigRecordChildren children)
            children.VisitChildren(FreezeTree);
        ConfigRecordGuard.Freeze(root);
    }

    private static Dictionary<uint, ulong> Values(JsonElement[] entries,
        SourceRecordProjection source, ResolvedModule module,
        string moduleRoot, string stableName, TargetAbiCatalog targetAbi,
        IReadOnlyDictionary<string, string> aliases, uint? bindingId = null)
    {
        var values = new Dictionary<uint, ulong>();
        foreach (var entry in entries)
        {
            var key = FieldKey(entry.GetProperty("sourceFieldKey"));
            var field = source.Fields.SingleOrDefault(item => item.Key == key);
            if (field is null || !values.TryAdd(key.FieldId,
                Value(entry.GetProperty("value"), field, module,
                    moduleRoot, stableName, bindingId, targetAbi, aliases)))
                throw Bad($"unknown or duplicate source field {key}");
        }
        return values;
    }

    private static ulong Value(JsonElement value, SourceFieldProjection field,
        ResolvedModule module, string moduleRoot, string stableName,
        uint? bindingId, TargetAbiCatalog targetAbi,
        IReadOnlyDictionary<string, string> aliases)
    {
        var scalar = ScalarType(field.CType, aliases);
        var width = scalar switch { "uint32_t" => 32, "uint64_t" => 64,
            _ => throw Bad($"non-scalar target fact {field.Key}") };
        var kind = value.GetProperty("kind").GetString();
        ulong result;
        if (kind == "literal")
        {
            if (value.GetProperty("type").GetString() != (width == 64 ? "u64" : "u32"))
                throw Bad($"target fact literal width differs {field.Key}");
            var raw = value.GetProperty("value");
            result = raw.ValueKind == JsonValueKind.String ?
                ulong.Parse(raw.GetString()!, CultureInfo.InvariantCulture) :
                raw.GetUInt64();
        }
        else if (kind == "nativeScalarRef")
        {
            var relative = value.GetProperty("header").GetString() ?? "";
            var header = Path.GetFullPath(Path.Combine(moduleRoot, relative));
            if (Path.IsPathRooted(relative) ||
                !header.StartsWith(Path.GetFullPath(moduleRoot) +
                    Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase) ||
                value.GetProperty("cType").GetString() != scalar)
                throw Bad($"target fact native source differs {field.Key}");
            var macro = value.GetProperty("macro").GetString();
            var parts = targetAbi.NativeScalars.Where(item =>
                item.Source.ModuleTarget == module.Definition.Target &&
                item.Source.StableName == stableName &&
                item.Source.BindingId == bindingId &&
                item.Source.Field == field.Key &&
                string.Equals(item.Source.Header, header,
                    StringComparison.OrdinalIgnoreCase) &&
                item.Source.Macro == macro && item.Source.CType == scalar).ToArray();
            if (width == 32 && parts.Length == 1 &&
                parts[0].Source.WordPart == "whole") result = parts[0].Value;
            else if (width == 64 && parts.Length == 2 &&
                parts.Count(item => item.Source.WordPart == "low") == 1 &&
                parts.Count(item => item.Source.WordPart == "high") == 1)
                result = ((ulong)parts.Single(item =>
                    item.Source.WordPart == "high").Value << 32) |
                    parts.Single(item => item.Source.WordPart == "low").Value;
            else throw Bad($"incomplete selected NativeScalarRef {field.Key}");
        }
        else throw Bad($"unknown selected target fact kind {field.Key}");
        if (width == 32 && result > uint.MaxValue)
            throw Bad($"target fact exceeds C field width {field.Key}");
        return result;
    }

    private static SelectedReportEnvelope Envelope(AbiSchema schema,
        JsonElement root, ResolvedModule module, string moduleRoot,
        TargetAbiCatalog targetAbi, IReadOnlyDictionary<string, string> aliases,
        HashSet<string> seenStableNames)
    {
        IReadOnlyDictionary<string, uint> ReadStage(string name)
        {
            var values = new Dictionary<string, uint>(StringComparer.Ordinal);
            foreach (var entry in root.GetProperty(name).EnumerateArray())
            {
                var key = FieldKey(entry.GetProperty("sourceFieldKey"));
                var role = schema.TargetFactRoles.SingleOrDefault(item =>
                    item.Role.StartsWith("Report", StringComparison.Ordinal) &&
                    item.Field == key);
                var stableName = entry.GetProperty("stableName").GetString() ?? "";
                var source = HostProjection.FromSourceRecords(schema)
                    .SingleOrDefault(record => record.Key == key.Record);
                var field = source?.Fields.SingleOrDefault(field => field.Key == key);
                if (role is null || field is null || stableName.Length == 0 ||
                    !seenStableNames.Add(stableName))
                    throw Bad($"invalid report envelope {name}:{key}");
                var resolved = Value(entry.GetProperty("value"), field, module,
                    moduleRoot, stableName, null, targetAbi, aliases);
                if (resolved > role.Maximum ||
                    !values.TryAdd(role.Role, checked((uint)resolved)))
                    throw Bad($"invalid report envelope {name}:{key}");
            }
            if (values.Count != 7) throw Bad($"incomplete report envelope {name}");
            return values;
        }
        var boot = ReadStage("bootOnly");
        var ready = ReadStage("ready");
        var dynamic = ReadStage("dynamicMax");
        ProductProfileCompiler.MemoryReportLimits Limits(
            IReadOnlyDictionary<string, uint> stage) =>
            new(stage["ReportRegions"], stage["ReportMasters"],
                stage["ReportViews"], stage["ReportEdges"],
                stage["ReportCpuSnapshots"], stage["ReportReservations"],
                stage["ReportPaths"]);
        return new(Limits(boot), Limits(ready), Limits(dynamic));
    }

    private static void Complete(SourceRecordProjection source,
        IReadOnlyDictionary<uint, ulong> values, bool excludeAbi)
    {
        var required = source.Fields.Where(field =>
            !field.MustZero && (!excludeAbi || field.CType != "os_abi_header"))
            .Select(field => field.Key.FieldId).ToHashSet();
        if (!required.SetEquals(values.Keys))
            throw Bad($"incomplete target fact record {source.Key}");
    }

    private static TargetFactRoleDefinition Role(AbiSchema schema, string name) =>
        schema.TargetFactRoles.Single(role => role.Role == name);

    private static SourceFieldKey FieldKey(JsonElement source)
    {
        var key = source.GetProperty("sourceKey");
        var field = new SourceFieldKey(new SourceKey(
            key.GetProperty("namespaceBindingId").GetUInt32(),
            key.GetProperty("recordId").GetUInt32()),
            source.GetProperty("fieldId").GetUInt32());
        if (!field.IsValid) throw Bad("invalid target SourceFieldKey");
        return field;
    }

    private static IReadOnlyDictionary<string, string> Aliases(AbiSchema schema)
    {
        var aliases = schema.Aliases.ToDictionary(item => item.Key,
            item => item.Value, StringComparer.Ordinal);
        foreach (var item in schema.Headers.SelectMany(header => header.Declarations)
            .Where(item => item.Kind == "alias"))
        {
            var match = Regex.Match(item.C,
                @"^typedef\s+([A-Za-z_][A-Za-z0-9_]*)\s+os_[A-Za-z0-9_]+\s*;$");
            if (!match.Success || !aliases.TryAdd(item.Symbol,
                match.Groups[1].Value))
                throw Bad($"invalid target alias {item.Symbol}");
        }
        return aliases;
    }

    private static string ScalarType(string type,
        IReadOnlyDictionary<string, string> aliases)
    {
        var seen = new HashSet<string>(StringComparer.Ordinal);
        while (aliases.TryGetValue(type, out var target))
        {
            if (!seen.Add(type)) throw Bad($"cyclic target scalar alias {type}");
            type = target;
        }
        return type switch { "u32" => "uint32_t", "u64" => "uint64_t", _ => type };
    }

    private static InvalidDataException Bad(string message) =>
        new($"OSCFG_SCHEMA_VERSION: {message}");
}
