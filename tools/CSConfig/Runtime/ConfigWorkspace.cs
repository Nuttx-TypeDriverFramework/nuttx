using System.Runtime.Loader;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

public sealed partial class ConfigWorkspace
{
    private sealed record Descriptor(int FormatVersion, string SourceRoot, string BoardConfig,
        Inputs? Selection = null, string? Catalog = null, ProjectIdentity? Project = null,
        string? CatalogDefinition = null, string? Defconfig = null,
        string? BoardManifest = null, string? SocManifest = null);
    private sealed record Inputs(string NuttxRoot, string AppsRoot, string BoardConfig, Board Board, Module[] Modules, ProjectIdentity? Project = null);
    private sealed record Board(string Defconfig, string? Module, string? Config = null);
    private sealed record Module(string Key, string Root, string Manifest, string Target, string? Kind = null, string? Version = null);

    public ProjectIdentity? Project { get; }
    private readonly Inputs? selection;
    private readonly string? catalog;
    private readonly string? catalogDefinition;
    private readonly string? defconfig;
    private readonly string? boardManifest;
    private readonly string? socManifest;

    private static (string BoardManifest, string SocManifest)? ResolveBoardManifests(Inputs selected)
    {
        if (selected.Board.Module == null) return null;
        var board = selected.Modules.Single(m => m.Key == selected.Board.Module);
        using var boardDoc = JsonDocument.Parse(File.ReadAllBytes(board.Manifest));
        if (!boardDoc.RootElement.TryGetProperty("deviceTreeAuthor", out _))
            return null;
        string? socManifest = null;
        if (boardDoc.RootElement.TryGetProperty("depends", out var deps))
        {
            foreach (var dep in deps.EnumerateArray())
            {
                string target = dep.GetProperty("target").GetString()
                    ?? throw new InvalidDataException($"Missing dependency target in {board.Manifest}.");
                var candidate = selected.Modules.SingleOrDefault(m => m.Target == target)
                    ?? throw new InvalidDataException($"Missing selected module with target '{target}'.");
                using var candidateDoc = JsonDocument.Parse(File.ReadAllBytes(candidate.Manifest));
                if (candidateDoc.RootElement.GetProperty("kind").GetString() == "SOC")
                {
                    if (socManifest != null)
                        throw new InvalidDataException($"Multiple SoC providers for board {selected.Board.Module}.");
                    socManifest = candidate.Manifest;
                }
            }
        }
        if (socManifest == null)
            throw new InvalidDataException($"No SoC provider for board {selected.Board.Module}.");
        return (board.Manifest, socManifest);
    }

    private static SelectedProject? BuildSelectedProject(Inputs selected)
    {
        if (selected.Project == null) return null;
        var packages = selected.Project.Modules
            .Append(selected.Project.Kernel)
            .Append(selected.Project.Apps)
            .Select(p => new PackageVersion(p.Id, p.Version))
            .OrderBy(p => p.Id, StringComparer.Ordinal)
            .ToArray();
        return new SelectedProject(selected.Project.Board.Module, selected.BoardConfig, packages);
    }

    private static string ExtractConfigName(string boardConfig)
    {
        int colon = boardConfig.IndexOf(':');
        return colon >= 0 && colon + 1 < boardConfig.Length ? boardConfig[(colon + 1)..] : "typed-base";
    }

    private HardwareProfile? LoadBoardProfileInProcess()
    {
        string configName = selection?.Board.Config ?? ExtractConfigName(BoardConfig);
        if (selection != null)
        {
            if (ResolveBoardManifests(selection) is not var (selBoard, selSoc))
                return null;
            var hw = BoardTreeLoader.Load(selBoard, selSoc, configName, BuildSelectedProject(selection));
            return HardwareProfile.From(hw);
        }
        if (boardManifest != null && socManifest != null)
        {
            var hw = BoardTreeLoader.Load(boardManifest, socManifest, configName);
            return HardwareProfile.From(hw);
        }
        return null;
    }

    public bool HasBoardTree => selection == null
        ? boardManifest != null && socManifest != null
        : ResolveBoardManifests(selection) != null;

    public bool HasSelectedSources => selection != null;
    public string SourceSummary => selection == null ? SourceRoot : string.Join(Environment.NewLine,
        new[] { $"{Project?.Kernel}  {selection.NuttxRoot}", $"{Project?.Apps}  {selection.AppsRoot}" }
        .Concat(selection.Modules.Select(module => $"{module.Key}  {module.Root}")));

    public string? ResolveSource(string key)
    {
        if (Path.IsPathFullyQualified(key)) return key;
        if (selection == null) return Path.Combine(SourceRoot, key);
        if (key.StartsWith("nuttx/", StringComparison.Ordinal)) return Path.Combine(selection.NuttxRoot, key[6..]);
        if (key.StartsWith("apps/", StringComparison.Ordinal)) return Path.Combine(selection.AppsRoot, key[5..]);
        foreach (var module in selection.Modules)
        {
            string prefix = "modules/" + module.Key + "/";
            if (key.StartsWith(prefix, StringComparison.Ordinal)) return Path.Combine(module.Root, key[prefix.Length..]);
        }
        return null;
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
    public string UserFile => Path.Combine(WorkspaceDirectory, "product.csconfig");
    public string HeaderFile => Path.Combine(WorkspaceDirectory, "include", "nuttx", "config.h");
    public string HardwareCmakeFile => Path.Combine(WorkspaceDirectory, "hardware.cmake");

    public static FileStream LockPublication(string directory) => new(Path.Combine(directory, ".csconfig-publish.lock"),
        FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);

    private ConfigWorkspace(string directory, string sourceRoot, string boardConfig,
        Inputs? selection = null, string? catalog = null, ProjectIdentity? project = null,
        string? catalogDefinition = null, string? defconfig = null,
        string? boardManifest = null, string? socManifest = null)
    {
        WorkspaceDirectory = Path.GetFullPath(directory);
        SourceRoot = sourceRoot;
        BoardConfig = boardConfig;
        Project = project;
        this.selection = selection;
        this.catalog = catalog;
        this.catalogDefinition = catalogDefinition;
        this.defconfig = defconfig;
        this.boardManifest = boardManifest;
        this.socManifest = socManifest;
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(WorkspaceDirectory, ".cache");
    }

    public static ConfigWorkspace Open(string directory)
    {
        if (File.Exists(Path.Combine(directory, "csconfig-configuring")))
            throw new InvalidDataException("Workspace configuration did not complete. Reconfigure the project.");
        var data = JsonSerializer.Deserialize<Descriptor>(
            File.ReadAllBytes(Path.Combine(directory, DescriptorName)), Json);
        if (data is { FormatVersion: 2, Selection: { } selected, Catalog: not null })
        {
            if (!File.Exists(Path.Combine(selected.NuttxRoot, "CSConfig.cs")) || !Directory.Exists(selected.AppsRoot)
                || !File.Exists(selected.Board.Defconfig) || selected.Modules.Any(module => !File.Exists(module.Manifest)))
                throw new DirectoryNotFoundException("A selected repository, board configuration or module is unavailable. Reconfigure this project.");
            if (!File.Exists(Path.Combine(directory, data.Catalog)))
                throw new FileNotFoundException("The compiled configuration catalog is missing. Reconfigure this project.");
            return new(directory, data.SourceRoot, data.BoardConfig, selected, data.Catalog, data.Project, data.CatalogDefinition);
        }
        if (data is not { FormatVersion: 1 } || string.IsNullOrWhiteSpace(data.SourceRoot) ||
            !Path.IsPathFullyQualified(data.SourceRoot) || string.IsNullOrWhiteSpace(data.BoardConfig))
            throw new InvalidDataException("Invalid CSConfig workspace descriptor: " + directory);
        if (!File.Exists(Path.Combine(data.SourceRoot, "nuttx", "CSConfig.cs")))
            throw new DirectoryNotFoundException("Workspace source tree is unavailable: " + data.SourceRoot);
        if (data.Defconfig != null && !File.Exists(data.Defconfig))
            throw new FileNotFoundException("Workspace board defconfig is unavailable: " + data.Defconfig, data.Defconfig);
        if ((data.BoardManifest != null && !File.Exists(data.BoardManifest)) ||
            (data.SocManifest != null && !File.Exists(data.SocManifest)))
            throw new FileNotFoundException("Workspace board or SoC manifest is unavailable.");
        return new ConfigWorkspace(directory, data.SourceRoot, data.BoardConfig,
            defconfig: data.Defconfig, boardManifest: data.BoardManifest, socManifest: data.SocManifest);
    }

    internal static ConfigWorkspace Configure(string directory, string root, string board,
        string? defconfig = null, string? boardManifest = null, string? socManifest = null,
        bool resetOnBoardChange = false)
    {
        string? fullDefconfig = string.IsNullOrWhiteSpace(defconfig) ? null : Path.GetFullPath(defconfig);
        string? fullBoardManifest = string.IsNullOrWhiteSpace(boardManifest) ? null : Path.GetFullPath(boardManifest);
        string? fullSocManifest = string.IsNullOrWhiteSpace(socManifest) ? null : Path.GetFullPath(socManifest);
        var workspace = new ConfigWorkspace(directory, Path.GetFullPath(root), board,
            defconfig: fullDefconfig, boardManifest: fullBoardManifest, socManifest: fullSocManifest);
        string path = Path.Combine(workspace.WorkspaceDirectory, DescriptorName);
        if (File.Exists(path))
        {
            var existing = Open(directory);
            bool changedBoard = existing.BoardConfig != board || !SamePath(existing.SourceRoot, workspace.SourceRoot) ||
                (existing.defconfig != null && fullDefconfig != null && !SamePath(existing.defconfig, fullDefconfig));
            if (changedBoard)
            {
                if (!resetOnBoardChange)
                    throw new InvalidOperationException($"This build directory belongs to {existing.BoardConfig} at {existing.SourceRoot}. Choose a new build directory.");
                File.Delete(path);
                File.Delete(workspace.UserFile);
                File.Delete(workspace.HeaderFile);
                File.Delete(Path.Combine(workspace.WorkspaceDirectory, ".config"));
                File.Delete(workspace.HardwareCmakeFile);
                PlatformArtifacts.Invalidate(workspace.WorkspaceDirectory);
            }
        }
        Directory.CreateDirectory(workspace.WorkspaceDirectory);
        workspace.LoadModel(out var warnings, loadDefaultUserFile: false);
        foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
        var descriptor = new Descriptor(1, workspace.SourceRoot, board,
            Defconfig: fullDefconfig, BoardManifest: fullBoardManifest, SocManifest: fullSocManifest);
        ConvertedConfig.WriteIfChangedAtomically(path, JsonSerializer.Serialize(descriptor, Json) + "\n");
        return workspace;
    }

    internal static ConfigWorkspace ConfigureSelected(string directory, string inputFile)
    {
        var selected = JsonSerializer.Deserialize<Inputs>(File.ReadAllBytes(inputFile), Json)
            ?? throw new InvalidDataException("Missing selected repositories.");
        string profile = selected.BoardConfig;
        string path = Path.Combine(directory, DescriptorName);
        var previous = File.Exists(path) ? JsonSerializer.Deserialize<Descriptor>(File.ReadAllBytes(path), Json) : null;
        if (previous != null && (previous.Selection is not { } prior || previous.BoardConfig != profile
            || prior.Project?.Kernel != selected.Project?.Kernel || !SamePath(prior.NuttxRoot, selected.NuttxRoot)
            || prior.Project?.Apps != selected.Project?.Apps
            || !SamePath(prior.AppsRoot, selected.AppsRoot) || !SamePath(prior.Board.Defconfig, selected.Board.Defconfig)))
            throw new InvalidOperationException("Use a new build directory for a different kernel, apps tree or board.");

        var roots = new List<(string Prefix, string RootDir, bool IsModule)>
        {
            ("apps", selected.AppsRoot, false),
            ("nuttx", selected.NuttxRoot, false)
        };
        foreach (var module in selected.Modules)
            roots.Add(("modules/" + module.Key, module.Root, true));

        string externalSymbolsFile = Path.Combine(selected.NuttxRoot, "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        if (!File.Exists(externalSymbolsFile))
            externalSymbolsFile = Path.Combine(SidecarCatalogLoader.DefaultRepoRoot, "nuttx", "tools", "CSConfig", "Convert", "ExternalSymbols.txt");

        var builtCatalog = SidecarCatalogLoader.BuildSelected(roots, externalSymbolsFile, selected.Board.Defconfig);
        string catalogDir = Path.Combine(directory, "catalog");
        Directory.CreateDirectory(catalogDir);
        File.WriteAllLines(Path.Combine(catalogDir, "software-inputs.txt"), builtCatalog.SoftwareInputPaths, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "definition-id.txt"), builtCatalog.RulesId, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "cached-sidecar-dll.txt"), builtCatalog.CachedDllPath, new UTF8Encoding(false));

        string dll = Path.Combine("catalog", Guid.NewGuid().ToString("N") + ".dll");
        string destination = Path.Combine(directory, dll);
        string rulesId = builtCatalog.RulesId;
        HardwareProfile? hardware = null;
        if (ResolveBoardManifests(selected) is var (selBoard, selSoc))
        {
            string configName = selected.Board.Config ?? ExtractConfigName(profile);
            var hw = BoardTreeLoader.Load(selBoard, selSoc, configName, BuildSelectedProject(selected));
            hardware = HardwareProfile.From(hw);
        }
        var identity = selected.Project == null ? null : selected.Project with
        {
            DefinitionId = DefinitionId(rulesId, hardware)
        };
        identity?.Validate();
        File.Copy(builtCatalog.CachedDllPath, destination, overwrite: true);
        string temporary = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        var workspace = new ConfigWorkspace(directory, selected.NuttxRoot, profile, selected, dll, identity, rulesId);
        try
        {
            workspace.LoadModel(out var warnings, null, false, hardware, builtCatalog.Modules);
            foreach (string warning in warnings) Console.Error.WriteLine(warning);
            var descriptor = new Descriptor(2, selected.NuttxRoot, profile, selected, dll, identity, rulesId);
            File.WriteAllText(temporary, JsonSerializer.Serialize(descriptor, Json));
            File.Move(temporary, path, true);
        }
        catch { File.Delete(destination); throw; }
        finally { File.Delete(temporary); }
        if (previous?.Catalog != null) File.Delete(Path.Combine(directory, previous.Catalog));
        return workspace;
    }

    // Advance the projection version when the mapping from hardware to software changes.
    static string DefinitionId(string catalogId, HardwareProfile? profile) => profile == null ? catalogId :
        Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(
            "CSConfig hardware projection v7\0" + catalogId + "\0" + profile.Hardware.Fingerprint())));

    static bool SamePath(string a, string b) => string.Equals(Path.GetFullPath(a), Path.GetFullPath(b),
        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

    public void RequireRegisteredProject()
    {
        if (Project == null)
            throw new InvalidOperationException("This workspace has no registered kernel/apps identity. Configure a registered project with the current tools to create an editable .csconfig file.");
    }

    public void SaveUserConfig(ConvertedConfig model, string? path = null)
    {
        if (Project != null) Project.RequireMatch(model.ProjectIdentity);
        var current = Open(WorkspaceDirectory);
        if (current.BoardConfig != BoardConfig || current.catalog != catalog)
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before saving.");
        model.Session.Save(path ?? UserFile);
    }

    public ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile = null, bool loadDefaultUserFile = true) =>
        LoadModel(out warnings, userFile, loadDefaultUserFile, null, null);

    ConvertedConfig LoadModel(out IReadOnlyList<string> warnings, string? userFile, bool loadDefaultUserFile,
        HardwareProfile? configuredHardware, ConfigModule[]? preloadedModules)
    {
        ConfigModule[]? modules = preloadedModules;
        if (modules == null && catalog != null)
        {
            string workspaceCatalogDll = Path.Combine(WorkspaceDirectory, catalog);
            string pointerFile = Path.Combine(WorkspaceDirectory, "catalog", "cached-sidecar-dll.txt");
            string? cachedDll = File.Exists(pointerFile) ? File.ReadAllText(pointerFile, Encoding.UTF8).Trim() : null;
            // Verify workspace catalog still exists on disk as required by Open(), then load immutable R2R cache DLL if valid.
            if (!File.Exists(workspaceCatalogDll))
                throw new FileNotFoundException("The compiled configuration catalog is missing. Reconfigure this project.");
            modules = SidecarCatalogLoader.LoadModulesFromDllPath(workspaceCatalogDll, cachedDll);
        }
        var profile = configuredHardware ?? LoadBoardProfileInProcess();
        if (profile != null && Project != null)
        {
            var selected = profile.Hardware.Project;
            var packages = Project.Modules.Append(Project.Kernel).Append(Project.Apps)
                .Select(p => (p.Id, p.Version)).Order();
            if (selected == null || selected.BoardConfig != BoardConfig || selected.BoardModule != Project.Board.Module ||
                !selected.Packages.Select(p => (p.Id, p.Version)).Order().SequenceEqual(packages))
                throw new InvalidDataException("The platform hardware does not match the registered board or package versions.");
            if (catalogDefinition == null || DefinitionId(catalogDefinition, profile) != Project.DefinitionId)
                throw new InvalidDataException("The hardware device tree has changed. Reconfigure this workspace.");
        }
        var model = ConvertedConfig.LoadBoard(selection?.NuttxRoot ?? Path.Combine(SourceRoot, "nuttx"), BoardConfig,
            modules, selection?.Board.Defconfig ?? defconfig, profile);
        model.ProjectIdentity = Project;
        warnings = userFile != null || (loadDefaultUserFile && File.Exists(UserFile)) ? model.LoadUserConfig(userFile ?? UserFile) : [];
        return model;
    }
}
