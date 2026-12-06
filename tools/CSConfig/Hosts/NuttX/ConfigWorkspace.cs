using System.Security.Cryptography;
using System.Text;
using System.Text.Encodings.Web;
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
        string? CatalogDefinition = null,
        string? DefinitionId = null);

    internal sealed record Inputs(
        string NuttxRoot,
        string AppsRoot,
        Board Board,
        Module[] Modules,
        ProjectIdentity? Project = null);

    internal sealed record Board(
        string Id,
        string Profile,
        string Baseline,
        string? Module = null,
        string? DeviceTreeAuthor = null,
        string? ConfigsDir = null,
        string? LinkerScript = null,
        string? ToolchainFile = null);

    internal sealed record Module(
        string Id,
        string Kind,
        string Version,
        string Root,
        string Manifest,
        string CmakeTarget,
        PackageIdentity? Package = null,
        string? NativeDir = null,
        string? IncludeDir = null,
        string? HostDir = null,
        string? DeviceTreeRoot = null,
        string? DeviceTreeAuthor = null,
        string? ConfigsDir = null,
        string? LinkerScript = null,
        string? ToolchainFile = null,
        string? Csconfig = null);

    [JsonSourceGenerationOptions(
        PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
        WriteIndented = true,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull)]
    [JsonSerializable(typeof(Descriptor))]
    [JsonSerializable(typeof(Inputs))]
    [JsonSerializable(typeof(ProjectIdentity))]
    internal partial class WorkspaceJsonContext : JsonSerializerContext { }

    internal static readonly WorkspaceJsonContext FormattedJson = new(new JsonSerializerOptions
    {
        PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
        PropertyNameCaseInsensitive = true,
        WriteIndented = true,
        NewLine = "\n",
        Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull
    });

    public ProjectIdentity? Project { get; }
    private readonly Inputs selection;
    private string catalog;
    private string? catalogDefinition;
    private readonly string? definitionId;

    private static (string BoardManifest, string SocManifest, string[] ExtraManifests)? ResolveBoardManifests(Inputs selected)
    {
        if (string.IsNullOrWhiteSpace(selected.Board.Module))
            return null;
        var board = selected.Modules.SingleOrDefault(m => string.Equals(m.Id, selected.Board.Module, StringComparison.Ordinal))
            ?? throw new InvalidDataException($"Missing selected board module '{selected.Board.Module}'.");

        var socs = selected.Modules
            .Where(m => string.Equals(m.Kind, "soc", StringComparison.Ordinal))
            .ToArray();
        if (socs.Length != 1)
            throw new InvalidDataException($"Expected exactly one SoC provider for board {selected.Board.Module}, found {socs.Length}.");
        var soc = socs[0];

        var extraManifests = selected.Modules
            .Where(m => !string.Equals(m.Id, board.Id, StringComparison.Ordinal) &&
                        !string.Equals(m.Id, soc.Id, StringComparison.Ordinal))
            .Select(m => m.Manifest)
            .ToArray();

        return (board.Manifest, soc.Manifest, extraManifests);
    }

    private static SelectedProject? BuildSelectedProject(Inputs selected)
    {
        if (selected.Project == null)
            return null;
        var packages = selected.Project.AllPackages()
            .Select(p => new PackageVersion(p.Id, p.Version))
            .OrderBy(p => p.Id, StringComparer.Ordinal)
            .ToArray();
        return new SelectedProject(selected.Project.Board.Id, selected.Project.Board.Profile, packages);
    }

    private static string DeriveBuiltinBoardConfig(Board board)
    {
        int dot = board.Id.IndexOf('.');
        string shortName = dot >= 0 && dot + 1 < board.Id.Length ? board.Id[(dot + 1)..] : board.Id;
        return $"{shortName}:{board.Profile}";
    }

    internal HardwareProfile? LoadBoardProfileInProcess()
    {
        if (ResolveBoardManifests(selection) is not var (selBoard, selSoc, extraManifests))
            return null;
        return BoardTreeLoader.Load(selBoard, selSoc, BuildSelectedProject(selection), extraManifests);
    }

    internal IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> GetModuleSidecarRoots() =>
        selection.Modules
            .Select(m => ("modules/" + m.Id, m.Root))
            .Prepend(("nuttx/drivers/typed", Path.Combine(selection.NuttxRoot, "drivers", "typed")))
            .ToArray();

    public bool HasBoardTree => ResolveBoardManifests(selection) != null;
    public bool HasHardware => HasBoardTree;
    public bool HasSelectedSources => Project != null;

    public string SourceSummary => Project == null
        ? SourceRoot
        : string.Join(Environment.NewLine,
            new[] { $"{Project.Kernel}  {selection.NuttxRoot}", $"{Project.Apps}  {selection.AppsRoot}" }
            .Concat(selection.Modules.Select(module => $"{module.Id}  {module.Root}")));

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
            string prefix = "modules/" + module.Id + "/";
            if (key.StartsWith(prefix, StringComparison.Ordinal))
                return Path.Combine(module.Root, key[prefix.Length..]);
        }
        string direct = Path.Combine(SourceRoot, key);
        return File.Exists(direct) ? direct : null;
    }

    private const string DescriptorName = "csconfig-workspace.json";

    public string WorkspaceDirectory { get; }
    public string SourceRoot { get; }
    public string BoardConfig { get; }
    public string Profile => BoardConfig;
    public string UserFile => Path.Combine(WorkspaceDirectory, "product.csconfig");
    public string UserConfigFile => UserFile;
    public string? SnapshotFile => Path.Combine(WorkspaceDirectory, ConvertedConfig.DiagnosticSnapshotFileName);
    public string? BaselineFile => selection.Board.Baseline;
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
        string? catalogDefinition = null,
        string? definitionId = null)
    {
        WorkspaceDirectory = Path.GetFullPath(directory);
        SourceRoot = sourceRoot;
        BoardConfig = boardConfig;
        Project = project;
        this.selection = selection;
        this.catalog = catalog;
        this.catalogDefinition = catalogDefinition;
        this.definitionId = definitionId;
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(WorkspaceDirectory, ".cache");
    }

    public static ConfigWorkspace Open(string directory)
    {
        if (File.Exists(Path.Combine(directory, "csconfig-configuring")))
            throw new InvalidDataException("Workspace configuration did not complete. Reconfigure the project.");

        var data = JsonSerializer.Deserialize(
            File.ReadAllBytes(Path.Combine(directory, DescriptorName)),
            FormattedJson.Descriptor);
        if (data is not { FormatVersion: CurrentFormatVersion, Selection: { } selected, Catalog: { Length: > 0 } catalogRel } ||
            string.IsNullOrWhiteSpace(data.SourceRoot) ||
            string.IsNullOrWhiteSpace(data.BoardConfig) ||
            selected.Board == null ||
            string.IsNullOrWhiteSpace(selected.Board.Baseline))
        {
            throw new InvalidDataException("Invalid CSConfig workspace descriptor: " + directory);
        }

        if (!File.Exists(Path.Combine(selected.NuttxRoot, "CSConfig.cs")) ||
            !Directory.Exists(selected.AppsRoot) ||
            !File.Exists(selected.Board.Baseline) ||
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
            data.CatalogDefinition,
            data.DefinitionId);
    }

    internal static ConfigWorkspace ConfigureSelected(string directory, string inputFile, bool resetOnBoardChange = false)
    {
        var selected = JsonSerializer.Deserialize(File.ReadAllBytes(inputFile), FormattedJson.Inputs)
            ?? throw new InvalidDataException("Missing selected repositories.");
        if (string.IsNullOrWhiteSpace(selected.NuttxRoot) ||
            string.IsNullOrWhiteSpace(selected.AppsRoot) ||
            selected.Board == null ||
            string.IsNullOrWhiteSpace(selected.Board.Id) ||
            string.IsNullOrWhiteSpace(selected.Board.Profile) ||
            string.IsNullOrWhiteSpace(selected.Board.Baseline))
        {
            throw new InvalidDataException("Incomplete csconfig-inputs.json: missing nuttxRoot, appsRoot, or board fields.");
        }
        return ConfigureFromInputs(directory, selected.NuttxRoot, selected, resetOnBoardChange);
    }

    private static ConfigWorkspace ConfigureFromInputs(
        string directory,
        string sourceRoot,
        Inputs selected,
        bool resetOnBoardChange)
    {
        string fullDir = Path.GetFullPath(directory);
        Directory.CreateDirectory(fullDir);
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(fullDir, ".cache");

        HardwareProfile? hardware = null;
        if (ResolveBoardManifests(selected) is var (selBoard, selSoc, extraManifests))
        {
            hardware = BoardTreeLoader.Load(selBoard, selSoc, BuildSelectedProject(selected), extraManifests);
        }

        // Derive BoardConfig strictly from BoardDefinition.Name (hardware.BoardId) after loading board.cs,
        // never by guessing from local directory names.
        string profile = hardware != null
            ? $"{hardware.BoardId}:{selected.Board.Profile}"
            : DeriveBuiltinBoardConfig(selected.Board);

        string path = Path.Combine(fullDir, DescriptorName);
        var previous = File.Exists(path)
            ? JsonSerializer.Deserialize(File.ReadAllBytes(path), FormattedJson.Descriptor)
            : null;
        if (previous != null)
        {
            var prior = previous.Selection;
            bool sameProject = prior != null &&
                ((prior.Project == null && selected.Project == null) ||
                 (prior.Project != null && prior.Project.Matches(selected.Project)));
            bool incompatible = prior == null ||
                prior.Board == null ||
                previous.BoardConfig != profile ||
                !sameProject ||
                !SamePath(prior.NuttxRoot, selected.NuttxRoot) ||
                !SamePath(prior.AppsRoot, selected.AppsRoot) ||
                !SamePath(prior.Board.Baseline, selected.Board.Baseline);

            if (incompatible)
            {
                if (!resetOnBoardChange)
                    throw new InvalidOperationException($"This build directory belongs to {previous.BoardConfig} at {previous.SourceRoot}. Use a new build directory for a different kernel, apps tree or board.");

                File.Delete(path);
                string prevUser = Path.Combine(fullDir, "product.csconfig");
                string prevSnapshot = Path.Combine(fullDir, ConvertedConfig.DiagnosticSnapshotFileName);
                string prevHeader = Path.Combine(fullDir, "include", "nuttx", "config.h");
                string prevDotConfig = Path.Combine(fullDir, ".config");
                string prevHwCmake = Path.Combine(fullDir, "hardware.cmake");
                if (File.Exists(prevUser)) File.Delete(prevUser);
                if (File.Exists(prevSnapshot)) File.Delete(prevSnapshot);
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

        var builtCatalog = NuttXSidecarProvider.BuildSelectedCatalog(roots, externalSymbolsFile, selected.Board.Baseline);
        string catalogDir = Path.Combine(fullDir, "catalog");
        Directory.CreateDirectory(catalogDir);
        File.WriteAllLines(Path.Combine(catalogDir, "software-inputs.txt"), builtCatalog.SoftwareInputPaths, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "definition-id.txt"), builtCatalog.RulesId, new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(catalogDir, "cached-sidecar-dll.txt"), builtCatalog.CachedDllPath, new UTF8Encoding(false));

        string dll = Path.Combine("catalog", builtCatalog.RulesId[..16] + ".dll");
        string destination = Path.Combine(fullDir, dll);
        string rulesId = builtCatalog.RulesId;

        var identity = selected.Project;
        identity?.Validate();
        string defId = DefinitionId(rulesId, hardware);
        if (!File.Exists(destination))
            File.Copy(builtCatalog.CachedDllPath, destination, overwrite: true);

        var workspace = new ConfigWorkspace(fullDir, sourceRoot, profile, selected, dll, identity, rulesId, defId);
        workspace.LoadModel(out var warnings, null, false, hardware, builtCatalog.Modules);
        foreach (string warning in warnings)
            Console.Error.WriteLine("Warning: " + warning);

        var descriptor = new Descriptor(CurrentFormatVersion, sourceRoot, profile, selected, dll, identity, rulesId, defId);
        ArtifactStaging.WriteIfChanged(path, JsonSerializer.Serialize(descriptor, FormattedJson.Descriptor) + "\n");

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
            roots.Add(("modules/" + module.Id, module.Root, true));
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
            selection.Board.Baseline);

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
            catalogDefinition,
            definitionId);
        ArtifactStaging.WriteIfChanged(
            Path.Combine(WorkspaceDirectory, DescriptorName),
            JsonSerializer.Serialize(descriptor, FormattedJson.Descriptor) + "\n");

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
        if (SnapshotFile != null)
            model.SaveDiagnosticSnapshot(SnapshotFile);
    }

    public void SaveBaseline(ConvertedConfig model, string? path = null)
    {
        ArgumentNullException.ThrowIfNull(model);
        string targetPath = Path.GetFullPath(path ?? selection.Board.Baseline);

        ConfigModule[] modules;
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

        var profile = LoadBoardProfileInProcess();
        var sidecarRoots = GetModuleSidecarRoots();
        model.SaveBaseline(
            targetPath,
            (values, choices) => BoardProfiles.LoadBoardWithInMemoryBaseline(
                selection.NuttxRoot,
                BoardConfig,
                modules,
                profile,
                sidecarRoots,
                values,
                choices),
            NuttXConfigExporter.HostOsSymbols);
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
            var packages = Project.AllPackages().Order();
            if (selected == null || selected.BoardId != Project.Board.Id || selected.Profile != Project.Board.Profile ||
                !selected.Packages.Select(p => (p.Id, p.Version)).Order().SequenceEqual(packages))
                throw new InvalidDataException("The platform hardware does not match the registered board or package versions.");
            if (catalogDefinition == null || definitionId == null || DefinitionId(catalogDefinition, profile) != definitionId)
                throw new InvalidDataException("The hardware device tree has changed. Reconfigure this workspace.");
        }

        var model = BoardProfiles.LoadBoard(
            selection.NuttxRoot,
            BoardConfig,
            modules,
            selection.Board.Baseline,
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

    public IWorkspaceSession ConfigureSelected(string workspaceDirectory, string inputsJsonPath, bool resetOnProfileChange = false) =>
        ConfigWorkspace.ConfigureSelected(workspaceDirectory, inputsJsonPath, resetOnProfileChange);

    public IWorkspaceSession OpenForUserFile(string userConfigPath) =>
        ConfigWorkspace.OpenForUserFile(userConfigPath);

    public ConvertedConfig LoadCatalog(string? sourceRoot = null, string? baselinePath = null)
    {
        string resolvedRoot = NuttXSidecarProvider.ResolveRepoRoot(sourceRoot);
        LoadedBaseline? loadedBaseline = !string.IsNullOrWhiteSpace(baselinePath)
            ? NuttXConfigExporter.Instance.ReadBaseline(baselinePath, normalizeHostBaseline: false)
            : null;

        return ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = "nuttx/CSConfig.cs",
            Roots = NuttXSidecarProvider.CreateRepoRoots(resolvedRoot),
            ExternalSymbolsPath = NuttXSidecarProvider.GetExternalSymbolsPath(resolvedRoot),
            BaselineSettings = loadedBaseline?.Values,
            BaselineRawSettings = loadedBaseline?.RawSettings,
            BaselineJsonValues = loadedBaseline?.JsonValues,
            BaselineChoices = loadedBaseline?.Choices,
            BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
            EnforceHardwareLocksOnBaseline = false,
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
        return $"{issue}\n所需内核 {project.Kernel}，apps {project.Apps}，板配置 {project.Board}" +
               string.Concat((project.Packages ?? []).Select(kv => $"\n模块包 {kv.Key}@{kv.Value}")) +
               string.Concat((project.Features ?? []).Select(feature => $"\n功能 {feature}")) +
               "\n请用 ProjectInit/project.py register <包根目录> 注册所需版本，然后点击“重试自动恢复”。";
    }
}
