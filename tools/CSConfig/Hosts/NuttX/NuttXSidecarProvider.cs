using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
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
        private static readonly Regex DefconfigIncludeRegex =
            new(@"^#include\s+(?:""([^""]+)""|<([^>]+)>)\s*$", RegexOptions.Compiled | RegexOptions.CultureInvariant);

        public static string DefaultRepoRoot { get; } = ResolveDefaultRepoRoot();

        private static string ResolveDefaultRepoRoot()
        {
            foreach (var attr in typeof(NuttXSidecarProvider).Assembly.GetCustomAttributes<AssemblyMetadataAttribute>())
            {
                if (attr.Key == "CSConfig.RepoRoot" && !string.IsNullOrWhiteSpace(attr.Value) &&
                    Directory.Exists(Path.Combine(attr.Value, "nuttx")))
                {
                    return Path.GetFullPath(attr.Value);
                }
            }

            for (string? cur = Directory.GetCurrentDirectory(); cur != null; cur = Path.GetDirectoryName(cur))
            {
                if (File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")))
                    return Path.GetFullPath(cur);
            }

            throw new InvalidOperationException("Cannot locate NuttX repository root for CSConfig sidecar catalog.");
        }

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

        private static readonly Regex PromptlessBoolConfigRegex =
            new(@"\bConfig<bool>\s*\(\s*""([A-Z0-9_]+)""\s*\)(?![^;]*\.Prompt\s*\()",
                RegexOptions.Compiled | RegexOptions.CultureInvariant | RegexOptions.Singleline);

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
            IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots = null)
        {
            var found = new Dictionary<string, string>(StringComparer.Ordinal);
            void ScanDirectory(string rootDir, string logicalPrefix)
            {
                if (!Directory.Exists(rootDir))
                    return;
                foreach (string file in Directory.EnumerateFiles(rootDir, "CSConfig*.cs", SearchOption.AllDirectories))
                {
                    string rel = Path.GetRelativePath(rootDir, file).Replace('\\', '/');
                    var parts = rel.Split('/');
                    if (parts.Any(p => p.Equals("bin", StringComparison.OrdinalIgnoreCase) ||
                                       p.Equals("obj", StringComparison.OrdinalIgnoreCase) ||
                                       p.Equals("build", StringComparison.OrdinalIgnoreCase)))
                        continue;
                    string logical = $"{logicalPrefix}/{rel}";
                    string text = File.ReadAllText(file, Encoding.UTF8);
                    foreach (Match m in PromptlessBoolConfigRegex.Matches(text))
                        found.TryAdd(m.Groups[1].Value, logical);
                }
            }

            if (!string.IsNullOrWhiteSpace(repoRoot))
            {
                string fullRepo = Path.GetFullPath(repoRoot);
                string typedDir = Directory.Exists(Path.Combine(fullRepo, "nuttx"))
                    ? Path.Combine(fullRepo, "nuttx", "drivers", "typed")
                    : Path.Combine(fullRepo, "drivers", "typed");
                ScanDirectory(typedDir, "nuttx/drivers/typed");

                string modulesDir = Path.Combine(fullRepo, "modules");
                ScanDirectory(modulesDir, "modules");
            }

            if (extraModuleRoots != null)
            {
                foreach (var (prefix, dir) in extraModuleRoots)
                    ScanDirectory(dir, prefix);
            }

            return found.OrderBy(kv => kv.Key, StringComparer.Ordinal)
                .Select(kv => (kv.Key, kv.Value))
                .ToArray();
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
            string rootDefconfigPath)
        {
            var specs = roots.Select(r => new SidecarRootSpec(
                r.Prefix,
                r.RootDir,
                StopAtMarkerFile: r.IsModule,
                MarkerFileName: r.IsModule ? "module.json" : null,
                ExcludedRelativeSubpaths: r.Prefix == "nuttx" ? ["tools/CSConfig"] : null)).ToArray();

            var extraInputs = CollectDefconfigChain(Path.GetFullPath(rootDefconfigPath));
            return SidecarCompiler.BuildCatalog(specs, externalSymbolsPath, extraInputs);
        }

        public static ConfigModule[] LoadModulesFromDllPath(string dllPath, string? immutableCacheDllPath = null) =>
            SidecarCompiler.LoadModulesFromDllPath(dllPath, immutableCacheDllPath);

        private static IReadOnlyList<ExtraRuleInput> CollectDefconfigChain(string rootDefconfig)
        {
            var results = new List<ExtraRuleInput>();
            string rootFile = Path.GetFullPath(rootDefconfig);
            string rootDir = Path.GetDirectoryName(rootFile)!;
            var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
            var visited = new HashSet<string>(cmp);

            void Walk(string current, string label)
            {
                string full = Path.GetFullPath(current);
                if (!visited.Add(full)) return;
                results.Add(new ExtraRuleInput(label, full));
                string text = File.ReadAllText(full, Encoding.UTF8);
                string curDir = Path.GetDirectoryName(full)!;
                foreach (string line in text.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n'))
                {
                    var m = DefconfigIncludeRegex.Match(line.Trim());
                    if (!m.Success) continue;
                    string target = m.Groups[1].Success ? m.Groups[1].Value : m.Groups[2].Value;
                    string parent1 = Directory.GetParent(rootDir)?.FullName ?? rootDir;
                    string parent2 = Directory.GetParent(parent1)?.FullName ?? parent1;
                    string[] candidates =
                    [
                        Path.Combine(curDir, target),
                        Path.Combine(parent2, "common", "configs", target),
                        Path.Combine(parent1, "common", target),
                        Path.Combine(rootDir, target)
                    ];
                    foreach (string candidate in candidates)
                    {
                        if (File.Exists(candidate))
                        {
                            Walk(candidate, "defconfig:" + target);
                            break;
                        }
                    }
                }
            }

            Walk(rootFile, "defconfig");
            return results;
        }
    }
}
