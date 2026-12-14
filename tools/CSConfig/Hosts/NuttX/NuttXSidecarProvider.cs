using CSConfig.Config;
using CSConfig.Runtime;

namespace CSConfig.Runtime
{
    public static partial class SidecarIndex
    {
        static partial void RegisterDefault(Action<string, Action<IMenu>> add) =>
            CSConfig.NuttX.NuttXSidecarProvider.RegisterDefault(add);
    }
}

namespace CSConfig.NuttX
{
    internal static class NuttXSidecarProvider
    {
        public static string? TryResolveDefaultRepoRoot()
        {
            if (TryFindRepoRootFrom(Directory.GetCurrentDirectory()) is { } fromCwd)
                return fromCwd;
            return TryFindRepoRootFrom(AppContext.BaseDirectory);
        }

        public static string? TryResolveRepoRootFromPath(string? path)
        {
            if (string.IsNullOrWhiteSpace(path))
                return null;
            string full = Path.GetFullPath(path);
            string? start = File.Exists(full) ? Path.GetDirectoryName(full) : full;
            return TryFindRepoRootFrom(start);
        }

        private static string? TryFindRepoRootFrom(string? startDirectory)
        {
            for (string? cur = startDirectory; !string.IsNullOrWhiteSpace(cur); cur = Path.GetDirectoryName(cur))
            {
                if (File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")))
                    return Path.GetFullPath(cur);
            }
            return null;
        }

        public static string DefaultRepoRoot =>
            TryResolveDefaultRepoRoot()
            ?? throw new InvalidOperationException("Cannot locate NuttX repository root for CSConfig sidecar catalog.");

        public static string ResolveRepoRoot(string? repoRoot)
        {
            if (string.IsNullOrWhiteSpace(repoRoot))
                return DefaultRepoRoot;
            string full = Path.GetFullPath(repoRoot);
            if (!File.Exists(Path.Combine(full, "nuttx", "CSConfig.cs")) ||
                !Directory.Exists(Path.Combine(full, "apps")))
                throw new DirectoryNotFoundException($"Invalid NuttX repository root: {repoRoot}");
            return full;
        }

        public static IReadOnlyList<SidecarRootSpec> CreateRepoRoots(string? repoRoot)
        {
            string resolvedRoot = ResolveRepoRoot(repoRoot);
            var specs = new List<SidecarRootSpec>
            {
                new("apps", Path.Combine(resolvedRoot, "apps")),
                new("nuttx", Path.Combine(resolvedRoot, "nuttx"),
                    ExcludedRelativeSubpaths: ["tools/CSConfig"])
            };
            string modulesDir = Path.Combine(resolvedRoot, "modules");
            if (Directory.Exists(modulesDir))
                specs.Add(new SidecarRootSpec("modules", modulesDir));
            return specs;
        }

        public static IReadOnlyList<(string Symbol, string LogicalSource)> DiscoverPromptlessDriverSymbols(
            string? repoRoot,
            IEnumerable<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null)
        {
            var specs = new List<SidecarRootSpec>();

            static string? ResolveTypedDir(string? root)
            {
                if (string.IsNullOrWhiteSpace(root))
                    return null;
                string fullRepo = Path.GetFullPath(root);
                return Directory.Exists(Path.Combine(fullRepo, "nuttx"))
                    ? Path.Combine(fullRepo, "nuttx", "drivers", "typed")
                    : Path.Combine(fullRepo, "drivers", "typed");
            }

            if (selectedModuleRoots != null)
            {
                bool scannedTyped = false;
                foreach (var (prefix, dir) in selectedModuleRoots)
                {
                    if (string.Equals(prefix, "nuttx/drivers/typed", StringComparison.Ordinal))
                        scannedTyped = true;
                    bool stopAtNested = prefix.StartsWith("modules/", StringComparison.Ordinal);
                    specs.Add(new SidecarRootSpec(
                        prefix,
                        dir,
                        StopAtMarkerFile: stopAtNested,
                        MarkerFileName: stopAtNested ? "module.json" : null));
                }

                if (!scannedTyped && ResolveTypedDir(repoRoot) is { } typedDir && Directory.Exists(typedDir))
                    specs.Add(new SidecarRootSpec("nuttx/drivers/typed", typedDir));
            }
            else if (!string.IsNullOrWhiteSpace(repoRoot))
            {
                string fullRepo = Path.GetFullPath(repoRoot);
                if (ResolveTypedDir(fullRepo) is { } typedDir && Directory.Exists(typedDir))
                    specs.Add(new SidecarRootSpec("nuttx/drivers/typed", typedDir));

                string modulesDir = Path.Combine(fullRepo, "modules");
                if (Directory.Exists(modulesDir))
                    specs.Add(new SidecarRootSpec("modules", modulesDir));
            }

            return specs.Count == 0
                ? []
                : SidecarInspector.DiscoverUnselectedPromptlessBoolSymbols(specs);
        }

        public static string GetExternalSymbolsPath(string? repoRoot)
        {
            string resolvedRoot = ResolveRepoRoot(repoRoot);
            return Path.Combine(resolvedRoot, "nuttx", "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        }

        public static ConfigModule[] LoadRepoModules(string? repoRoot) =>
            SidecarCompiler.CompileOrLoad(CreateRepoRoots(repoRoot), GetExternalSymbolsPath(repoRoot));

        public static void RegisterDefault(Action<string, Action<IMenu>> add)
        {
            foreach (var mod in LoadRepoModules(null))
                add(mod.Source, mod.Define);
        }

        public static CatalogBuildResult BuildSelectedCatalog(
            IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
            string externalSymbolsPath,
            string rootBaselinePath)
        {
            var specs = roots.Select(r => new SidecarRootSpec(
                r.Prefix,
                r.RootDir,
                StopAtMarkerFile: r.IsModule,
                MarkerFileName: r.IsModule ? "module.json" : null,
                ExcludedRelativeSubpaths: r.Prefix == "nuttx" ? ["tools/CSConfig"] : null)).ToArray();

            ExtraRuleInput[] extraInputs = [new ExtraRuleInput("baseline", Path.GetFullPath(rootBaselinePath))];
            return SidecarCompiler.BuildCatalog(specs, externalSymbolsPath, extraInputs);
        }

        public static ConfigModule[] LoadModulesFromDllPath(
            string dllPath,
            string? immutableCacheDllPath = null,
            string? expectedSha256 = null) =>
            SidecarCompiler.LoadModulesFromDllPath(dllPath, immutableCacheDllPath, expectedSha256);
    }
}
