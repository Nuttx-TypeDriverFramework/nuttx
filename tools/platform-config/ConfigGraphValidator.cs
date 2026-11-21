using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;
using System.Text.Json;

namespace Nuttx.PlatformConfig.Compiler;

internal static class ConfigGraphValidator
{
    internal static void Validate(ConfigContext context,
        PlatformDescription root, AbiSchema schema, JsonElement profile)
    {
        if (root.ProductId == 0 || root.Revision == 0 ||
            context.Diagnostics.Any(item => item.Severity ==
                DiagnosticSeverity.Error))
            throw Bad("script graph already has errors");
        var target = context.Target;
        var devices = new Dictionary<string, DeviceDescription>(
            StringComparer.Ordinal);
        var paths = new HashSet<string>(StringComparer.Ordinal);
        var spiSelectors = new HashSet<string>(StringComparer.Ordinal);
        foreach (var device in root.Devices)
        {
            if (!context.DeviceFacts.TryGetValue(device, out var facts) ||
                !context.EffectiveDevices.TryGetValue(facts.Identity.StableName,
                    out var selected) || selected != facts ||
                device.FamilyId != facts.Identity.FamilyId ||
                device.Compatible != facts.Compatible ||
                !devices.TryAdd(facts.Identity.StableName, device) ||
                !ValidPath(device.Path) || !paths.Add(device.Path))
                throw Bad("foreign, duplicate or invalid selected device");
            if (device.Enabled && facts.Parent is not null &&
                (!context.EffectiveDevices.ContainsKey(facts.Parent.StableName) ||
                 !root.Devices.Any(other =>
                     context.DeviceFacts.TryGetValue(other, out var parent) &&
                     parent.Identity == facts.Parent && other.Enabled)))
                throw Bad($"enabled device lacks enabled parent {facts.Identity.StableName}");
            var selectedRefs = facts.RequiredResources.Select(item =>
                (item.Kind, item.ResourceId, item.Role, item.Parameter)).ToHashSet();
            var actualRefs = device.ResourceRefs.Select(item =>
                (item.Kind, item.ResourceId, item.Role, item.Parameter)).ToHashSet();
            if (selectedRefs.Count != facts.RequiredResources.Count ||
                actualRefs.Count != device.ResourceRefs.Count ||
                !selectedRefs.SetEquals(actualRefs) ||
                device.Defaults.Count != facts.Defaults.Count ||
                facts.Defaults.Any(template => device.Defaults.Count(item =>
                    item.Role == template.Role &&
                    item.OptionBindingId == template.Binding.BindingId &&
                    item.OptionMajor == template.Binding.SchemaMajor &&
                    item.OptionMinor == template.Binding.SchemaMinor) != 1))
                throw Bad($"device claims/defaults differ from selected facts {facts.Identity.StableName}");
            var defaults = new HashSet<(uint Binding, uint Role)>();
            foreach (var entry in device.Defaults)
            {
                if (!context.DefaultRoots.TryGetValue(entry, out var option) ||
                    option is not IConfigRecordIdentity identity ||
                    !defaults.Add((entry.OptionBindingId, entry.Role)) ||
                    !target.CompiledBindings.Any(binding =>
                        binding.BindingId == entry.OptionBindingId &&
                        binding.SchemaMajor == entry.OptionMajor &&
                        binding.SchemaMinor >= entry.OptionMinor &&
                        binding.InputRoots.Contains(identity.SourceKey)))
                    throw Bad($"default binding invalid {facts.Identity.StableName}");
                if (option is UartDefaultOptions uart)
                    ValidateUartDefault(profile, facts, uart);
                if (option is FmcOptions fmc)
                    ValidateFmcTargets(root, context, schema, facts, fmc);
            }
            if (context.Roles.TryMatch(facts.Identity, out var role) &&
                role.RoleType == typeof(SpiTarget))
            {
                var config = device.Defaults.Select(item =>
                    context.DefaultRoots[item]).OfType<SpiConfig>().SingleOrDefault();
                var connection = device.Defaults.Select(item =>
                    context.DefaultRoots[item]).OfType<SpiTargetConnection>().SingleOrDefault();
                var transport = device.Defaults.Select(item =>
                    context.DefaultRoots[item]).OfType<TransportPolicyOptions>().SingleOrDefault();
                if (config is null || connection is null || transport is null ||
                    facts.Parent is null ||
                    connection.ControllerDeviceId?.StableName != facts.Parent.StableName ||
                    connection.ChipSelectId is null ||
                    !target.SpiChipSelects.TryGetValue(
                        connection.ChipSelectId.StableName, out var cs) ||
                    context.ResolveSpiChipSelect(connection.ChipSelectId) != cs.Selector ||
                    cs.ControllerStableName != facts.Parent.StableName ||
                    !spiSelectors.Add(cs.StableName) ||
                    (cs.ExecutionMask & 1u) == 0 ||
                    device.ResourceRefs.Count != 1 ||
                    device.ResourceRefs[0].Kind != (uint)PlatformResourceKind.PinState ||
                    device.ResourceRefs[0].ResourceId != cs.PinProviderResourceId ||
                    device.ResourceRefs[0].Role != ClaimRoles.SPI_TARGET_CS.WireRole ||
                    device.ResourceRefs[0].Parameter != 0 ||
                    config.FrequencyHz.Value is 0 or > uint.MaxValue ||
                    config.FrequencyHz.Value > cs.MaxRateHz ||
                    config.RateGoalKind != RateGoalKind.Ceiling ||
                    !Enum.IsDefined(config.Mode) ||
                    (cs.ModeMask & (1u << (int)config.Mode)) == 0 ||
                    config.WordBits != cs.WordBits ||
                    config.BitOrder != SpiBitOrder.MsbFirst ||
                    config.CsSetupNs.Value is 0 or > uint.MaxValue ||
                    config.CsHoldNs.Value is 0 or > uint.MaxValue ||
                    config.CsInactiveNs.Value is 0 or > uint.MaxValue ||
                    transport.Entries.Count != 1 ||
                    transport.Entries[0].OperationClass != 0 ||
                    transport.Entries[0].Direction != TransportDirection.Both ||
                    transport.Entries[0].Mode != TransportMode.Pio ||
                    transport.Entries[0].PathId != 0 ||
                    transport.Entries[0].AllowBounce)
                    throw Bad($"SPI target connection/config/PIO differs {facts.Identity.StableName}");
            }
        }
        var resources = new HashSet<ResourceKey>();
        foreach (var resource in root.Resources)
        {
            if (!context.ResourceFacts.TryGetValue(resource, out var facts) ||
                facts.Key.Kind != resource.Kind ||
                facts.Key.Id.Value != resource.Id ||
                !resources.Add(facts.Key) ||
                !target.Resources.TryGetValue(facts.Key, out var selected) ||
                selected != facts ||
                !devices.TryGetValue(facts.Provider.StableName,
                    out var providerDevice) || !providerDevice.Enabled)
                throw Bad("foreign or duplicate resource");
        }
        foreach (var device in root.Devices)
            if (device.Enabled)
                foreach (var reference in device.ResourceRefs)
                    if (!resources.Contains(new ResourceKey(reference.Kind,
                            new ResourceId(reference.ResourceId))))
                        throw Bad("enabled device references absent resource");
        var externalKeys = new HashSet<(BackingId Region, uint Bank)>();
        foreach (var external in root.ExternalMemories)
        {
            if (external.ControllerDeviceId is null ||
                !devices.TryGetValue(external.ControllerDeviceId.StableName,
                    out var memoryController) ||
                external.DefaultIndex is null ||
                !context.DefaultRoots.ContainsKey(external.DefaultIndex.Entry) ||
                !memoryController.Defaults.Contains(external.DefaultIndex.Entry) ||
                !target.Memory.Regions.Any(region =>
                    region.Id == external.RegionId.Value &&
                    external.Length.Value > 0 &&
                    external.Length.Value <= region.Length) ||
                !resources.Contains(new ResourceKey(
                    (uint)PlatformResourceKind.Clock, external.ClockId)) ||
                !externalKeys.Add((external.RegionId, external.Bank)))
                throw Bad("external memory differs from selected controller/region/clock");
            if (context.DefaultRoots[external.DefaultIndex.Entry] is FmcOptions fmc &&
                fmc.Targets.Count(target =>
                    target.BackingId == external.RegionId &&
                    target.BankId == external.Bank &&
                    target.ClockResourceId == external.ClockId &&
                    target.Geometry is not null &&
                    target.Geometry.MappedBase == external.Base &&
                    target.Geometry.CapacityBytes == external.Length) != 1)
                throw Bad("FMC external memory differs from its selected target geometry");
        }
        var intentRegions = new HashSet<uint>();
        foreach (var intent in root.MemoryIntents)
            if (!intentRegions.Add(intent.RegionId) ||
                intent.DesiredLength == 0 ||
                !Enum.IsDefined((PlatformCachePolicy)intent.CachePolicy) ||
                (intent.CpuPermissions & ~Enum.GetValues<PlatformCpuPermissions>()
                    .Aggregate(0u, (mask, item) => mask | (uint)item)) != 0 ||
                (intent.UsageFlags & ~Enum.GetValues<PlatformMemoryUsageFlags>()
                    .Aggregate(0u, (mask, item) => mask | (uint)item)) != 0 ||
                intent.DesiredBase > ulong.MaxValue - intent.DesiredLength ||
                !target.Memory.Regions.Any(region =>
                    region.Id == intent.RegionId &&
                    region.DomainId == intent.DomainId &&
                    intent.DesiredLength <= region.Length))
                throw Bad("memory intent differs from selected backing");
        foreach (var placement in root.Placements)
        {
            if (!context.PlacementOwners.ContainsKey(placement) ||
                placement.OwnerId != 0 || placement.Length == 0 ||
                !Enum.IsDefined((PlatformPlacementPurpose)placement.Purpose) ||
                placement.Offset > ulong.MaxValue - placement.Length ||
                placement.Alignment == 0 ||
                (placement.Alignment & (placement.Alignment - 1)) != 0 ||
                !target.Memory.Regions.Any(region =>
                    region.Id == placement.RegionId &&
                    placement.Offset + placement.Length <= region.Length))
                throw Bad("placement differs from selected backing/owner");
            if (root.Placements.Any(other => !ReferenceEquals(other, placement) &&
                other.RegionId == placement.RegionId &&
                other.Offset <= ulong.MaxValue - other.Length &&
                placement.Offset < other.Offset + other.Length &&
                other.Offset < placement.Offset + placement.Length))
                throw Bad("selected placements overlap");
        }
        var memoryHeader = schema.Headers.Single(header =>
            header.Path.Replace('\\', '/') == "include/nuttx/typed/memory.h");
        var cpuMasterKind = memoryHeader.Constants["OS_MASTER_CPU"];
        if (root.Cpus.Count != target.Memory.Masters.Count(master =>
                master.Kind == cpuMasterKind) ||
            root.Cpus.Select(item => item.Id).Distinct().Count() !=
            root.Cpus.Count || root.Cpus.Any(cpu =>
                !target.Memory.Masters.Any(master =>
                    master.Id == cpu.MasterId &&
                    master.Kind == cpuMasterKind &&
                    master.Instance == cpu.CpuIndex) ||
                !resources.Contains(new ResourceKey(
                    (uint)PlatformResourceKind.Clock,
                    new ResourceId(cpu.RootClockId))) ||
                !resources.Contains(new ResourceKey(
                    (uint)PlatformResourceKind.Power,
                    new ResourceId(cpu.PowerId)))))
            throw Bad("CPU root/master/provider facts differ");
        var dependencies = new HashSet<(ResourceKey Consumer,
            ResourceKey Provider)>();
        foreach (var edge in root.Dependencies)
        {
            var consumer = new ResourceKey(edge.ConsumerKind,
                new ResourceId(edge.ConsumerResourceId));
            var provider = new ResourceKey(edge.ProviderKind,
                new ResourceId(edge.ProviderResourceId));
            if (edge.ConsumerDeviceId != 0 || edge.ProviderDeviceId != 0 ||
                !resources.Contains(consumer) || !resources.Contains(provider) ||
                consumer == provider ||
                !dependencies.Add((consumer, provider)))
                throw Bad("resource dependency is absent or duplicate");
        }
        var remaining = resources.ToDictionary(key => key, key =>
            dependencies.Count(edge => edge.Consumer == key));
        var available = new SortedSet<ResourceKey>(Comparer<ResourceKey>.Create(
            (left, right) => left.Kind != right.Kind ?
                left.Kind.CompareTo(right.Kind) :
                left.Id.Value.CompareTo(right.Id.Value)));
        foreach (var (key, degree) in remaining)
            if (degree == 0) available.Add(key);
        var emitted = 0;
        while (available.Count != 0)
        {
            var provider = available.Min;
            available.Remove(provider);
            emitted++;
            foreach (var edge in dependencies.Where(item =>
                         item.Provider == provider))
            {
                var degree = --remaining[edge.Consumer];
                if (degree == 0) available.Add(edge.Consumer);
            }
        }
        if (emitted != resources.Count)
            throw Bad("resource dependency graph contains a cycle");
        var bootActions = new HashSet<(uint Stage, uint Operation,
            ResourceKey Provider)>();
        foreach (var action in root.BootActions)
            if (!Enum.IsDefined((PlatformBootStage)action.Stage) ||
                !Enum.IsDefined((PlatformBootOperation)action.Operation) ||
                !resources.Contains(action.Provider) ||
                !(action.Provider.Kind == (uint)PlatformResourceKind.Clock
                    ? context.BootClockGoals.TryGetValue(action, out var goal) &&
                      root.Clocks.Contains(goal) &&
                      goal.ResourceId == action.Provider.Id
                    : context.BootDefaults.ContainsKey(action)) ||
                action.TimeoutNs.Value == 0 ||
                !bootActions.Add((action.Stage, action.Operation,
                    action.Provider)))
                throw Bad("boot action/default relation is invalid");
        var clockNodes = new HashSet<ResourceId>();
        var clockOutputs = new HashSet<ClockOutputId>();
        foreach (var plan in root.Clocks)
        {
            if (plan is null || plan.ResourceId.Value == 0 ||
                !clockNodes.Add(plan.ResourceId) ||
                !resources.Contains(new ResourceKey((uint)PlatformResourceKind.Clock,
                    plan.ResourceId)))
                throw Bad("clock plan lacks unique selected CLOCK resource");
            foreach (var output in plan.Outputs)
                if (output is null || output.OutputId.Value == 0 ||
                    output.ClockId != plan.ResourceId ||
                    !clockOutputs.Add(output.OutputId))
                    throw Bad("clock output identity is duplicate or invalid");
        }
        var projector = new CanonicalProjector(context.SourceCatalog);
        var seen = new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance);
        void Visit(IConfigRecord record)
        {
            if (!seen.Add(record)) return;
            projector.Project(record);
            if (record is IConfigRecordChildren children)
                children.VisitChildren(Visit);
        }
        Visit(root);
        foreach (var option in context.DefaultRoots.Values) Visit(option);
        foreach (var option in context.ResourceRoots.Values) Visit(option);
    }

    private static void ValidateFmcTargets(PlatformDescription root,
        ConfigContext context, AbiSchema schema,
        DeviceCapabilities controller, FmcOptions options)
    {
        var roles = schema.ClaimRoles.Where(role =>
                role.BindingId == controller.Identity.BindingId &&
                role.RoleToken is ("FMC_CLOCK" or "FMC_INIT_RESET" or
                    "FMC_ACTIVE_PINS" or "FMC_POWER"))
            .ToDictionary(role => role.RoleToken, StringComparer.Ordinal);
        if (roles.Count != 4)
            throw Bad("selected FMC claim-role catalog is incomplete");
        if (!context.Roles.TryGet(typeof(FmcTarget),
                out var targetRole) ||
            options.Targets.Count != root.Devices.Count(device =>
                context.DeviceFacts.TryGetValue(device, out var facts) &&
                facts.Parent == controller.Identity && device.Enabled &&
                context.Roles.TryMatch(facts.Identity, out var matched) &&
                matched.RoleType == targetRole.RoleType))
            throw Bad("FMC controller target list differs from selected child devices");
        var initResetOwners = 0;
        var targetNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (var target in options.Targets)
        {
            if (target.ControllerDeviceId is null ||
                target.TargetDeviceId is null ||
                target.ControllerDeviceId.StableName !=
                    controller.Identity.StableName ||
                !targetNames.Add(target.TargetDeviceId.StableName))
                throw Bad("FMC target/controller default identity differs");
            var device = root.Devices.SingleOrDefault(item =>
                context.DeviceFacts.TryGetValue(item, out var facts) &&
                facts.Identity.StableName ==
                    target.TargetDeviceId.StableName);
            if (device is null || !device.Enabled ||
                !context.DeviceFacts.TryGetValue(device,
                    out var targetFacts) ||
                targetFacts.Parent != controller.Identity)
                throw Bad("FMC target default lacks selected child device");
            Check("FMC_CLOCK", target.ClockResourceId);
            Check("FMC_ACTIVE_PINS", target.PinGroupId);
            Check("FMC_POWER", target.PowerResourceId);
            var reset = roles["FMC_INIT_RESET"];
            var count = device.ResourceRefs.Count(reference =>
                reference.Role == reset.WireRole &&
                reference.Kind == reset.ResourceKind);
            if (count > 1) throw Bad("FMC target has duplicate init reset");
            initResetOwners += count;
            void Check(string token, ResourceId id)
            {
                var role = roles[token];
                if (id.Value == 0 || device.ResourceRefs.Count(reference =>
                        reference.Role == role.WireRole &&
                        reference.Kind == role.ResourceKind &&
                        reference.ResourceId == id.Value) != 1)
                    throw Bad($"FMC target {token} differs from selected resource claim");
            }
        }
        if (initResetOwners > 1)
            throw Bad("FMC controller has multiple first-init reset targets");
    }

    private static void ValidateUartDefault(JsonElement profile,
        DeviceCapabilities facts,
        UartDefaultOptions uart)
    {
        var stableName = facts.Identity.StableName;
        if (uart.Open is null || uart.Open.RxProfile is null ||
            uart.InitialLine is null ||
            !profile.TryGetProperty("FamilyCapacities", out var variants) ||
            variants.ValueKind != JsonValueKind.Array)
            throw Bad($"UART default/profile is incomplete {stableName}");
        var caps = facts.FamilyCaps.OfType<UartCapabilitiesValue>().ToArray();
        if (caps.Length != 1)
            throw Bad($"UART compiled capability is missing {stableName}");
        var selected = variants.EnumerateArray().Where(item =>
            item.TryGetProperty("StableName", out var name) &&
            name.GetString() == stableName &&
            item.TryGetProperty("Uart", out _)).ToArray();
        if (selected.Length != 1 ||
            !selected[0].TryGetProperty("Uart", out var capacity))
            throw Bad($"UART selected capacity is missing {stableName}");
        ulong Limit(string name) => capacity.GetProperty(name).GetUInt64();
        if (uart.Open.RxRingBytes.Value == 0 ||
            uart.Open.RxRingBytes.Value > Limit("RxRingBytes") ||
            uart.Open.RxChunkBytes.Value == 0 ||
            uart.Open.RxChunkBytes.Value > Limit("RxChunkBytes") ||
            uart.Open.RxRingBytes.Value % uart.Open.RxChunkBytes.Value != 0 ||
            uart.Open.RxRingBytes.Value / uart.Open.RxChunkBytes.Value < 2 ||
            Limit("RxChunkSlots") < 2 ||
            uart.Open.RxProfile.Mode == UartRxMode.DelimitedPacket &&
                (uart.Open.RxProfile.PacketPoolCount > Limit("PacketPoolCount") ||
                 uart.Open.RxProfile.MaxPacketBytes.Value > Limit("MaxPacketBytes")))
            throw Bad($"UART default exceeds selected RX capacity {stableName}");
    }

    private static bool ValidPath(string? path)
    {
        if (string.IsNullOrEmpty(path) || path[0] != '/' ||
            path.Contains('\0') || path.Contains("//", StringComparison.Ordinal) ||
            path.Length > 1 && path.EndsWith("/", StringComparison.Ordinal))
            return false;
        return path.Split('/').Skip(1).All(part =>
            part.Length != 0 && part is not ("." or ".."));
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_REFERENCE: {detail}");
}
