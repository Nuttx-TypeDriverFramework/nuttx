using System.Text.Json;
using Nuttx.PlatformConfig;

namespace Nuttx.PlatformConfig.Compiler;

internal static class TargetProvenanceCompiler
{
    internal static CapabilityProvenance Compile(ConfigPreflightResult input,
        IReadOnlyList<BindingIdentity> bindings)
    {
        var board = input.Modules.Modules.Single(item =>
            item.Definition.Kind == "BOARD");
        var fixedOwners = input.Modules.Modules.Where(item =>
            item.Definition.Kind is "SOC" or "BOARD")
            .OrderBy(item => item.Definition.Target, StringComparer.Ordinal)
            .Select(item => new
            {
                target = item.Definition.Target,
                version = item.Definition.Version,
                factsFormatVersion = 1
            }).ToArray();
        var bindingSet = JsonSerializer.Serialize(new
        {
            sdkAbi = input.Manifest.SdkAbi,
            schemaAbi = input.Manifest.SchemaAbi,
            bindings = bindings.OrderBy(item => item.ModuleTarget,
                    StringComparer.Ordinal)
                .ThenBy(item => item.ModuleVersion, StringComparer.Ordinal)
                .ThenBy(item => item.BindingId)
                .Select(item => new
                {
                    moduleTarget = item.ModuleTarget,
                    moduleVersion = item.ModuleVersion,
                    bindingId = item.BindingId,
                    schemaMajor = item.SchemaMajor,
                    schemaMinor = item.SchemaMinor,
                    roots = item.InputRoots.OrderBy(key =>
                        key.NamespaceBindingId)
                        .ThenBy(key => key.RecordId)
                        .Select(key => new
                        {
                            namespaceBindingId = key.NamespaceBindingId,
                            recordId = key.RecordId
                        }).ToArray()
                }).ToArray()
        });
        return new(bindingSet, JsonSerializer.Serialize(fixedOwners),
            $"{board.Definition.Target}@{board.Definition.Version}");
    }
}
