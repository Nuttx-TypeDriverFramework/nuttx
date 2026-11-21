using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record ResolvedModule(string MetadataPath,
    PackageModuleDefinition Definition, IReadOnlyList<PackageBindingDefinition> SelectedBindings);
internal sealed record ResolvedModuleSet(IReadOnlyList<ResolvedModule> Modules,
    IReadOnlyList<PackageBindingDefinition> Bindings);

internal static class ModuleCatalogResolver
{
    internal static ResolvedModuleSet Read(IEnumerable<string> metadataPaths,
        IReadOnlySet<string> enabledKconfigSymbols, uint sdkAbi, uint schemaAbi,
        IReadOnlyDictionary<string, string> selectedPins)
    {
        var modules = new Dictionary<string, (string Path, PackageModuleDefinition Module)>(StringComparer.Ordinal);
        var packages = new Dictionary<string, string>(StringComparer.Ordinal);
        var selectedOrder = new List<string>();
        var selectedIndex = 0;
        foreach (var input in metadataPaths)
        {
            var path = Path.GetFullPath(input);
            if (Path.GetFileName(path) != "module.json" || !File.Exists(path))
                throw Error($"missing canonical module.json {path}");
            var module = PackageModuleReader.Read(path);
            var root = Path.GetDirectoryName(path)!;
            if (module.SdkAbi != sdkAbi || module.SchemaAbi != schemaAbi ||
                !Directory.Exists(Path.Combine(root, module.SourceDir)) ||
                !Directory.Exists(Path.Combine(root, module.SchemaDir)) ||
                module.HostProject is not null && !File.Exists(Path.Combine(root, module.HostProject)))
                throw Error($"invalid pinned package source/schema/ABI {module.Target}");
            foreach (var binding in module.Bindings)
                if (!File.Exists(Path.Combine(root, binding.AdapterHeader)))
                    throw Error($"missing adapter header {module.Target}:{binding.AdapterHeader}");
            if (!modules.TryAdd(module.Target, (path, module)))
                throw Error($"duplicate module target {module.Target}");
            if (!selectedPins.TryGetValue($"NUTTX_SELECTED_{selectedIndex}_TARGET",
                    out var pinnedTarget) || pinnedTarget != module.Target ||
                !selectedPins.TryGetValue($"NUTTX_SELECTED_{selectedIndex}_VERSION",
                    out var pinnedVersion) || pinnedVersion != module.Version ||
                !selectedPins.TryGetValue($"NUTTX_SELECTED_{selectedIndex}_PACKAGE_NAME",
                    out var packageName) || string.IsNullOrWhiteSpace(packageName))
                throw Error($"selected module target/package pin differs {module.Target}");
            packages.Add(module.Target, packageName);
            selectedOrder.Add(module.Target);
            selectedIndex++;
        }

        var positions = selectedOrder.Select((target, index) => (target, index))
            .ToDictionary(item => item.target, item => item.index, StringComparer.Ordinal);
        foreach (var target in selectedOrder)
            foreach (var dependency in modules[target].Module.Depends)
                if (!positions.TryGetValue(dependency.Target, out var position) ||
                    position >= positions[target])
                    throw Error($"selected manifest is not dependency ordered: {target}->{dependency.Target}");

        var ordered = new List<ResolvedModule>();
        var active = new HashSet<string>(StringComparer.Ordinal);
        var done = new HashSet<string>(StringComparer.Ordinal);
        void Visit(string target)
        {
            if (done.Contains(target)) return;
            if (!modules.TryGetValue(target, out var entry))
                throw Error($"unselected module dependency {target}");
            if (!active.Add(target)) throw Error($"module dependency cycle at {target}");
            foreach (var dependency in entry.Module.Depends.OrderBy(item => item.Target,
                StringComparer.Ordinal))
            {
                if (!modules.TryGetValue(dependency.Target, out var selectedDependency) ||
                    !packages.TryGetValue(dependency.Target,
                        out var selectedPackage) ||
                    selectedPackage != dependency.Package ||
                    !AtLeast(selectedDependency.Module.Version, dependency.Version))
                    throw Error($"selected dependency is below package minimum: {target}->{dependency.Target}");
                Visit(dependency.Target);
            }
            active.Remove(target);
            done.Add(target);
            var selected = entry.Module.Bindings.Where(binding =>
                binding.KconfigSymbol is null || enabledKconfigSymbols.Contains(binding.KconfigSymbol))
                .OrderBy(binding => binding.BindingId).ToArray();
            ordered.Add(new(entry.Path, entry.Module, selected));
        }
        foreach (var target in selectedOrder) Visit(target);

        var boards = ordered.Count(item => item.Definition.Kind == "BOARD");
        var socs = ordered.Count(item => item.Definition.Kind == "SOC");
        if (boards != 1 || socs != 1)
            throw Error("selected product requires exactly one Board and SoC module");
        var bindings = ordered.SelectMany(item => item.SelectedBindings).ToArray();
        if (bindings.GroupBy(binding => binding.BindingId).Any(group => group.Count() != 1))
            throw Error("duplicate selected binding identity");
        return new(ordered, bindings);
    }

    private static InvalidDataException Error(string detail) =>
        new($"OSCFG_BINDING_VERSION: {detail}");

    private static bool AtLeast(string selected, string minimum)
    {
        static (Version Core, string? Pre) Parse(string value)
        {
            var build = value.IndexOf('+');
            if (build >= 0) value = value[..build];
            var dash = value.IndexOf('-');
            var core = dash >= 0 ? value[..dash] : value;
            if (!Version.TryParse(core, out var version) || version.Build < 0)
                throw Error("invalid pinned package version");
            return (version, dash >= 0 ? value[(dash + 1)..] : null);
        }
        var actual = Parse(selected);
        var required = Parse(minimum);
        var order = actual.Core.CompareTo(required.Core);
        if (order != 0) return order > 0;
        if (actual.Pre is null) return true;
        if (required.Pre is null) return false;
        var left = actual.Pre.Split('.');
        var right = required.Pre.Split('.');
        for (var i = 0; i < Math.Min(left.Length, right.Length); i++)
        {
            var ln = ulong.TryParse(left[i], out var l);
            var rn = ulong.TryParse(right[i], out var r);
            order = ln && rn ? l.CompareTo(r) : ln ? -1 : rn ? 1 :
                string.CompareOrdinal(left[i], right[i]);
            if (order != 0) return order > 0;
        }
        return left.Length >= right.Length;
    }
}
