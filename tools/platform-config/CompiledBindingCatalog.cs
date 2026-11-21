using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class CompiledBindingCatalog
{
    // B0's single CoreSource target and the typed framework's actual C owner.
    internal const string CoreModuleTarget = "NuttxSDK::CoreSource";
    internal const string CoreNativeTarget = "drivers";

    internal static IReadOnlyList<BindingIdentity> Selected(
        ConfigPreflightResult input)
    {
        if (!input.EnabledKconfigSymbols.Contains("CONFIG_TYPED_DRIVER_FRAMEWORK") ||
            !input.Manifest.Pins.TryGetValue("NUTTX_SELECTED_SDK_VERSION",
                out var sdkVersion) || string.IsNullOrWhiteSpace(sdkVersion))
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: typed CoreSource is not selected");
        var coreTemplates = CoreBindingTemplates.FromSchema(input.Schema);
        var coreIds = coreTemplates.Select(item => item.BindingId).ToHashSet();
        var bindings = new List<BindingIdentity>();
        foreach (var core in coreTemplates)
        {
            var selected = input.PackageFacts.CompiledBindings.SingleOrDefault(item =>
                item.BindingId == core.BindingId);
            if (selected is null)
            {
                bindings.Add(new BindingIdentity(core.BindingId,
                    core.SchemaMajor, core.SchemaMinor, 0, 0, core.OptionKind,
                    [core.Root], CoreModuleTarget, sdkVersion,
                    CoreNativeTarget, ""));
                continue;
            }
            var owners = input.Modules.Modules.Where(module =>
                module.SelectedBindings.Any(item => item.BindingId == core.BindingId)).ToArray();
            var row = owners.Length == 1 ? owners[0].SelectedBindings.Single(item =>
                item.BindingId == core.BindingId) : null;
            if (owners.Length != 1 || owners[0].Definition.Kind != "BOARD" ||
                row is null || row.InputRoot != core.Root ||
                row.OptionKind != core.OptionKind ||
                row.SchemaMajor != core.SchemaMajor ||
                row.SchemaMinor != core.SchemaMinor ||
                row.FamilyId != selected.FamilyId ||
                row.BindingRole != selected.BindingRole ||
                row.ParentFamilyId != 0 || row.ParentBindingRole != 0 ||
                row.ParentConnectionRole is not null || row.ConnectionRecord is not null ||
                row.AdapterSignature != "BSP_FIXED_V1" ||
                !input.Schema.HostRoles.Any(role =>
                    role.PrimaryBindingId == core.BindingId &&
                    role.FamilyId == selected.FamilyId &&
                    role.BindingRole == selected.BindingRole &&
                    role.ParentRoleType is null))
                throw new InvalidDataException(
                    "OSCFG_BINDING_VERSION: selected Board core binding differs from compiled template");
            bindings.Add(selected);
        }
        bindings.AddRange(input.PackageFacts.CompiledBindings.Where(item =>
            !coreIds.Contains(item.BindingId)));
        var ordered = bindings.OrderBy(binding => binding.BindingId).ToArray();
        if (ordered.GroupBy(binding => binding.BindingId)
            .Any(group => group.Count() != 1))
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: selected core/package binding ID collides");
        return ordered;
    }
}
