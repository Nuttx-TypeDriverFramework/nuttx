using System.Collections.Concurrent;
using System.Reflection;
using System.Runtime.Loader;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CSConfig.AuthorCompiler;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Text;

namespace CSConfig.Runtime;

internal static partial class SidecarCatalogLoader
{
    private static readonly HashSet<string> ExcludedDirs = new(StringComparer.OrdinalIgnoreCase)
    {
        ".git", ".svn", "temp", "build", "_build", "out", "bin", "obj",
        "cmakefiles", "node_modules", "vendor", "_deps", "generated"
    };

    private static readonly Regex SidecarFileRegex =
        new(@"^CSConfig(?:[.-][A-Za-z0-9_]+)?\.cs$", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex DefconfigIncludeRegex =
        new(@"^#include\s+(?:""([^""]+)""|<([^>]+)>)\s*$", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex NamespaceRegex =
        new(@"(?m)^\s*namespace\s+([\w.@]+)\s*;", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex StaticClassRegex =
        new(@"(?m)^\s*(?:(?:internal|public|partial|static)\s+)*\bstatic\s+(?:partial\s+)?class\s+(@?\w+)", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex ObjectRootClassRegex =
        new(@"(?m)^\s*(?:(?:internal|public|sealed|partial)\s+)*class\s+(@?\w+)(?:\s*\([^)]*\))?\s*:\s*(?:(?:global::)?CSConfig\.Runtime\.)?Menu\b", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex AnyClassRegex =
        new(@"(?m)^\s*(?:(?:internal|public|sealed|partial)\s+)*class\s+(@?\w+)", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex ExplicitEnumRegex =
        new(@"(?m)^\s*(?:(?:internal|public|private)\s+)?enum\s+(\w+)", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex OptionCallRegex =
        new(@"\b\w+\.Option\(\s*(\w+)\.(\w+)\s*,\s*""([A-Za-z0-9_]+)""", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex ExplicitTypedConfigRegex =
        new(@"\b(?:Config|Computed)<(bool|int|string|Hex|Tristate)>\s*\(\s*""([A-Za-z0-9_]+)""", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex InferredConfigRegex =
        new(@"\bConfig\s*\(\s*""([A-Za-z0-9_]+)""\s*,\s*""(?:\\.|[^""\\])*""\s*,\s*(true\b|false\b|-?\d+\b|""|new\s+Hex\b|Tristate\.)", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private static readonly Regex SymbolWordRegex =
        new(@"[A-Za-z][A-Za-z0-9]*|[0-9]+", RegexOptions.Compiled | RegexOptions.CultureInvariant);

    private sealed record DiscoveredSidecar(string LogicalSource, string FullPath, string RawText, string DeclaredType, bool HasMenuCtor);

    public sealed record SelectedCatalogBuildResult(
        string CachedDllPath,
        string RulesId,
        string[] SoftwareInputPaths,
        ConfigModule[] Modules);

    private sealed class SidecarLoadContext() : AssemblyLoadContext(null, isCollectible: false)
    {
        protected override Assembly? Load(AssemblyName assemblyName)
        {
            if (string.Equals(assemblyName.Name, typeof(IMenu).Assembly.GetName().Name, StringComparison.Ordinal))
                return typeof(IMenu).Assembly;
            return null;
        }
    }

    private static readonly ConcurrentDictionary<string, ConfigModule[]> LoadedByHash = new(StringComparer.Ordinal);

    public static readonly string DefaultRepoRoot = ResolveDefaultRepoRoot();

    private static readonly Lazy<ConfigModule> CachedExampleModule = new(CompileExampleModule);

    private static string ResolveDefaultRepoRoot()
    {
        foreach (var attr in typeof(SidecarCatalogLoader).Assembly.GetCustomAttributes<AssemblyMetadataAttribute>())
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

    public static ConfigModule LoadAuthoringExampleModule() => CachedExampleModule.Value;

    public static void RegisterDefault(Action<string, Action<IMenu>> add) =>
        RegisterRepo(DefaultRepoRoot, add);

    public static void RegisterRepo(string? repoRoot, Action<string, Action<IMenu>> add)
    {
        string resolvedRoot = !string.IsNullOrWhiteSpace(repoRoot) &&
                              File.Exists(Path.Combine(repoRoot, "nuttx", "CSConfig.cs")) &&
                              Directory.Exists(Path.Combine(repoRoot, "apps"))
            ? Path.GetFullPath(repoRoot)
            : DefaultRepoRoot;

        var roots = new (string Prefix, string RootDir, bool IsModule)[]
        {
            ("apps", Path.Combine(resolvedRoot, "apps"), false),
            ("nuttx", Path.Combine(resolvedRoot, "nuttx"), false)
        };
        string externals = Path.Combine(resolvedRoot, "nuttx", "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        ConfigModule[] modules;
        if (TryLoadViaFastStat(roots, externals, rootDefconfigPath: null, out string fastDll, out string fastHash, out _, out _))
        {
            modules = LoadedByHash.GetOrAdd(fastHash, _ => LoadModulesFromImmutablePath(fastDll));
        }
        else
        {
            var sidecars = DiscoverAll(roots, out var visitedDirs);
            var (_, hash, mods) = GetOrCompileCatalog(sidecars, externals, roots);
            WriteFastStat(roots, externals, rootDefconfigPath: null, rulesId: null, visitedDirs, sidecars, hash);
            modules = mods;
        }

        foreach (var mod in modules)
            add(mod.Source, mod.Define);
    }

    public static SelectedCatalogBuildResult BuildSelected(
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
        string externalSymbolsPath,
        string rootDefconfigPath)
    {
        if (TryLoadViaFastStat(roots, externalSymbolsPath, rootDefconfigPath,
                out string fastDll, out string fastHash, out string? fastRulesId, out string[] fastInputs) &&
            fastRulesId != null)
        {
            var fastMods = LoadedByHash.GetOrAdd(fastHash, _ => LoadModulesFromImmutablePath(fastDll));
            return new SelectedCatalogBuildResult(fastDll, fastRulesId, fastInputs, fastMods);
        }

        var sidecars = DiscoverAll(roots, out var visitedDirs);

        using var rulesSha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        var defconfigFiles = new List<string>();
        void RecordRuleInput(string name, string text)
        {
            rulesSha.AppendData(Encoding.UTF8.GetBytes(name));
            rulesSha.AppendData([0]);
            rulesSha.AppendData(Encoding.UTF8.GetBytes(NormalizeNewlines(text)));
            rulesSha.AppendData([0]);
        }
        rulesSha.AppendData("CSConfig selected rules v1\0"u8);
        RecordDefconfigChain(RecordRuleInput, Path.GetFullPath(rootDefconfigPath), defconfigFiles);
        foreach (var item in sidecars)
            RecordRuleInput(item.LogicalSource, item.RawText);
        string rulesId = Convert.ToHexStringLower(rulesSha.GetHashAndReset());

        var (dllPath, hash, modules) = GetOrCompileCatalog(sidecars, externalSymbolsPath, roots);
        string[] softwareInputs = sidecars.Select(s => s.FullPath).ToArray();
        WriteFastStat(roots, externalSymbolsPath, rootDefconfigPath, rulesId, visitedDirs, sidecars, hash, defconfigFiles);
        return new SelectedCatalogBuildResult(dllPath, rulesId, softwareInputs, modules);
    }

    public static ConfigModule[] LoadModulesFromDllPath(string dllPath, string? immutableCacheDllPath = null)
    {
        if (!string.IsNullOrWhiteSpace(immutableCacheDllPath) && File.Exists(immutableCacheDllPath))
        {
            string cacheKey = Path.GetFileNameWithoutExtension(immutableCacheDllPath);
            return LoadedByHash.GetOrAdd(cacheKey, _ => LoadModulesFromImmutablePath(Path.GetFullPath(immutableCacheDllPath)));
        }
        byte[] bytes = File.ReadAllBytes(dllPath);
        string fileHash = Convert.ToHexStringLower(SHA256.HashData(bytes));
        return LoadedByHash.GetOrAdd(fileHash, _ => LoadModulesBytes(bytes));
    }

    private static ConfigModule CompileExampleModule()
    {
        string examplePath = Path.Combine(DefaultRepoRoot, "nuttx", "tools", "CSConfig", "Runtime", "Examples", "Sum", "CSConfig.cs");
        string rawText = File.ReadAllText(examplePath, Encoding.UTF8);
        string declared = DeclaredType(examplePath, rawText);
        bool hasCtor = HasMenuConstructor(declared, rawText);
        const string logicalKey = "nuttx/tools/CSConfig/Runtime/Examples/Sum/CSConfig.cs";
        string catalogSource = BuildCatalogSource([(logicalKey, declared, hasCtor)]);

        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendString(sha, "CSConfig.Example.v1");
        AppendString(sha, typeof(IMenu).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendString(sha, NormalizeNewlines(rawText));
        string hash = Convert.ToHexStringLower(sha.GetHashAndReset());

        string dllPath = CSConfigCache.GetOrBuildDll("sidecars", "example-" + hash, peStream =>
        {
            var exampleTree = CSharpSyntaxTree.ParseText(SourceText.From(rawText, Encoding.UTF8), RoslynCompiler.ParseOptions, path: examplePath);
            var catalogTree = CSharpSyntaxTree.ParseText(SourceText.From(catalogSource, Encoding.UTF8), RoslynCompiler.ParseOptions, path: "__Catalog.g.cs");
            var stage1 = RoslynCompiler.CreateCompilation("ExampleStage1", [exampleTree, catalogTree], optimizationLevel: OptimizationLevel.Debug);
            var loweredExample = LowerTree(stage1, exampleTree);
            RoslynCompiler.EmitAssembly("CSConfigExample_" + hash[..12], [loweredExample, catalogTree], null, null, peStream);
        });

        return LoadModulesFromDllPath(dllPath).Single();
    }

    private static (string DllPath, string Hash, ConfigModule[] Modules) GetOrCompileCatalog(
        IReadOnlyList<DiscoveredSidecar> sidecars,
        string externalSymbolsPath,
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots)
    {
        ValidateNames(sidecars);

        string externalRaw = File.Exists(externalSymbolsPath) ? File.ReadAllText(externalSymbolsPath, Encoding.UTF8) : "";
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendString(sha, "CSConfig.Sidecars.v3");
        AppendString(sha, typeof(IMenu).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendString(sha, NormalizeNewlines(externalRaw));
        foreach (var item in sidecars)
        {
            AppendString(sha, item.LogicalSource);
            AppendString(sha, NormalizeNewlines(item.RawText));
        }
        string hash = Convert.ToHexStringLower(sha.GetHashAndReset());

        string dllPath = CSConfigCache.GetOrBuildDll("sidecars", hash, peStream =>
        {
            var kinds = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string ext in NormalizeNewlines(externalRaw).Split('\n', StringSplitOptions.RemoveEmptyEntries))
                kinds[ext] = "string";

            var enumBlocks = new List<string>();
            foreach (var item in sidecars)
            {
                foreach (var (sym, kind) in AuthoredSymbols(item.RawText))
                    kinds[sym] = kind;
                enumBlocks.AddRange(ChoiceEnums(item.DeclaredType, item.RawText));
            }

            string symbolsCode = BuildSymbolCatalogSource(kinds, enumBlocks);
            string catalogCode = BuildCatalogSource(sidecars.Select(s => (s.LogicalSource, s.DeclaredType, s.HasMenuCtor)));

            var sidecarTrees = new SyntaxTree[sidecars.Count];
            Parallel.For(0, sidecars.Count, i =>
            {
                var item = sidecars[i];
                sidecarTrees[i] = CSharpSyntaxTree.ParseText(
                    SourceText.From(item.RawText, Encoding.UTF8),
                    RoslynCompiler.ParseOptions,
                    path: item.LogicalSource);
            });

            var symbolsTree = CSharpSyntaxTree.ParseText(
                SourceText.From(symbolsCode, Encoding.UTF8),
                RoslynCompiler.ParseOptions,
                path: "__Symbols.g.cs");
            var catalogTree = CSharpSyntaxTree.ParseText(
                SourceText.From(catalogCode, Encoding.UTF8),
                RoslynCompiler.ParseOptions,
                path: "__WorkspaceDescriptions.g.cs");

            var stage1Trees = new SyntaxTree[sidecarTrees.Length + 2];
            Array.Copy(sidecarTrees, stage1Trees, sidecarTrees.Length);
            stage1Trees[^2] = symbolsTree;
            stage1Trees[^1] = catalogTree;

            var stage1 = RoslynCompiler.CreateCompilation("SidecarStage1_" + hash[..12], stage1Trees, optimizationLevel: OptimizationLevel.Debug);

            var loweredTrees = new SyntaxTree[sidecarTrees.Length + 2];
            Exception? firstLoweringError = null;
            Parallel.For(0, sidecarTrees.Length, (i, loopState) =>
            {
                try
                {
                    loweredTrees[i] = LowerTree(stage1, sidecarTrees[i]);
                }
                catch (Exception ex)
                {
                    Interlocked.CompareExchange(ref firstLoweringError, ex, null);
                    loopState.Stop();
                }
            });
            if (firstLoweringError != null)
                throw new InvalidDataException(firstLoweringError.Message, firstLoweringError);

            loweredTrees[^2] = symbolsTree;
            loweredTrees[^1] = catalogTree;

            string MapLogicalPath(string path)
            {
                foreach (var (prefix, rootDir, _) in roots)
                {
                    string slashPrefix = prefix + "/";
                    if (path.StartsWith(slashPrefix, StringComparison.Ordinal))
                        return Path.Combine(rootDir, path[slashPrefix.Length..]);
                }
                return path;
            }

            RoslynCompiler.EmitAssembly("WorkspaceDescriptions_" + hash[..12], loweredTrees, null, null, peStream, MapLogicalPath);
        }, enableReadyToRun: true);

        var modules = LoadedByHash.GetOrAdd(hash, _ => LoadModulesFromImmutablePath(dllPath));
        return (dllPath, hash, modules);
    }

    private static ConfigModule[] LoadModulesFromImmutablePath(string fullDllPath)
    {
        var assembly = AssemblyLoadContext.Default.LoadFromAssemblyPath(Path.GetFullPath(fullDllPath));
        var entry = assembly.GetType("WorkspaceDescriptions", throwOnError: true)!;
        var getter = entry.GetMethod("Modules", BindingFlags.Public | BindingFlags.Static)!
            .CreateDelegate<Func<ConfigModule[]>>();
        return getter();
    }

    private static ConfigModule[] LoadModulesBytes(byte[] dllBytes)
    {
        using var ms = new MemoryStream(dllBytes, writable: false);
        var alc = new SidecarLoadContext();
        var assembly = alc.LoadFromStream(ms);
        var entry = assembly.GetType("WorkspaceDescriptions", throwOnError: true)!;
        var getter = entry.GetMethod("Modules", BindingFlags.Public | BindingFlags.Static)!
            .CreateDelegate<Func<ConfigModule[]>>();
        return getter();
    }

    private static SyntaxTree LowerTree(CSharpCompilation stage1, SyntaxTree tree)
    {
        var root = tree.GetRoot();
        var syntaxError = tree.GetDiagnostics().FirstOrDefault(d => d.Severity == DiagnosticSeverity.Error);
        if (syntaxError != null)
            throw new InvalidDataException(syntaxError.ToString());

        var directive = root.DescendantTrivia(descendIntoTrivia: true)
            .FirstOrDefault(t => t.IsKind(SyntaxKind.IfDirectiveTrivia));
        if (directive.RawKind != 0)
            throw BranchBinder.Error(directive.GetLocation(), "conditional compilation in an author module is unsupported; use a C# condition.");

        var changes = new List<TextChange>();
        var binder = new BranchBinder(stage1, tree);
        foreach (var statement in root.DescendantNodes().OfType<StatementSyntax>())
            binder.Lower(statement, changes);

        if (changes.Count == 0)
            return tree;

        var updatedText = tree.GetText().WithChanges(changes.OrderBy(c => c.Span.Start).ThenBy(c => c.Span.Length));
        return CSharpSyntaxTree.ParseText(updatedText, RoslynCompiler.ParseOptions, path: tree.FilePath);
    }

    private static List<DiscoveredSidecar> DiscoverAll(
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
        out List<string> visitedDirs)
    {
        var results = new List<DiscoveredSidecar>();
        var dirs = new List<string>();
        foreach (var (prefix, rootDir, isModule) in roots)
        {
            string fullRoot = Path.GetFullPath(rootDir);
            string toolsCsConfig = Path.Combine(fullRoot, "tools", "CSConfig");
            foreach (string file in EnumerateSidecars(fullRoot, toolsCsConfig, isModule, dirs))
            {
                string rel = Path.GetRelativePath(fullRoot, file).Replace('\\', '/');
                string logical = prefix + "/" + rel;
                string raw = File.ReadAllText(file, Encoding.UTF8);
                string declared = DeclaredType(file, raw);
                bool hasCtor = HasMenuConstructor(declared, raw);
                results.Add(new DiscoveredSidecar(logical, file, raw, declared, hasCtor));
            }
        }
        visitedDirs = dirs;
        return results;
    }

    private static IEnumerable<string> EnumerateSidecars(string rootDir, string toolsCsConfig, bool isModule, List<string> visitedDirs)
    {
        if (!Directory.Exists(rootDir))
            yield break;

        var cmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
        var stack = new Stack<string>();
        stack.Push(rootDir);

        while (stack.Count > 0)
        {
            string folder = stack.Pop();
            visitedDirs.Add(folder);
            string[] subdirs = Directory.GetDirectories(folder);
            Array.Sort(subdirs, (a, b) => string.CompareOrdinal(Path.GetFileName(a), Path.GetFileName(b)));

            // Push in reverse so Pop visits in ascending ordinal order.
            for (int i = subdirs.Length - 1; i >= 0; i--)
            {
                string sub = subdirs[i];
                string name = Path.GetFileName(sub);
                if (ExcludedDirs.Contains(name)) continue;
                if (name.StartsWith('.') ||
                    name.StartsWith("build-", StringComparison.OrdinalIgnoreCase) ||
                    name.StartsWith("cmake-build-", StringComparison.OrdinalIgnoreCase))
                    continue;
                if (string.Equals(sub, toolsCsConfig, cmp)) continue;
                if (isModule && File.Exists(Path.Combine(sub, "module.json"))) continue;
                stack.Push(sub);
            }

            string[] files = Directory.GetFiles(folder);
            Array.Sort(files, (a, b) => string.CompareOrdinal(Path.GetFileName(a), Path.GetFileName(b)));
            foreach (string file in files)
            {
                string name = Path.GetFileName(file);
                if (SidecarFileRegex.IsMatch(name))
                    yield return file;
            }
        }
    }

    private static string ComputeFastStatPath(
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
        string externalSymbolsPath,
        string? rootDefconfigPath)
    {
        using var sha = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        AppendString(sha, "CSConfig.FastStat.v1");
        AppendString(sha, typeof(IMenu).Assembly.ManifestModule.ModuleVersionId.ToString("N"));
        AppendString(sha, Path.GetFullPath(externalSymbolsPath));
        AppendString(sha, rootDefconfigPath == null ? "" : Path.GetFullPath(rootDefconfigPath));
        foreach (var (prefix, rootDir, isModule) in roots)
            AppendString(sha, $"{prefix}={Path.GetFullPath(rootDir)}:{isModule}");
        string key = Convert.ToHexStringLower(sha.GetHashAndReset());
        return Path.Combine(CSConfigCache.Root, "sidecars", "stat-" + key + ".txt");
    }

    private static bool TryLoadViaFastStat(
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
        string externalSymbolsPath,
        string? rootDefconfigPath,
        out string dllPath,
        out string sidecarHash,
        out string? rulesId,
        out string[] softwareInputs)
    {
        dllPath = "";
        sidecarHash = "";
        rulesId = null;
        softwareInputs = [];
        try
        {
            string statPath = ComputeFastStatPath(roots, externalSymbolsPath, rootDefconfigPath);
            if (!File.Exists(statPath)) return false;
            string[] lines = File.ReadAllLines(statPath, Encoding.UTF8);
            if (lines.Length < 2) return false;
            string[] header = lines[0].Split('|');
            if (header.Length != 2 || header[0].Length == 0) return false;
            sidecarHash = header[0];
            rulesId = header[1].Length == 0 ? null : header[1];
            dllPath = Path.Combine(CSConfigCache.Root, "sidecars", sidecarHash + ".dll");
            if (!File.Exists(dllPath)) return false;

            var inputs = new List<string>();
            for (int i = 1; i < lines.Length; i++)
            {
                string[] parts = lines[i].Split('|');
                switch (parts[0])
                {
                    case "DIR" when parts.Length == 3:
                        if (!Directory.Exists(parts[1])) return false;
                        if (Directory.GetLastWriteTimeUtc(parts[1]).Ticks != long.Parse(parts[2], System.Globalization.CultureInfo.InvariantCulture))
                            return false;
                        break;
                    case "EXT" when parts.Length == 4:
                    case "DEF" when parts.Length == 4:
                    case "FILE" when parts.Length == 4:
                        var fi = new FileInfo(parts[1]);
                        if (!fi.Exists)
                        {
                            if (parts[0] == "EXT" && parts[2] == "-1")
                                break;
                            return false;
                        }
                        if (fi.Length != long.Parse(parts[2], System.Globalization.CultureInfo.InvariantCulture) ||
                            fi.LastWriteTimeUtc.Ticks != long.Parse(parts[3], System.Globalization.CultureInfo.InvariantCulture))
                            return false;
                        if (parts[0] == "FILE")
                            inputs.Add(parts[1]);
                        break;
                    default:
                        return false;
                }
            }
            softwareInputs = inputs.ToArray();
            return true;
        }
        catch
        {
            return false;
        }
    }

    private static void WriteFastStat(
        IReadOnlyList<(string Prefix, string RootDir, bool IsModule)> roots,
        string externalSymbolsPath,
        string? rootDefconfigPath,
        string? rulesId,
        List<string> visitedDirs,
        List<DiscoveredSidecar> sidecars,
        string sidecarHash,
        List<string>? defconfigFiles = null)
    {
        try
        {
            string statPath = ComputeFastStatPath(roots, externalSymbolsPath, rootDefconfigPath);
            Directory.CreateDirectory(Path.GetDirectoryName(statPath)!);
            var sb = new StringBuilder();
            sb.Append(sidecarHash).Append('|').Append(rulesId ?? "").Append('\n');
            var extFi = new FileInfo(Path.GetFullPath(externalSymbolsPath));
            sb.Append("EXT|").Append(extFi.FullName).Append('|')
              .Append(extFi.Exists ? extFi.Length : -1L).Append('|')
              .Append(extFi.Exists ? extFi.LastWriteTimeUtc.Ticks : 0L).Append('\n');
            if (defconfigFiles != null)
            {
                foreach (string df in defconfigFiles)
                {
                    var dfi = new FileInfo(df);
                    sb.Append("DEF|").Append(dfi.FullName).Append('|').Append(dfi.Length).Append('|')
                      .Append(dfi.LastWriteTimeUtc.Ticks).Append('\n');
                }
            }
            foreach (string dir in visitedDirs)
                sb.Append("DIR|").Append(dir).Append('|').Append(Directory.GetLastWriteTimeUtc(dir).Ticks).Append('\n');
            foreach (var sc in sidecars)
            {
                var fi = new FileInfo(sc.FullPath);
                sb.Append("FILE|").Append(fi.FullName).Append('|').Append(fi.Length).Append('|')
                  .Append(fi.LastWriteTimeUtc.Ticks).Append('\n');
            }
            string tmp = statPath + "." + Guid.NewGuid().ToString("N") + ".tmp";
            File.WriteAllText(tmp, sb.ToString(), new UTF8Encoding(false));
            File.Move(tmp, statPath, overwrite: true);
        }
        catch
        {
            // Stat index is a pure acceleration hint; ignore write races.
        }
    }

    private static void RecordDefconfigChain(Action<string, string> record, string rootDefconfig, List<string> visitedFiles)
    {
        string rootFile = Path.GetFullPath(rootDefconfig);
        string rootDir = Path.GetDirectoryName(rootFile)!;
        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        var visited = new HashSet<string>(cmp);

        void Walk(string current, string label)
        {
            string full = Path.GetFullPath(current);
            if (!visited.Add(full)) return;
            visitedFiles.Add(full);
            string text = File.ReadAllText(full, Encoding.UTF8);
            record(label, text);
            string curDir = Path.GetDirectoryName(full)!;
            foreach (string line in NormalizeNewlines(text).Split('\n'))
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
    }

    private static string DeclaredType(string path, string content)
    {
        var namespaces = NamespaceRegex.Matches(content).Select(m => m.Groups[1].Value).ToArray();
        var objectRoots = ObjectRootClassRegex.Matches(content).Select(m => m.Groups[1].Value).ToArray();
        string[] classes;
        if (objectRoots.Length > 0)
        {
            classes = [objectRoots[0]];
        }
        else
        {
            var statics = StaticClassRegex.Matches(content).Select(m => m.Groups[1].Value).ToArray();
            classes = statics.Length > 0
                ? statics
                : AnyClassRegex.Matches(content).Select(m => m.Groups[1].Value)
                    .Where(name => HasMenuConstructor(name, content)).ToArray();
        }
        if (namespaces.Length != 1 || classes.Length != 1)
            throw new InvalidDataException($"{path}: expected one file-scoped namespace and a Menu subclass, an IMenu constructor or a static Define entry");
        return namespaces[0] + "." + classes[0];
    }

    private static bool HasMenuConstructor(string fullName, string source)
    {
        int dot = fullName.LastIndexOf('.');
        string cls = Regex.Escape(dot >= 0 ? fullName[(dot + 1)..] : fullName);
        if (Regex.IsMatch(source, @"\bclass\s+" + cls + @"(?:\s*\([^)]*\))?\s*:\s*(?:(?:global::)?CSConfig\.Runtime\.)?Menu\b", RegexOptions.CultureInvariant))
            return true;
        return Regex.IsMatch(source, @"(?m)^\s*(?:(?:internal|public|private|protected|sealed|partial|class)\s+)*" +
            cls + @"\s*\(\s*(?:(?:global::)?CSConfig\.Runtime\.)?IMenu\s+\w+\s*\)", RegexOptions.CultureInvariant);
    }

    private static void ValidateNames(IReadOnlyList<DiscoveredSidecar> entries)
    {
        var types = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        var namespaces = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var item in entries)
        {
            string key = item.DeclaredType.Replace("@", "");
            if (types.TryGetValue(key, out string? otherType))
                throw new InvalidDataException($"Conflicting C# description name {item.DeclaredType}: {otherType} and {item.LogicalSource}");
            if (namespaces.TryGetValue(key, out string? otherNs))
                throw new InvalidDataException($"Conflicting C# description name {item.DeclaredType}: {otherNs} and {item.LogicalSource}");
            string[] parts = key.Split('.');
            for (int i = 1; i < parts.Length; i++)
            {
                string parent = string.Join('.', parts[..i]);
                if (types.TryGetValue(parent, out string? collided))
                    throw new InvalidDataException($"C# namespace/type collision: {item.LogicalSource} and {collided}");
                namespaces[parent] = item.LogicalSource;
            }
            types[key] = item.LogicalSource;
        }
    }

    private static IEnumerable<(string Name, string Kind)> AuthoredSymbols(string source)
    {
        foreach (Match m in OptionCallRegex.Matches(source))
            yield return (m.Groups[3].Value, "bool");
        foreach (Match m in ExplicitTypedConfigRegex.Matches(source))
            yield return (m.Groups[2].Value, m.Groups[1].Value);
        foreach (Match m in InferredConfigRegex.Matches(source))
        {
            string val = m.Groups[2].Value;
            string kind = val is "true" or "false" ? "bool"
                : val == "\"" ? "string"
                : val.StartsWith("new", StringComparison.Ordinal) ? "Hex"
                : val.StartsWith("Tristate", StringComparison.Ordinal) ? "Tristate"
                : "int";
            yield return (m.Groups[1].Value, kind);
        }
    }

    private static List<string> ChoiceEnums(string className, string text)
    {
        if (!text.Contains("sealed partial class ", StringComparison.Ordinal))
            return [];
        var explicitEnums = ExplicitEnumRegex.Matches(text).Select(m => m.Groups[1].Value).ToHashSet(StringComparer.Ordinal);
        var enumOrder = new List<string>();
        var groups = new Dictionary<string, List<string>>(StringComparer.Ordinal);
        foreach (Match m in OptionCallRegex.Matches(text))
        {
            string enumName = m.Groups[1].Value;
            string member = m.Groups[2].Value;
            if (explicitEnums.Contains(enumName)) continue;
            if (!groups.TryGetValue(enumName, out var list))
            {
                groups[enumName] = list = [];
                enumOrder.Add(enumName);
            }
            if (!list.Contains(member, StringComparer.Ordinal))
                list.Add(member);
        }
        if (enumOrder.Count == 0)
            return [];

        int dot = className.LastIndexOf('.');
        string ns = className[..dot];
        string cls = className[(dot + 1)..];
        var lines = new List<string> { $"namespace {ns}", "{", $"    internal sealed partial class {cls}", "    {" };
        foreach (string enumName in enumOrder)
            lines.Add($"        public enum {enumName} {{ {string.Join(", ", groups[enumName])} }}");
        lines.Add("    }");
        lines.Add("}");
        return lines;
    }

    private static string BuildSymbolCatalogSource(Dictionary<string, string> kinds, List<string> enumBlocks)
    {
        var aliasGroups = new Dictionary<string, List<string>>(StringComparer.Ordinal);
        foreach (string raw in kinds.Keys)
        {
            var sb = new StringBuilder();
            foreach (Match m in SymbolWordRegex.Matches(raw))
            {
                string w = m.Value;
                sb.Append(char.ToUpperInvariant(w[0]));
                if (w.Length > 1) sb.Append(w[1..].ToLowerInvariant());
            }
            string alias = sb.ToString();
            if (alias.Length == 0 || char.IsAsciiDigit(alias[0]))
                alias = "Value" + alias;
            if (!aliasGroups.TryGetValue(alias, out var list))
                aliasGroups[alias] = list = [];
            list.Add(raw);
        }

        var resolvedAliases = new SortedDictionary<string, string>(StringComparer.Ordinal);
        foreach (var (alias, group) in aliasGroups)
        {
            foreach (string raw in group)
                resolvedAliases[raw] = group.Count == 1 ? alias : raw;
        }

        var outSb = new StringBuilder();
        outSb.AppendLine("namespace CSConfig.Runtime");
        outSb.AppendLine("{");
        outSb.AppendLine("public static class Symbols");
        outSb.AppendLine("{");
        foreach (var (raw, alias) in resolvedAliases)
            outSb.AppendLine($"    public static readonly Symbol<{kinds[raw]}> {alias} = new({QuoteLiteral(raw)});");
        outSb.AppendLine("}");
        outSb.AppendLine("}");
        foreach (string line in enumBlocks)
            outSb.AppendLine(line);
        return outSb.ToString();
    }

    private static string BuildCatalogSource(IEnumerable<(string Key, string TypeName, bool HasConstructor)> entries)
    {
        var sb = new StringBuilder();
        sb.AppendLine("using CSConfig.Runtime;");
        sb.AppendLine("public static class WorkspaceDescriptions");
        sb.AppendLine("{");
        sb.AppendLine("    public static ConfigModule[] Modules() =>");
        sb.AppendLine("    [");
        foreach (var (key, typeName, hasCtor) in entries)
        {
            string factory = hasCtor
                ? $"global::CSConfig.Runtime.MenuFactory<global::{typeName}>.Define"
                : $"global::{typeName}.Define";
            sb.AppendLine($"        new({QuoteLiteral(key)}, {factory}),");
        }
        sb.AppendLine("    ];");
        sb.AppendLine("}");
        return sb.ToString();
    }

    private static string QuoteLiteral(string value) => SymbolDisplay.FormatLiteral(value, quote: true);

    private static string NormalizeNewlines(string text) =>
        text.Replace("\r\n", "\n").Replace('\r', '\n');

    private static void AppendString(IncrementalHash sha, string value)
    {
        sha.AppendData(Encoding.UTF8.GetBytes(value));
        sha.AppendData([0]);
    }
}
