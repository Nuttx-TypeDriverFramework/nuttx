using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class ConfigTargetBuilder
{
    internal static SelectedTargetFacts Build(ConfigPreflightResult input,
        IReadOnlyList<GeneratedPackageBinding> requestedPackages)
    {
        var soc = input.Modules.Modules.Single(item =>
            item.Definition.Kind == "SOC");
        var board = input.Modules.Modules.Single(item =>
            item.Definition.Kind == "BOARD");
        var model = soc.Definition.Soc?.SiliconSelectionSymbol;
        if (string.IsNullOrEmpty(model) ||
            !input.EnabledKconfigSymbols.Contains("CONFIG_" + model))
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: exact selected silicon Kconfig is absent");
        var siliconField = input.Schema.TargetFactRoles.Single(item =>
            item.Role == "SiliconPlatformId").Field;
        var nativeSilicon = input.TargetAbi.NativeScalars.Where(item =>
            item.Source.ModuleTarget == soc.Definition.Target &&
            item.Source.Field == siliconField &&
            item.Source.WordPart == "whole").ToArray();
        if (nativeSilicon.Length != 1 ||
            nativeSilicon[0].Value !=
                input.PackageFacts.ExpectedSiliconPlatformId)
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: selected silicon Kconfig/native ID differs");
        var target = new TargetIdentity(soc.Definition.Target, model,
            board.Definition.Target, "unknown");
        var spiTarget = input.Schema.HostRoles.Single(item =>
            item.RoleType == nameof(SpiTarget));
        var spiController = input.Schema.HostRoles.Single(item =>
            item.RoleType == nameof(SpiController));
        var selectedTarget = board.SelectedBindings.SingleOrDefault(item =>
            item.BindingId == spiTarget.PrimaryBindingId);
        var transportId = checked(input.Schema.BindingCatalog.SubbindingBase +
            spiTarget.FamilyId * input.Schema.BindingCatalog.FamilyStride +
            input.Schema.BindingCatalog.TransportPolicyLocalId);
        var selectedTransport = board.SelectedBindings.SingleOrDefault(item =>
            item.BindingId == transportId);
        var coreInputs = HostProjection.InputRoots(input.Schema)
            .ToDictionary(item => item.Key);
        var targetCore = spiTarget.ConnectionRecord is SourceKey targetRoot ?
            coreInputs[targetRoot].RootInput : null;
        var transportCore = coreInputs[new SourceKey(0, 2000)].RootInput;
        if (input.PackageFacts.SpiChipSelects.Count != 0 &&
            (selectedTarget is null || selectedTransport is null ||
             targetCore is null || transportCore is null ||
             selectedTarget.InputRoot != spiTarget.ConnectionRecord ||
             selectedTarget.SchemaMajor != targetCore.SchemaMajor ||
             selectedTarget.SchemaMinor != targetCore.SchemaMinor ||
             selectedTarget.FamilyId != spiTarget.FamilyId ||
             selectedTarget.BindingRole != spiTarget.BindingRole ||
             selectedTarget.ParentFamilyId != spiController.FamilyId ||
             selectedTarget.ParentBindingRole != spiController.BindingRole ||
             selectedTarget.ParentConnectionRole != spiController.RoleType ||
             selectedTarget.ConnectionRecord != spiTarget.ConnectionRecord ||
             selectedTarget.OptionKind !=
                 input.Schema.OptionKinds["DEVICE_DEFAULT"] ||
             selectedTarget.AdapterSignature != "BSP_FIXED_V1" ||
             selectedTransport.InputRoot != new SourceKey(0, 2000) ||
             selectedTransport.SchemaMajor != transportCore.SchemaMajor ||
             selectedTransport.SchemaMinor != transportCore.SchemaMinor ||
             selectedTransport.FamilyId != spiTarget.FamilyId ||
             selectedTransport.BindingRole != spiTarget.BindingRole ||
             selectedTransport.ParentFamilyId != 0 ||
             selectedTransport.ParentBindingRole != 0 ||
             selectedTransport.ParentConnectionRole is not null ||
             selectedTransport.ConnectionRecord is not null ||
             selectedTransport.OptionKind !=
                 input.Schema.OptionKinds["DEVICE_DEFAULT"] ||
             selectedTransport.AdapterSignature != "BSP_FIXED_V1"))
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: selected SPI target/transport declarations differ from core template");
        var bindings = CompiledBindingCatalog.Selected(input);
        var provenance = TargetProvenanceCompiler.Compile(input, bindings);
        return PackageFactsReader.BuildTarget(input.Schema,
            input.PackageFacts, target, provenance, input.Budgets,
            bindings, CompiledBindingCatalog.CoreModuleTarget,
            input.ProductInterfaceManifestPath, input.Modules,
            requestedPackages);
    }
}
