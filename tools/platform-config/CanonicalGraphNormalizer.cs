using System.Text;
using Nuttx.PlatformConfig;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record NormalizedGraph(PlatformDescription Root,
    CanonicalValueOverlay Values,
    IReadOnlyDictionary<DeviceDescription, IdentityEntry> DeviceIds,
    IReadOnlyDictionary<PlatformDefault, uint> DefaultIndices);

internal static class CanonicalGraphNormalizer
{
    internal static NormalizedGraph Normalize(ConfigContext context,
        PlatformDescription source, IdentityHistory identity,
        CanonicalProjector projector)
    {
        var ids = identity.IdentityMap.Where(item => !item.Retired)
            .ToDictionary(item => item.StableName, StringComparer.Ordinal);
        var deviceIds = new Dictionary<DeviceDescription, IdentityEntry>(
            ReferenceEqualityComparer.Instance);
        foreach (var (device, facts) in context.DeviceFacts)
        {
            if (!ids.TryGetValue(facts.Identity.StableName, out var id))
                throw Bad("selected device lacks allocated identity");
            deviceIds.Add(device, id);
        }
        var devices = source.Devices.OrderBy(device =>
            deviceIds[device].DeviceId).ToArray();
        var resources = source.Resources.OrderBy(item => item.Kind)
            .ThenBy(item => item.Id).ToArray();
        var resourceOrder = ResourceOrder(resources, source.Dependencies);
        var clocks = source.Clocks.OrderBy(item =>
            item.ResourceId.Value).ToArray();
        var outputs = clocks.SelectMany(item => item.Outputs).ToArray();
        if (outputs.Zip(outputs.Skip(1)).Any(pair =>
                pair.First.OutputId.Value >= pair.Second.OutputId.Value))
            throw Bad("clock output IDs cannot preserve plan slices and canonical order");
        var references = devices.SelectMany(item => item.ResourceRefs).ToArray();
        var defaults = devices.SelectMany(item => item.Defaults).ToArray();
        var defaultIndices = new Dictionary<PlatformDefault, uint>(
            ReferenceEqualityComparer.Instance);
        for (var index = 0; index < defaults.Length; index++)
            if (!defaultIndices.TryAdd(defaults[index], checked((uint)index)))
                throw Bad("duplicate canonical default entry");
        var normalized = new PlatformDescription
        {
            ProductId = source.ProductId,
            Revision = source.Revision,
            Cpus = source.Cpus.OrderBy(item => item.Id).ToArray(),
            Devices = devices,
            Clocks = clocks,
            ClockOutputs = outputs,
            Resources = resources,
            ResourceRefs = references,
            Dependencies = source.Dependencies.OrderBy(item =>
                    item.ConsumerKind).ThenBy(item => item.ConsumerResourceId)
                .ThenBy(item => item.ConsumerDeviceId)
                .ThenBy(item => item.ProviderKind)
                .ThenBy(item => item.ProviderResourceId)
                .ThenBy(item => item.ProviderDeviceId).ToArray(),
            Aliases = source.Aliases.OrderBy(item =>
                Encoding.UTF8.GetBytes(item.Path),
                Comparer<byte[]>.Create((left, right) =>
                    left.AsSpan().SequenceCompareTo(right))).ToArray(),
            Defaults = defaults,
            MemoryIntents = source.MemoryIntents.OrderBy(item =>
                item.RegionId).ToArray(),
            Placements = source.Placements.OrderBy(item =>
                item.RegionId).ThenBy(item => item.Offset).ToArray(),
            ExternalMemories = source.ExternalMemories.OrderBy(item =>
                item.RegionId.Value).ThenBy(item => item.Bank).ToArray(),
            BootActions = source.BootActions.OrderBy(item => item.Stage)
                .ThenBy(item => resourceOrder.TryGetValue(item.Provider,
                    out var order) ? order : int.MaxValue)
                .ThenBy(item => item.Operation)
                .ThenBy(item => item.Provider.Kind)
                .ThenBy(item => item.Provider.Id.Value).ToArray()
        };
        var overlay = new CanonicalValueOverlay(projector);
        var referenceFirst = 0U;
        var defaultFirst = 0U;
        foreach (var device in devices)
        {
            var facts = context.DeviceFacts[device];
            var selected = context.Target.CompiledBindings.SingleOrDefault(item =>
                item.BindingId == facts.Identity.BindingId);
            if (selected is null && facts.Identity.FamilyId != 0)
                throw Bad("selected app device binding is absent");
            overlay.Set(device, "device_id", deviceIds[device].DeviceId);
            overlay.Set(device, "parent_device_id",
                facts.Parent is null ? 0UL : ids[facts.Parent.StableName].DeviceId);
            overlay.Set(device, "binding_id", selected?.BindingId ?? 0u);
            overlay.Set(device, "binding_major", selected?.SchemaMajor ?? (ushort)0);
            overlay.Set(device, "binding_minor", selected?.SchemaMinor ?? (ushort)0);
            overlay.Set(device, "descriptor_id", deviceIds[device].DescriptorId);
            overlay.Set(device, "resource_first", referenceFirst);
            overlay.Set(device, "resource_count",
                checked((uint)device.ResourceRefs.Count));
            overlay.Set(device, "default_first", defaultFirst);
            overlay.Set(device, "default_count",
                checked((uint)device.Defaults.Count));
            referenceFirst = checked(referenceFirst +
                (uint)device.ResourceRefs.Count);
            defaultFirst = checked(defaultFirst + (uint)device.Defaults.Count);
            foreach (var reference in device.ResourceRefs)
                overlay.Set(reference, "device_id", deviceIds[device].DeviceId);
            foreach (var entry in device.Defaults)
                overlay.Set(entry, "device_id", deviceIds[device].DeviceId);
        }
        foreach (var resource in resources)
        {
            var facts = context.ResourceFacts[resource];
            overlay.Set(resource, "provider_device_id",
                ids[facts.Provider.StableName].DeviceId);
            overlay.Set(resource, "provider_index", facts.ProviderIndex);
            if (resource.Kind != (uint)PlatformResourceKind.Clock)
            {
                var optionBinding = facts.OptionBinding ?? throw Bad(
                    "resource option binding is absent");
                overlay.Set(resource, "option_binding_id",
                    optionBinding.BindingId);
                overlay.Set(resource, "option_major",
                    optionBinding.SchemaMajor);
                overlay.Set(resource, "option_minor",
                    optionBinding.SchemaMinor);
            }
        }
        foreach (var (placement, ownerDevice) in context.PlacementOwners)
            if (ownerDevice is not null)
                overlay.Set(placement, "owner_id",
                    deviceIds[ownerDevice].DescriptorId);
        var outputFirst = 0U;
        foreach (var plan in clocks)
        {
            overlay.Set(plan, "output_first", outputFirst);
            overlay.Set(plan, "output_count",
                checked((uint)plan.Outputs.Count));
            outputFirst = checked(outputFirst + (uint)plan.Outputs.Count);
        }
        foreach (var (action, entry) in context.BootDefaults)
        {
            if (!defaultIndices.TryGetValue(entry, out var index))
                throw Bad("boot action default is outside canonical table");
            overlay.Set(action, "parameter", index);
        }
        for (var index = 0; index < clocks.Length; index++)
        {
            var goal = clocks[index];
            foreach (var (action, selectedGoal) in context.BootClockGoals)
                if (ReferenceEquals(selectedGoal, goal))
                    overlay.Set(action, "parameter", checked((uint)index));
        }
        return new(normalized, overlay, deviceIds, defaultIndices);
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_REFERENCE: {detail}");

    private static IReadOnlyDictionary<ResourceKey, int> ResourceOrder(
        IReadOnlyList<ResourceDescription> resources,
        IReadOnlyList<PlatformDependency> dependencies)
    {
        var compare = Comparer<ResourceKey>.Create((left, right) =>
            left.Kind != right.Kind ? left.Kind.CompareTo(right.Kind) :
            left.Id.Value.CompareTo(right.Id.Value));
        var keys = resources.Select(item => new ResourceKey(item.Kind,
            new ResourceId(item.Id))).ToArray();
        var degree = keys.ToDictionary(key => key, _ => 0);
        var children = keys.ToDictionary(key => key, _ => new List<ResourceKey>());
        foreach (var edge in dependencies)
        {
            var consumer = new ResourceKey(edge.ConsumerKind,
                new ResourceId(edge.ConsumerResourceId));
            var provider = new ResourceKey(edge.ProviderKind,
                new ResourceId(edge.ProviderResourceId));
            if (!degree.ContainsKey(consumer) || !degree.ContainsKey(provider))
                throw Bad("boot dependency refers to absent resource");
            degree[consumer]++;
            children[provider].Add(consumer);
        }
        var ready = new SortedSet<ResourceKey>(keys.Where(key =>
            degree[key] == 0), compare);
        var order = new Dictionary<ResourceKey, int>();
        while (ready.Count != 0)
        {
            var provider = ready.Min;
            ready.Remove(provider);
            order.Add(provider, order.Count);
            foreach (var consumer in children[provider])
                if (--degree[consumer] == 0) ready.Add(consumer);
        }
        if (order.Count != keys.Length)
            throw Bad("boot resource dependency cycle");
        return order;
    }
}
