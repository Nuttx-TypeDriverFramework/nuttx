using System.Text.Json;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record ConfigPreflightResult(AbiSchema Schema,
    JsonElement Profile, SelectedManifest Manifest,
    ResolvedModuleSet Modules, TargetAbiCatalog TargetAbi,
    SelectedPackageFacts PackageFacts,
    string ProductInterfaceManifestPath,
    IReadOnlySet<string> EnabledKconfigSymbols,
    IReadOnlyList<LinkerMemoryWindow> LinkerMemory,
    ResourceBudgets Budgets, uint CatalogCompiledModules);

// P0 consumes only the selected ModuleSdk pin and the TargetAbi producer's
// observed target-C facts. It never scans all packages or manufactures a
// TargetCapabilities budget from this product's requested allocations.
internal static class ConfigPreflight
{
    internal static ConfigPreflightResult Read(HostRunOptions options)
    {
        var manifest = SelectedManifestReader.Read(options.SelectedManifestPath);
        if (!manifest.Pins.TryGetValue("NUTTX_SELECTED_CORE_SOURCE",
                out var sourceRoot) ||
            !Path.IsPathFullyQualified(sourceRoot) ||
            !manifest.Pins.TryGetValue("NUTTX_SELECTED_PROFILE",
                out var selectedProfile) ||
            !Path.IsPathFullyQualified(selectedProfile) ||
            !Path.GetFullPath(selectedProfile).Equals(options.ProfilePath,
                StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException(
                "OSCFG_BINDING_VERSION: selected profile/core source pin differs");
        var schemaPath = Path.Combine(sourceRoot,
            "tools", "PlatformConfigSchema", "schema", "abi.schema.json");
        var schema = SchemaReader.Read(schemaPath);
        if (schema.Major != manifest.SchemaAbi)
            throw new InvalidDataException(
                "OSCFG_SCHEMA_VERSION: selected schema ABI differs");
        using var document = JsonDocument.Parse(File.ReadAllBytes(
            options.ProfilePath));
        if (document.RootElement.ValueKind != JsonValueKind.Object)
            throw new InvalidDataException("OSCFG_BUDGET: product profile must be an object");
        var profile = document.RootElement.Clone();
        var enabled = File.ReadLines(options.ResolvedConfigPath)
            .Where(line => line.StartsWith("CONFIG_", StringComparison.Ordinal) &&
                line.EndsWith("=y", StringComparison.Ordinal))
            .Select(line => line[..^2]).ToHashSet(StringComparer.Ordinal);
        var modules = ModuleCatalogResolver.Read(manifest.MetadataPaths,
            enabled, manifest.SdkAbi, manifest.SchemaAbi, manifest.Pins);
        var abi = TargetAbiCatalogReader.Read(options.TargetAbiRegistryPath,
            modules.Modules, options.TargetAbiExpectedPath,
            options.TargetAbiProvenancePath, options.TargetAbiLayoutPath,
            options.ResolvedConfigPath, options.SelectedManifestPath,
            options.ProfilePath, options.TargetCompilerPath,
            options.TargetObjcopyPath, profile, schema, schemaPath);
        var bootstrapModules = ProductProfileCompiler.Constant(abi,
            "CoreBootstrapModuleCount");
        if (!profile.TryGetProperty("Catalog", out var catalog) ||
            catalog.ValueKind != JsonValueKind.Object ||
            !catalog.TryGetProperty("CompiledModules", out var rawCompiledModules) ||
            rawCompiledModules.ValueKind != JsonValueKind.Number ||
            !rawCompiledModules.TryGetUInt32(out var compiledModules) ||
            compiledModules < bootstrapModules)
            throw new InvalidDataException(
                "OSCFG_BUDGET: Catalog.CompiledModules is missing, invalid or below the target bootstrap count");
        var facts = PackageFactsReader.ReadBase(schema, modules, abi);
        var linkerMemory = LinkerMemoryReader.Read(abi.LinkerScriptPath);
        var budgets = GrossInternalBudgetCompiler.Compile(schema,
            facts.Memory, linkerMemory);
        return new(schema, profile, manifest, modules, abi, facts,
            options.ProductInterfaceManifestPath,
            enabled, linkerMemory, budgets, compiledModules);
    }
}
