using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hosting;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed partial class ConfigWorkspace : IWorkspaceSession
{
    private const int CurrentFormatVersion = 2;

    internal sealed record Descriptor(
        int FormatVersion,
        string SourceRoot,
        string BoardConfig,
        Inputs Selection,
        string Catalog,
        ProjectIdentity? Project = null,
        string? CatalogDefinition = null);

    internal sealed record Inputs(
        string NuttxRoot,
        string AppsRoot,
        string BoardConfig,
        Board Board,
        Module[] Modules,
        ProjectIdentity? Project = null);

    internal sealed record Board(string Defconfig, string? Module, string? Config = null);
    internal sealed record Module(string Key, string Root, string Manifest, string Target, string? Kind = null, string? Version = null);

    internal sealed record PortableProjectFile(
        int FormatVersion,
        PackageIdentity Kernel,
        PackageIdentity Apps,
        PackageIdentity[] Modules,
        BoardSelection Board,
        FeatureSelection[]? Features = null);

    [JsonSourceGenerationOptions(
        PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
        WriteIndented = true,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull)]
    [JsonSerializable(typeof(Descriptor))]
    [JsonSerializable(typeof(Inputs))]
    [JsonSerializable(typeof(PortableProjectFile))]
    internal partial class WorkspaceJsonContext : JsonSerializerContext { }

    public ProjectIdentity? Project { get; }
    private readonly Inputs selection;
    private string catalog;
    private string? catalogDefinition;

    private static (string BoardManifest, string SocManifest, string[] ExtraManifests)? ResolveBoardManifests(Inputs selected)
    {
        if (selected.Board.Module == null)
            return null;
        var board = selected.Modules.Single(m => m.Key == selected.Board.Module);
        using var boardDoc = JsonDocument.Parse(File.ReadAllBytes(board.Manifest));
        if (!boardDoc.RootElement.TryGetProperty("deviceTreeAuthor", out _))
            return null;

        string? socManifest = null;
        var extraManifests = new List<string>();
        if (boardDoc.RootElement.TryGetProperty("depends", out var deps))
        {
            foreach (var dep in deps.EnumerateArray())
            {
                string target = dep.GetProperty("target").GetString()
                    ?? throw new InvalidDataException($"Missing dependency target in {board.Manifest}.");
                var candidate = selected.Modules.SingleOrDefault(m => m.Target == target)
                    ?? throw new InvalidDataException($"Missing selected module with target '{target}'.");
                using var candidateDoc = JsonDocument.Parse(File.ReadAllBytes(candidate.Manifest));
                string? kind = candidateDoc.RootElement.GetProperty("kind").GetString();
                if (kind == "SOC")
                {
                    if (socManifest != null)
                        throw new InvalidDataException($"Multiple SoC providers for board {selected.Board.Module}.");
                    socManifest = candidate.Manifest;
                }
                else
                {
                    extraManifests.Add(candidate.Manifest);
                }
            }
        }

        foreach (var mod in selected.Modules)
        {
            if (mod.Key != board.Key && mod.Manifest != socManifest && !extraManifests.Contains(mod.Manifest, StringComparer.Ordinal))
                extraManifests.Add(mod.Manifest);
        }

        if (socManifest == null)
            throw new InvalidDataException($"No SoC provider for board {selected.Board.Module}.");
        return (board.Manifest, socManifest, extraManifests.ToArray());
    }

    private static SelectedProject? BuildSelectedProject(Inputs selected)
    {
        if (selected.Project == null)
            return null;
        var packages = selected.Project.Modules
            .Append(selected.Project.Kernel)
            .Append(selected.Project.Apps)
            .Select(p => new PackageVersion(p.Id, p.Version))
            .OrderBy(p => p.Id, StringComparer.Ordinal)
            .ToArray();
        return new SelectedProject(selected.Project.Board.Module, selected.BoardConfig, packages);
    }

    internal HardwareProfile? LoadBoardProfileInProcess()
    {
        if (ResolveBoardManifests(selection) is not var (selBoard, selSoc, extraManifests))
            return null;
        return BoardTreeLoader.Load(selBoard, selSoc, BuildSelectedProject(selection), extraManifests);
    }

    internal IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> GetModuleSidecarRoots() =>
        selection.Modules
            .Select(m => ("modules/" + m.Key, m.Root))
            .Prepend(("nuttx/drivers/typed", Path.Combine(selection.NuttxRoot, "drivers", "typed")))
            .ToArray();

    public bool HasBoardTree => ResolveBoardManifests(selection) != null;
    public bool HasHardware => HasBoardTree;
    public bool HasSelectedSources => Project != null;

    public string SourceSummary => Project == null
        ? SourceRoot
        : string.Join(Environment.NewLine,
            new[] { $"{Project.Kernel}  {selection.NuttxRoot}", $"{Project.Apps}  {selection.AppsRoot}" }
            .Concat(selection.Modules.Select(module => $"{module.Key}  {module.Root}")));

    public string? ResolveSource(string key)
    {
        if (Path.IsPathFullyQualified(key))
            return key;
        if (key.StartsWith("nuttx/", StringComparison.Ordinal))
            return Path.Combine(selection.NuttxRoot, key[6..]);
        if (key.StartsWith("apps/", StringComparison.Ordinal))
            return Path.Combine(selection.AppsRoot, key[5..]);
        foreach (var module in selection.Modules)
        {
            string prefix = "modules/" + module.Key + "/";
            if (key.StartsWith(prefix, StringComparison.Ordinal))
                return Path.Combine(module.Root, key[prefix.Length..]);
        }
        string direct = Path.Combine(SourceRoot, key);
        return File.Exists(direct) ? direct : null;
    }

    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web)
    {
        WriteIndented = true,
        DefaultIgnoreCondition = System.Text.Json.Serialization.JsonIgnoreCondition.WhenWritingNull
    };
    private const string DescriptorName = "csconfig-workspace.json";

    public string WorkspaceDirectory { get; }
    public string SourceRoot { get; }
    public string BoardConfig { get; }
    public string Profile => BoardConfig;
    public string UserFile => Path.Combine(WorkspaceDirectory, "product.csconfig");
    public string UserConfigFile => UserFile;
    public string HeaderFile => Path.Combine(WorkspaceDirectory, "include", "nuttx", "config.h");
    public string? ResolvedConfigFile => Path.Combine(WorkspaceDirectory, ".config");
    public string HardwareCmakeFile => Path.Combine(WorkspaceDirectory, "hardware.cmake");
    public string? HardwareMetadataFile => HardwareCmakeFile;
    public string GeneratedOutputDirectory => PlatformArtifacts.OutputDirectory(WorkspaceDirectory);

    public static FileStream LockPublication(string directory) => new(
        Path.Combine(directory, ".csconfig-publish.lock"),
        FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);

    IDisposable IWorkspaceSession.LockPublication() => LockPublication(WorkspaceDirectory);

    private ConfigWorkspace(
        string directory,
        string sourceRoot,
        string boardConfig,
        Inputs selection,
        string catalog,
        ProjectIdentity? project = null,
        string? catalogDefinition = null)
    {
        WorkspaceDirectory = Path.GetFullPath(directory);
        SourceRoot = sourceRoot;
        BoardConfig = boardConfig;
        Project = project;
        this.selection = selection;
        this.catalog = catalog;
        this.catalogDefinition = catalogDefinition;
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(WorkspaceDirectory, ".cache");
    }

    public static ConfigWorkspace Open(string directory)
    {
        if (File.Exists(Path.Combine(directory, "csconfig-configuring")))
            throw new InvalidDataException("Workspace configuration did not complete. Reconfigure the project.");

        var data = JsonSerializer.Deserialize(
            File.ReadAllBytes(Path.Combine(directory, DescriptorName)),
            WorkspaceJsonContext.Default.Descriptor);
        if (data is not { FormatVersion: CurrentFormatVersion, Selection: { } selected, Catalog: { Length: > 0 } catalogRel } ||
            string.IsNullOrWhiteSpace(data.SourceRoot) ||
            string.IsNullOrWhiteSpace(data.BoardConfig))
        {
            throw new InvalidDataException("Invalid CSConfig workspace descriptor: " + directory);
        }

        if (!File.Exists(Path.Combine(selected.NuttxRoot, "CSConfig.cs")) ||
            !Directory.Exists(selected.AppsRoot) ||
            !File.Exists(selected.Board.Defconfig) ||
            selected.Modules.Any(module => !File.Exists(module.Manifest)))
        {
            throw new DirectoryNotFoundException("A selected repository, board configuration or module is unavailable. Reconfigure this project.");
        }

        if (!File.Exists(Path.Combine(directory, catalogRel)))
            throw new FileNotFoundException("The compiled configuration catalog is missing. Reconfigure this project.");

        return new ConfigWorkspace(
            directory,
            data.SourceRoot,
            data.BoardConfig,
            selected,
            catalogRel,
            data.Project,
            data.CatalogDefinition);
    }

    internal static ConfigWorkspace Configure(
        string directory,
        string root,
        string board,
        string? defconfig = null,
        string? boardManifest = null,
        string? socManifest = null,
        bool resetOnBoardChange = false)
    {
        string fullRoot = Path.GetFullPath(root);
        string nuttxRoot = Path.Combine(fullRoot, "nuttx");
        string appsRoot = Path.Combine(fullRoot, "apps");
        if (!File.Exists(Path.Combine(nuttxRoot, "CSConfig.cs")) || !Directory.Exists(appsRoot))
            throw new DirectoryNotFoundException("Workspace source tree is unavailable: " + fullRoot);

        Inputs selected = BuildInTreeInputs(fullRoot, nuttxRoot, appsRoot, board, defconfig, boardManifest, socManifest);
        return ConfigureFromInputs(directory, fullRoot, selected, resetOnBoardChange);
    }

    internal static ConfigWorkspace ConfigureSelected(string directory, string inputFile)
    {
        var selected = JsonSerializer.Deserialize(File.ReadAllBytes(inputFile), WorkspaceJsonContext.Default.Inputs)
            ?? throw new InvalidDataException("Missing selected repositories.");
        return ConfigureFromInputs(directory, selected.NuttxRoot, selected, resetOnBoardChange: false);
    }

    private static Inputs BuildInTreeInputs(
        string fullRoot,
        string nuttxRoot,
        string appsRoot,
        string boardConfig,
        string? defconfig,
        string? boardManifest,
        string? socManifest)
    {
        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0].Length == 0 || parts[1].Length == 0)
            throw new ArgumentException($"Invalid board configuration '{boardConfig}'. Expected <board>:<config>.");

        string boardPart = parts[0];
        string configPart = parts[1];

        if (boardPart == "sim" && string.IsNullOrWhiteSpace(boardManifest))
        {
            string simDefconfig = !string.IsNullOrWhiteSpace(defconfig)
                ? Path.GetFullPath(defconfig)
                : Path.Combine(nuttxRoot, "boards", "sim", "sim", "sim", "configs", configPart, "defconfig");
            if (!File.Exists(simDefconfig))
                throw new FileNotFoundException($"No defconfig for {boardConfig}: {simDefconfig}", simDefconfig);
            return new Inputs(nuttxRoot, appsRoot, boardConfig, new Board(simDefconfig, null, configPart), [], Project: null);
        }

        var cmp = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        string modulesRoot = Path.Combine(fullRoot, "modules");
        var discoveredManifests = new List<string>();
        if (Directory.Exists(modulesRoot))
        {
            foreach (string mf in Directory.EnumerateFiles(modulesRoot, "module.json", SearchOption.AllDirectories))
            {
                var relParts = Path.GetRelativePath(modulesRoot, mf).Split(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
                if (relParts.Any(s => s.Equals("bin", StringComparison.OrdinalIgnoreCase) || s.Equals("obj", StringComparison.OrdinalIgnoreCase)))
                    continue;
                discoveredManifests.Add(Path.GetFullPath(mf));
            }
        }
        if (!string.IsNullOrWhiteSpace(socManifest))
            discoveredManifests.Add(Path.GetFullPath(socManifest));
        if (!string.IsNullOrWhiteSpace(boardManifest))
            discoveredManifests.Add(Path.GetFullPath(boardManifest));

        var allModules = new List<Module>();
        foreach (string mf in discoveredManifests.Distinct(cmp).OrderBy(p => p, StringComparer.Ordinal))
        {
            if (!File.Exists(mf))
                throw new FileNotFoundException("Workspace module manifest is unavailable: " + mf, mf);
            using var doc = JsonDocument.Parse(File.ReadAllBytes(mf));
            var rootElem = doc.RootElement;
            string modRoot = Path.GetDirectoryName(mf)!;
            string target = rootElem.GetProperty("target").GetString()!;
            string? kind = rootElem.TryGetProperty("kind", out var kp) ? kp.GetString() : null;
            string? version = rootElem.TryGetProperty("version", out var vp) ? vp.GetString() : null;
            var pathCmp = OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
            string key = Directory.Exists(modulesRoot) && modRoot.StartsWith(modulesRoot, pathCmp)
                ? Path.GetRelativePath(modulesRoot, modRoot).Replace('\\', '/')
                : target.Replace("::", "/");
            allModules.Add(new Module(key, modRoot, mf, target, kind, version));
        }

        Module? targetBoardMod = !string.IsNullOrWhiteSpace(boardManifest)
            ? allModules.FirstOrDefault(m => cmp.Equals(m.Manifest, Path.GetFullPath(boardManifest)))
            : allModules.FirstOrDefault(m => m.Kind == "BOARD" &&
                (string.Equals(Path.GetFileName(m.Root), boardPart, StringComparison.Ordinal) ||
                 string.Equals(m.Target, boardPart, StringComparison.Ordinal)));

        if (targetBoardMod == null)
            throw new InvalidDataException($"Unsupported board configuration '{boardConfig}'.");

        string resolvedDefconfig;
        if (!string.IsNullOrWhiteSpace(defconfig))
        {
            resolvedDefconfig = Path.GetFullPath(defconfig);
        }
        else
        {
            using var bDoc = JsonDocument.Parse(File.ReadAllBytes(targetBoardMod.Manifest));
            string cfgRootRel = bDoc.RootElement.GetProperty("boardConfigRoot").GetString()!;
            resolvedDefconfig = Path.GetFullPath(Path.Combine(targetBoardMod.Root, cfgRootRel, configPart, "defconfig"));
        }
        if (!File.Exists(resolvedDefconfig))
            throw new FileNotFoundException("Workspace board defconfig is unavailable: " + resolvedDefconfig, resolvedDefconfig);

        return new Inputs(
            nuttxRoot,
            appsRoot,
            boardConfig,
            new Board(resolvedDefconfig, targetBoardMod.Key, configPart),
            allModules.ToArray(),
            Project: null);
    }

    private static ConfigWorkspace ConfigureFromInputs(
        string directory,
        string sourceRoot,
        Inputs selected,
        bool resetOnBoardChange)
    {
        string fullDir = Path.GetFullPath(directory);
        string profile = selected.BoardConfig;
        string path = Path.Combine(fullDir, DescriptorName);
        var previous = File.Exists(path)
            ? JsonSerializer.Deserialize(File.ReadAllBytes(path), WorkspaceJsonContext.Default.Descriptor)
            : null;
        if (previous != null)
        {
            var prior = previous.Selection;
            bool incompatible = prior == null ||
                previous.BoardConfig != profile ||
                prior.Project?.Kernel != selected.Project?.Kernel ||
                !SamePath(prior.NuttxRoot, selected.NuttxRoot) ||
                prior.Project?.Apps != selected.Project?.Apps ||
                !SamePath(prior.AppsRoot, selected.AppsRoot) ||
                !SamePath(prior.Board.Defconfig, selected.Board.Defconfig);

            if (incompatible)
            {
                if (!resetOnBoardChange)
                    throw new InvalidOperationException($"This build directory belongs to {previous.BoardConfig} at {previous.SourceRoot}. Use a new build directory for a different kernel, apps tree or board.");

                File.Delete(path);
                string prevUser = Path.Combine(fullDir, "product.csconfig");
                string prevHeader = Path.Combine(fullDir, "include", "nuttx", "config.h");
                string prevDotConfig = Path.Combine(fullDir, ".config");
                string prevHwCmake = Path.Combine(fullDir, "hardware.cmake");
                if (File.Exists(prevUser)) File.Delete(prevUser);
                if (File.Exists(prevHeader)) File.Delete(prevHeader);
                if (File.Exists(prevDotConfig)) File.Delete(prevDotConfig);
                if (File.Exists(prevHwCmake)) File.Delete(prevHwCmake);
                PlatformArtifacts.Invalidate(fullDir);
                if (previous.Catalog != null && File.Exists(Path.Combine(fullDir, previous.Catalog)))
                    File.Delete(Path.Combine(fullDir, previous.Catalog));
                previous = null;
            }
        }

        var roots = BuildSidecarRoots(selected);
        string externalSymbolsFile = ResolveExternalSymbolsFile(selected);

        var builtCatalog = NuttXSidecarProvider.BuildSelectedCatalog(roots, externalSymbolsFile, selected.Board.Defconfig);
        string catalogDir = Path.Combine(fullDir, "catalog");
        Directory.CreateDirectory(catalogDir);
        File.WriteAllLines(Path.Combine(catalogDir, "software-inputs.txt"), builtCatalog.SoftwareInputPaths, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "definition-id.txt"), builtCatalog.RulesId, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "cached-sidecar-dll.txt"), builtCatalog.CachedDllPath, new UTF8Encoding(false));

        string dll = Path.Combine("catalog", builtCatalog.RulesId[..16] + ".dll");
        string destination = Path.Combine(fullDir, dll);
        string rulesId = builtCatalog.RulesId;
        HardwareProfile? hardware = null;
        if (ResolveBoardManifests(selected) is var (selBoard, selSoc, extraManifests))
        {
            hardware = BoardTreeLoader.Load(selBoard, selSoc, BuildSelectedProject(selected), extraManifests);
        }

        var identity = selected.Project == null ? null : selected.Project with
        {
            DefinitionId = DefinitionId(rulesId, hardware)
        };
        identity?.Validate();
        if (!File.Exists(destination))
            File.Copy(builtCatalog.CachedDllPath, destination, overwrite: true);

        var workspace = new ConfigWorkspace(fullDir, sourceRoot, profile, selected, dll, identity, rulesId);
        workspace.LoadModel(out var warnings, null, false, hardware, builtCatalog.Modules);
        foreach (string warning in warnings)
            Console.Error.WriteLine("Warning: " + warning);

        var descriptor = new Descriptor(CurrentFormatVersion, sourceRoot, profile, selected, dll, identity, rulesId);
        ArtifactStaging.WriteIfChanged(path, JsonSerializer.Serialize(descriptor, WorkspaceJsonContext.Default.Descriptor) + "\n");

        if (previous?.Catalog != null && !string.Equals(previous.Catalog, dll, StringComparison.Ordinal))
        {
            string oldCatPath = Path.Combine(fullDir, previous.Catalog);
            if (File.Exists(oldCatPath))
                File.Delete(oldCatPath);
        }
        return workspace;
    }

    private static List<(string Prefix, string RootDir, bool IsModule)> BuildSidecarRoots(Inputs selected)
    {
        var roots = new List<(string Prefix, string RootDir, bool IsModule)>
        {
            ("apps", selected.AppsRoot, false),
            ("nuttx", selected.NuttxRoot, false)
        };
        foreach (var module in selected.Modules)
            roots.Add(("modules/" + module.Key, module.Root, true));
        return roots;
    }

    private static string ResolveExternalSymbolsFile(Inputs selected)
    {
        string externalSymbolsFile = Path.Combine(selected.NuttxRoot, "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        if (!File.Exists(externalSymbolsFile))
            externalSymbolsFile = Path.Combine(NuttXSidecarProvider.DefaultRepoRoot, "nuttx", "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        return externalSymbolsFile;
    }

    private ConfigModule[] RefreshSourceCatalogIfNeeded()
    {
        var builtCatalog = NuttXSidecarProvider.BuildSelectedCatalog(
            BuildSidecarRoots(selection),
            ResolveExternalSymbolsFile(selection),
            selection.Board.Defconfig);

        string newCatalogRel = Path.Combine("catalog", builtCatalog.RulesId[..16] + ".dll");
        string destination = Path.Combine(WorkspaceDirectory, newCatalogRel);
        if (string.Equals(builtCatalog.RulesId, catalogDefinition, StringComparison.Ordinal) &&
            string.Equals(newCatalogRel, catalog, StringComparison.Ordinal) &&
            File.Exists(destination))
        {
            return builtCatalog.Modules;
        }

        string catalogDir = Path.Combine(WorkspaceDirectory, "catalog");
        Directory.CreateDirectory(catalogDir);
        if (!File.Exists(destination))
        {
            string tmpDll = destination + "." + Guid.NewGuid().ToString("N") + ".tmp";
            File.Copy(builtCatalog.CachedDllPath, tmpDll, overwrite: true);
            try
            {
                File.Move(tmpDll, destination, overwrite: true);
            }
            catch when (File.Exists(destination))
            {
                try { File.Delete(tmpDll); } catch { }
            }
        }

        ArtifactStaging.WriteIfChanged(
            Path.Combine(catalogDir, "software-inputs.txt"),
            string.Join("\n", builtCatalog.SoftwareInputPaths) + (builtCatalog.SoftwareInputPaths.Length > 0 ? "\n" : ""));
        ArtifactStaging.WriteIfChanged(
            Path.Combine(catalogDir, "definition-id.txt"),
            builtCatalog.RulesId);
        ArtifactStaging.WriteIfChanged(
            Path.Combine(catalogDir, "cached-sidecar-dll.txt"),
            builtCatalog.CachedDllPath);

        string previousCatalog = catalog;
        catalog = newCatalogRel;
        catalogDefinition = builtCatalog.RulesId;

        var descriptor = new Descriptor(
            CurrentFormatVersion,
            SourceRoot,
            BoardConfig,
            selection,
            catalog,
            Project,
            catalogDefinition);
        ArtifactStaging.WriteIfChanged(
            Path.Combine(WorkspaceDirectory, DescriptorName),
            JsonSerializer.Serialize(descriptor, WorkspaceJsonContext.Default.Descriptor) + "\n");

        if (!string.Equals(previousCatalog, catalog, StringComparison.Ordinal))
        {
            string oldCatPath = Path.Combine(WorkspaceDirectory, previousCatalog);
            try
            {
                if (File.Exists(oldCatPath))
                    File.Delete(oldCatPath);
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }

        return builtCatalog.Modules;
    }

    // Advance the projection version when the mapping from hardware to software changes.
    static string DefinitionId(string catalogId, HardwareProfile? profile) => profile == null ? catalogId :
        Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(
            "CSConfig hardware projection v9\0" + catalogId + "\0" + profile.Fingerprint())));

    static bool SamePath(string a, string b) => string.Equals(
        Path.GetFullPath(a),
        Path.GetFullPath(b),
        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

    public void RequireRegisteredProject()
    {
        if (Project == null)
            throw new InvalidOperationException("This workspace has no registered kernel/apps identity. Configure a registered project with the current tools to create an editable .csconfig file.");
    }

    public void SaveUserConfig(ConvertedConfig model, string? path = null)
    {
        if (Project != null)
            Project.RequireMatch(model.ProjectIdentity);
        var current = Open(WorkspaceDirectory);
        if (current.BoardConfig != BoardConfig || current.catalog != catalog)
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before saving.");
        model.SaveUserConfig(path ?? UserFile);
    }

    public ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) =>
        LoadModel(out warnings, userFile, loadDefaultUserFile, null, null);

    ConvertedConfig LoadModel(
        out IReadOnlyList<string> warnings,
        string? userFile,
        bool loadDefaultUserFile,
        HardwareProfile? configuredHardware,
        ConfigModule[]? preloadedModules)
    {
        ConfigModule[]? modules = preloadedModules;
        if (modules == null)
        {
            if (Project == null)
            {
                modules = RefreshSourceCatalogIfNeeded();
            }
            else
            {
                string workspaceCatalogDll = Path.Combine(WorkspaceDirectory, catalog);
                string pointerFile = Path.Combine(WorkspaceDirectory, "catalog", "cached-sidecar-dll.txt");
                string? cachedDll = File.Exists(pointerFile) ? File.ReadAllText(pointerFile, Encoding.UTF8).Trim() : null;
                if (!File.Exists(workspaceCatalogDll))
                    throw new FileNotFoundException("The compiled configuration catalog is missing. Reconfigure this project.");
                modules = NuttXSidecarProvider.LoadModulesFromDllPath(workspaceCatalogDll, cachedDll);
            }
        }

        var profile = configuredHardware ?? LoadBoardProfileInProcess();
        if (profile != null && Project != null)
        {
            var selected = profile.Project;
            var packages = Project.Modules.Append(Project.Kernel).Append(Project.Apps)
                .Select(p => (p.Id, p.Version)).Order();
            if (selected == null || selected.BoardConfig != BoardConfig || selected.BoardModule != Project.Board.Module ||
                !selected.Packages.Select(p => (p.Id, p.Version)).Order().SequenceEqual(packages))
                throw new InvalidDataException("The platform hardware does not match the registered board or package versions.");
            if (catalogDefinition == null || DefinitionId(catalogDefinition, profile) != Project.DefinitionId)
                throw new InvalidDataException("The hardware device tree has changed. Reconfigure this workspace.");
        }

        var model = BoardProfiles.LoadBoard(
            selection.NuttxRoot,
            BoardConfig,
            modules,
            selection.Board.Defconfig,
            profile,
            GetModuleSidecarRoots());
        model.ProjectIdentity = Project;
        warnings = userFile != null || (loadDefaultUserFile && File.Exists(UserFile))
            ? model.LoadUserConfig(userFile ?? UserFile)
            : [];
        return model;
    }
}

public sealed class NuttXWorkspaceService : IWorkspaceService
{
    public static NuttXWorkspaceService Instance { get; } = new();

    public IWorkspaceSession Open(string workspaceDirectory) =>
        ConfigWorkspace.Open(workspaceDirectory);

    public IWorkspaceSession Configure(WorkspaceConfigureOptions options)
    {
        ArgumentNullException.ThrowIfNull(options);
        return ConfigWorkspace.Configure(
            options.WorkspaceDirectory,
            options.SourceRoot,
            options.Profile,
            options.BaselinePath,
            options.BoardManifestPath,
            options.SocManifestPath,
            options.ResetOnProfileChange);
    }

    public IWorkspaceSession ConfigureSelected(string workspaceDirectory, string inputsJsonPath) =>
        ConfigWorkspace.ConfigureSelected(workspaceDirectory, inputsJsonPath);

    public IWorkspaceSession OpenForUserFile(string userConfigPath) =>
        ConfigWorkspace.OpenForUserFile(userConfigPath);

    public ConvertedConfig LoadCatalog(string? sourceRoot = null, string? baselinePath = null)
    {
        string resolvedRoot = NuttXSidecarProvider.ResolveRepoRoot(sourceRoot);
        IReadOnlyDictionary<string, string>? baselineSettings = null;
        IReadOnlyDictionary<string, string>? baselineRawSettings = null;
        if (!string.IsNullOrWhiteSpace(baselinePath))
        {
            baselineSettings = NuttXConfigExporter.Instance.ReadBaseline(
                baselinePath,
                normalizeHostBaseline: false,
                out baselineRawSettings);
        }

        return ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = "nuttx/CSConfig.cs",
            Roots = NuttXSidecarProvider.CreateRepoRoots(resolvedRoot),
            ExternalSymbolsPath = NuttXSidecarProvider.GetExternalSymbolsPath(resolvedRoot),
            BaselineSettings = baselineSettings,
            BaselineRawSettings = baselineRawSettings,
            UserProfileName = "compiled",
            SymbolFormat = NuttXSymbolFormat.Instance,
            OriginResolver = NuttXSourceOriginMapper.Instance,
            SourceRootForOriginMapping = !string.IsNullOrWhiteSpace(sourceRoot) ? Path.GetFullPath(sourceRoot) : null,
            MountPrefixes = new Dictionary<ConfigMount, string>
            {
                [ConfigMount.Applications] = "apps/"
            },
            MountFallbackSources = new Dictionary<ConfigMount, string>
            {
                [ConfigMount.ExternalKernel] = "nuttx/dummy/CSConfig.cs",
                [ConfigMount.ExternalApplications] = "nuttx/dummy/CSConfig.cs"
            },
            AdditionalRootPrefixes = ["modules/"],
            DirectoryMenuTitles = NuttXSourceOriginMapper.Instance.GetDirectoryMenuTitles(),
            DirectoryMenuSource = NuttXSourceOriginMapper.Instance.DirectoryMenuSource
        });
    }

    public IDisposable LockPublication(string workspaceDirectory) =>
        ConfigWorkspace.LockPublication(workspaceDirectory);

    public string FormatMissingProjectMessage(ProjectIdentity project, string issue)
    {
        ArgumentNullException.ThrowIfNull(project);
        return $"{issue}\n所需内核 {project.Kernel}，apps {project.Apps}，板配置 {project.Board.Module}/{project.Board.Name}:{project.Board.Config}" +
               string.Concat(project.Modules.Select(module => $"\n模块包 {module}")) +
               string.Concat((project.Features ?? []).Select(feature => $"\n功能 {feature.Module}/{feature.Name}")) +
               "\n请用 ProjectInit/project.py register <包根目录> 注册所需版本，然后点击“重试自动恢复”。";
    }
}
