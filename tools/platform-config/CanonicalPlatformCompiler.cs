using System.Text;
using System.Text.Json;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class CanonicalPlatformCompiler
{
    internal static IReadOnlyDictionary<string, byte[]> Compile(
        ConfigPreflightResult inputs, SelectedTargetFacts selected,
        ConfigContext context, PlatformDescription root,
        IdentityHistory identity, HostRunOptions options)
    {
        var projector = new CanonicalProjector(context.SourceCatalog);
        var graph = CanonicalGraphNormalizer.Normalize(context, root,
            identity, projector);
        var image = CanonicalImageWriter.Write(inputs.Schema, context,
            graph, projector, inputs.TargetAbi.Layout.LittleEndian);
        var dtbFields = new DtbRecordEmitter(inputs.Schema,
            graph.Values.Project, image.DeviceId, image.DefaultIndex,
            image.ChipSelectId, entry => context.DefaultRoots[entry],
            resource => context.ResourceRoots.TryGetValue(resource,
                out var option) ? option : null,
            resource => context.ResourceFacts[resource].OptionBinding is
                { } binding ? new ContractVersion(binding.SchemaMajor,
                    binding.SchemaMinor) : throw new InvalidDataException(
                    "OSCFG_BINDING_VERSION: RESOURCE option binding is absent"));
        var dtb = DtbPlatformEmitter.Emit(inputs.Schema, graph.Root,
            dtbFields);
        CanonicalDtbEquivalence.Verify(inputs.Schema, context, graph,
            image, dtb);
        var familyConstants = inputs.Schema.Headers.SelectMany(header =>
                header.Constants)
            .Where(item => item.Key.StartsWith("OS_FAMILY_",
                StringComparison.Ordinal))
            .ToDictionary(item => item.Key, item => item.Value,
                StringComparer.Ordinal);
        var appDevices = context.DeviceFacts.Where(item =>
            item.Value.Identity.FamilyId != 0).ToArray();
        var deviceIds = appDevices.ToDictionary(item =>
            item.Value.Identity.StableName,
            item => graph.DeviceIds[item.Key].DeviceId,
            StringComparer.Ordinal);
        var families = appDevices.ToDictionary(item =>
            item.Value.Identity.StableName,
            item => item.Value.Identity.FamilyId,
            StringComparer.Ordinal);
        var enabled = appDevices.ToDictionary(item =>
            item.Value.Identity.StableName,
            item => item.Key.Enabled,
            StringComparer.Ordinal);
        var roles = appDevices.ToDictionary(item =>
            item.Value.Identity.StableName,
            item => context.Roles.TryMatch(
                item.Value.Identity, out var role) ? role.StableRoleKey :
                throw new InvalidDataException(
                    "OSCFG_BINDING_VERSION: compiled Host role is absent"),
            StringComparer.Ordinal);
        var referencedProviders = graph.Root.Resources.Select(item =>
            context.ResourceFacts[item].Provider.StableName)
            .ToHashSet(StringComparer.Ordinal);
        var providerMetadataCount = checked((uint)context.DeviceFacts.Count(item =>
            item.Key.Enabled && item.Value.Identity.FamilyId == 0 &&
            referencedProviders.Contains(item.Value.Identity.StableName)));
        var board = inputs.Modules.Modules.Single(item =>
            item.Definition.Kind == "BOARD").Definition.Board ??
            throw new InvalidDataException("OSCFG_BINDING_VERSION: selected Board declaration is absent");
        var reportRecords = new[] {
            selected.Memory.BootOnly, selected.Memory.Ready }
            .Select(stage => checked((ulong)stage.Regions + stage.Masters +
                stage.Views + stage.Edges + stage.CpuSnapshots +
                stage.Reservations + stage.Paths)).Max();
        var profile = ProductProfileCompiler.Compile(inputs.Schema,
            inputs.Profile, inputs.TargetAbi, deviceIds, families,
            roles, enabled, familyConstants, providerMetadataCount,
            board.HeapAdmitHeader is not null,
            graph.Root.BootActions.Any(action =>
                action.Provider.Kind != 0 &&
                action.Stage <= (uint)PlatformBootStage.ExternalMemory),
            checked((uint)graph.Root.Defaults.Count(item =>
                (item.OptionBindingId & 0x80000000u) != 0)),
            checked((uint)selected.Target.CompiledBindings.Count(item =>
                (item.BindingId & 0x80000000u) != 0)),
            selected.Target.Budgets, checked((uint)image.Bytes.Length),
            checked((uint)reportRecords),
            checked((uint)(graph.Root.Devices.Count +
                graph.Root.Aliases.Count)),
            checked((uint)graph.Root.Placements.Count), selected.Memory,
            context.Roles, inputs.CatalogCompiledModules);
        var files = new Dictionary<string, byte[]>(StringComparer.Ordinal)
        {
            ["platform-description.c"] = Text(
                ReadableCEmitter.Emit(inputs.Schema, image)),
            ["platform.dtb"] = dtb,
            ["platform-bsp-bindings.c"] = Text(
                BindingCatalogEmitter.Emit(inputs, selected, context, graph, image)),
            ["source-map.json"] = SourceMapWriter.Emit(context, graph,
                image),
            ["configuration-manifest.json"] = ManifestWriter.Emit(
                inputs, selected, graph, identity, image, profile,
                options.Configuration),
            ["capability-reference.json"] = CapabilityReferenceWriter.Emit(
                inputs, selected, context, graph),
            ["generated/typed/product_profile.h"] = Text(profile.Header),
            ["generated/typed/product_profile.c"] = Text(profile.Source)
        };
        return files;
    }

    private static byte[] Text(string value) =>
        new UTF8Encoding(false).GetBytes(value.Replace("\r\n", "\n"));
}
