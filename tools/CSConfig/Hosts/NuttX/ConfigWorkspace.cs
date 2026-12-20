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
        string? DefinitionId = null,
        string? CatalogCachePath = null,
        string? CatalogSha256 = null);

    internal sealed record Inputs(
        string NuttxRoot,
        string AppsRoot,
        Board Board,
        Module[] Modules,
        ProjectIdentity? Project = null,
        string? BoardDll = null);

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
    private string? definitionId;
    private string? catalogCachePath;
    private string? catalogSha256;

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

    private static string DeriveBuiltinBoardConfig(Board board)
    {
        int dot = board.Id.IndexOf('.');
        string shortName = dot >= 0 && dot + 1 < board.Id.Length ? board.Id[(dot + 1)..] : board.Id;
        return $"{shortName}:{board.Profile}";
    }

    internal HardwareProfile? LoadBoardProfileInProcess()
    {
        if (!string.IsNullOrWhiteSpace(selection.BoardDll))
        {
            return BoardTreeLoader.LoadFromBoardAssembly(
                selection.BoardDll,
                SelectedProject.From(selection.Project),
                selection.Board.LinkerScript,
                GetModuleSidecarRoots());
        }
        if (ResolveBoardManifests(selection) is not var (selBoard, selSoc, extraManifests))
            return null;
        return BoardTreeLoader.Load(selBoard, selSoc, SelectedProject.From(selection.Project), extraManifests);
    }

    internal IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> GetModuleSidecarRoots(HardwareProfile? hardware = null)
    {
        IEnumerable<Module> modules = selection.Modules;
        if (!string.IsNullOrWhiteSpace(selection.BoardDll) && hardware != null)
        {
            var activeSet = new HashSet<string>(hardware.ActiveModules, StringComparer.Ordinal);
            modules = modules.Where(m => activeSet.Contains(m.Id));
        }

        return modules
            .Select(m => ("modules/" + m.Id, m.Root))
            .Prepend(("nuttx/drivers/typed", Path.Combine(selection.NuttxRoot, "drivers", "typed")))
            .ToArray();
    }

    public bool HasBoardTree => !string.IsNullOrWhiteSpace(selection.BoardDll) || ResolveBoardManifests(selection) != null;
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

    public static IDisposable LockPublication(string directory) =>
        ArtifactStaging.AcquireLock(Path.Combine(directory, ".csconfig-publish.lock"));

    IDisposable IWorkspaceSession.LockPublication() => LockPublication(WorkspaceDirectory);

    private ConfigWorkspace(
        string directory,
        string sourceRoot,
        string boardConfig,
        Inputs selection,
        string catalog,
        ProjectIdentity? project = null,
        string? catalogDefinition = null,
        string? definitionId = null,
        string? catalogCachePath = null,
        string? catalogSha256 = null)
    {
        WorkspaceDirectory = Path.GetFullPath(directory);
        SourceRoot = sourceRoot;
        BoardConfig = boardConfig;
        Project = project;
        this.selection = selection;
        this.catalog = catalog;
        this.catalogDefinition = catalogDefinition;
        this.definitionId = definitionId;
        this.catalogCachePath = catalogCachePath;
        this.catalogSha256 = catalogSha256;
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
            (!string.IsNullOrWhiteSpace(selected.BoardDll) && !File.Exists(selected.BoardDll)) ||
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
            data.DefinitionId,
            data.CatalogCachePath,
            data.CatalogSha256);
    }

    internal static ConfigWorkspace ConfigureSelected(
        string directory,
        string inputFile,
        bool resetOnBoardChange = false,
        string? boardDllPath = null)
    {
        var selected = JsonSerializer.Deserialize(File.ReadAllBytes(inputFile), FormattedJson.Inputs)
            ?? throw new InvalidDataException("Missing selected repositories.");
        if (!string.IsNullOrWhiteSpace(boardDllPath))
            selected = selected with { BoardDll = Path.GetFullPath(boardDllPath) };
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
        using var publication = LockPublication(fullDir);
        CSConfigCache.ActiveWorkspaceCacheDir = Path.Combine(fullDir, ".cache");

        HardwareProfile? hardware = null;
        if (!string.IsNullOrWhiteSpace(selected.BoardDll))
        {
            var initialModuleRoots = selected.Modules
                .Select(m => ("modules/" + m.Id, m.Root))
                .Prepend(("nuttx/drivers/typed", Path.Combine(selected.NuttxRoot, "drivers", "typed")))
                .ToArray();
            hardware = BoardTreeLoader.LoadFromBoardAssembly(
                selected.BoardDll,
                SelectedProject.From(selected.Project),
                selected.Board.LinkerScript,
                initialModuleRoots);
        }
        else if (ResolveBoardManifests(selected) is var (selBoard, selSoc, extraManifests))
        {
            hardware = BoardTreeLoader.Load(selBoard, selSoc, SelectedProject.From(selected.Project), extraManifests);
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
        bool shouldReset = false;
        if (previous != null)
        {
            var prior = previous.Selection;
            bool sameProject = prior != null && ProjectMatches(prior.Project, selected.Project);
            bool incompatible = prior == null ||
                prior.Board == null ||
                previous.BoardConfig != profile ||
                !sameProject ||
                !SamePath(prior.NuttxRoot, selected.NuttxRoot) ||
                !SamePath(prior.AppsRoot, selected.AppsRoot) ||
                !SamePath(prior.Board.Baseline, selected.Board.Baseline) ||
                string.IsNullOrWhiteSpace(prior.BoardDll) != string.IsNullOrWhiteSpace(selected.BoardDll);

            if (incompatible)
            {
                if (!resetOnBoardChange)
                    throw new InvalidOperationException($"This build directory belongs to {previous.BoardConfig} at {previous.SourceRoot}. Use a new build directory for a different kernel, apps tree or board.");
                shouldReset = true;
            }
        }

        var roots = BuildSidecarRoots(selected, hardware);
        string externalSymbolsFile = ResolveExternalSymbolsFile(selected);

        var builtCatalog = NuttXSidecarProvider.BuildSelectedCatalog(roots, externalSymbolsFile, selected.Board.Baseline);
        string dll = Path.Combine("catalog", builtCatalog.RulesId[..16] + ".dll");
        string destination = Path.Combine(fullDir, dll);
        string rulesId = builtCatalog.RulesId;
        string cachePath = Path.GetFullPath(builtCatalog.CachedDllPath);
        string catalogSha = SidecarCompiler.ComputeFileSha256Hex(cachePath);

        var identity = selected.Project;
        identity?.Validate();
        string defId = DefinitionId(rulesId, hardware);

        var workspace = new ConfigWorkspace(fullDir, sourceRoot, profile, selected, dll, identity, rulesId, defId, cachePath, catalogSha);
        workspace.LoadModel(out var warnings, null, false, hardware, builtCatalog.Modules);
        foreach (string warning in warnings)
            Console.Error.WriteLine("Warning: " + warning);

        if (shouldReset)
        {
            WorkspacePublication.InvalidateHeaderOutputs(workspace);
            NuttXFirmwareGenerator.Instance.Invalidate(workspace);
            WorkspacePublication.TryDeleteFile(workspace.UserFile);
            WorkspacePublication.TryDeleteFile(path);
        }

        PublishCatalogFiles(fullDir, builtCatalog, destination, catalogSha);

        var descriptor = new Descriptor(CurrentFormatVersion, sourceRoot, profile, selected, dll, identity, rulesId, defId, cachePath, catalogSha);
        ArtifactStaging.WriteIfChanged(path, JsonSerializer.Serialize(descriptor, FormattedJson.Descriptor) + "\n");

        if (previous?.Catalog != null && !string.Equals(previous.Catalog, dll, StringComparison.Ordinal))
        {
            string oldCatPath = Path.Combine(fullDir, previous.Catalog);
            WorkspacePublication.TryDeleteFile(oldCatPath);
        }
        return workspace;
    }

    private static List<(string Prefix, string RootDir, bool IsModule)> BuildSidecarRoots(Inputs selected, HardwareProfile? hardware = null)
    {
        bool filterByActiveModules = !string.IsNullOrWhiteSpace(selected.BoardDll) && hardware != null;
        HashSet<string>? activeSet = filterByActiveModules
            ? new HashSet<string>(hardware!.ActiveModules, StringComparer.Ordinal)
            : null;

        bool hasDeclaredSystemModules = filterByActiveModules && hardware!.HasDeclaredModules;
        bool includeApps = !hasDeclaredSystemModules || activeSet!.Contains("NuttX.apps");

        var roots = new List<(string Prefix, string RootDir, bool IsModule)>();
        if (includeApps)
            roots.Add(("apps", selected.AppsRoot, false));
        roots.Add(("nuttx", selected.NuttxRoot, false));

        foreach (var module in selected.Modules)
        {
            if (activeSet != null && !activeSet.Contains(module.Id))
                continue;
            roots.Add(("modules/" + module.Id, module.Root, true));
        }
        return roots;
    }

    private static string ResolveExternalSymbolsFile(Inputs selected)
    {
        string externalSymbolsFile = Path.Combine(selected.NuttxRoot, "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
        if (!File.Exists(externalSymbolsFile) && NuttXSidecarProvider.TryResolveDefaultRepoRoot() is { } fallbackRepo)
        {
            string fallback = Path.Combine(fallbackRepo, "nuttx", "tools", "CSConfig", "Convert", "ExternalSymbols.txt");
            if (File.Exists(fallback))
                return fallback;
        }
        return externalSymbolsFile;
    }

    private static bool FileMatchesSha256(string path, string expectedSha256)
    {
        if (!File.Exists(path))
            return false;
        try
        {
            return string.Equals(
                SidecarCompiler.ComputeFileSha256Hex(path),
                expectedSha256,
                StringComparison.Ordinal);
        }
        catch (IOException)
        {
            return false;
        }
        catch (UnauthorizedAccessException)
        {
            return false;
        }
    }

    private static void PublishCatalogFiles(
        string workspaceDirectory,
        CatalogBuildResult builtCatalog,
        string destination,
        string expectedCatalogSha256)
    {
        string catalogDir = Path.Combine(workspaceDirectory, "catalog");
        Directory.CreateDirectory(catalogDir);
        bool needsCopy = !FileMatchesSha256(destination, expectedCatalogSha256);
        if (needsCopy)
        {
            string tmpDll = destination + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try
            {
                File.Copy(builtCatalog.CachedDllPath, tmpDll, overwrite: true);
                File.Move(tmpDll, destination, overwrite: true);
            }
            finally
            {
                WorkspacePublication.TryDeleteFile(tmpDll);
            }
        }

        ArtifactStaging.WriteIfChanged(
            Path.Combine(catalogDir, "software-inputs.txt"),
            string.Join("\n", builtCatalog.SoftwareInputPaths) + (builtCatalog.SoftwareInputPaths.Length > 0 ? "\n" : ""));
        ArtifactStaging.WriteIfChanged(
            Path.Combine(catalogDir, "definition-id.txt"),
            builtCatalog.RulesId);
        WorkspacePublication.TryDeleteFile(Path.Combine(catalogDir, "cached-sidecar-dll.txt"));
    }

    private ConfigModule[] RefreshSourceCatalogIfNeeded(HardwareProfile? hardware)
    {
        using var publication = LockPublication(WorkspaceDirectory);

        string descriptorPath = Path.Combine(WorkspaceDirectory, DescriptorName);
        if (File.Exists(Path.Combine(WorkspaceDirectory, "csconfig-configuring")) || !File.Exists(descriptorPath))
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before loading.");

        Descriptor? onDisk;
        try
        {
            onDisk = JsonSerializer.Deserialize(File.ReadAllBytes(descriptorPath), FormattedJson.Descriptor);
        }
        catch (Exception ex) when (ex is FileNotFoundException or DirectoryNotFoundException)
        {
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before loading.", ex);
        }
        if (onDisk is not { FormatVersion: CurrentFormatVersion, Selection: { } diskSelection } ||
            !string.Equals(onDisk.BoardConfig, BoardConfig, StringComparison.Ordinal) ||
            !ProjectMatches(onDisk.Project, Project) ||
            !SelectionMatches(diskSelection, selection))
        {
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before loading.");
        }
        catalog = onDisk.Catalog;
        catalogDefinition = onDisk.CatalogDefinition;
        definitionId = onDisk.DefinitionId;
        catalogCachePath = onDisk.CatalogCachePath;
        catalogSha256 = onDisk.CatalogSha256;

        var builtCatalog = NuttXSidecarProvider.BuildSelectedCatalog(
            BuildSidecarRoots(selection, hardware),
            ResolveExternalSymbolsFile(selection),
            selection.Board.Baseline);

        string newCatalogRel = Path.Combine("catalog", builtCatalog.RulesId[..16] + ".dll");
        string destination = Path.Combine(WorkspaceDirectory, newCatalogRel);
        string newDefinitionId = DefinitionId(builtCatalog.RulesId, hardware);
        string newCachePath = Path.GetFullPath(builtCatalog.CachedDllPath);
        string newCatalogSha256 = SidecarCompiler.ComputeFileSha256Hex(newCachePath);
        if (string.Equals(builtCatalog.RulesId, catalogDefinition, StringComparison.Ordinal) &&
            string.Equals(newCatalogRel, catalog, StringComparison.Ordinal) &&
            string.Equals(newDefinitionId, definitionId, StringComparison.Ordinal) &&
            string.Equals(newCachePath, catalogCachePath, StringComparison.Ordinal) &&
            string.Equals(newCatalogSha256, catalogSha256, StringComparison.Ordinal) &&
            FileMatchesSha256(destination, newCatalogSha256))
        {
            return builtCatalog.Modules;
        }

        PublishCatalogFiles(WorkspaceDirectory, builtCatalog, destination, newCatalogSha256);

        string previousCatalog = catalog;
        catalog = newCatalogRel;
        catalogDefinition = builtCatalog.RulesId;
        definitionId = newDefinitionId;
        catalogCachePath = newCachePath;
        catalogSha256 = newCatalogSha256;

        var descriptor = new Descriptor(
            CurrentFormatVersion,
            SourceRoot,
            BoardConfig,
            selection,
            catalog,
            Project,
            catalogDefinition,
            definitionId,
            catalogCachePath,
            catalogSha256);
        ArtifactStaging.WriteIfChanged(
            descriptorPath,
            JsonSerializer.Serialize(descriptor, FormattedJson.Descriptor) + "\n");

        if (!string.Equals(previousCatalog, catalog, StringComparison.Ordinal))
        {
            string oldCatPath = Path.Combine(WorkspaceDirectory, previousCatalog);
            WorkspacePublication.TryDeleteFile(oldCatPath);
        }

        return builtCatalog.Modules;
    }

    private ConfigModule[] LoadWorkspaceModules(HardwareProfile? hardware)
    {
        if (Project == null)
            return RefreshSourceCatalogIfNeeded(hardware);

        string workspaceCatalogDll = Path.Combine(WorkspaceDirectory, catalog);
        if (!File.Exists(workspaceCatalogDll))
            throw new FileNotFoundException("The compiled configuration catalog is missing. Reconfigure this project.");
        return NuttXSidecarProvider.LoadModulesFromDllPath(workspaceCatalogDll, catalogCachePath, catalogSha256);
    }

    // Advance the projection version when the mapping from hardware to software changes.
    static string DefinitionId(string catalogId, HardwareProfile? profile) => profile == null ? catalogId :
        Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(
            "CSConfig hardware projection v9\0" + catalogId + "\0" + profile.Fingerprint())));

    static bool SamePath(string a, string b) => string.Equals(
        Path.GetFullPath(a),
        Path.GetFullPath(b),
        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

    private static bool SameOptionalPath(string? a, string? b) =>
        (string.IsNullOrWhiteSpace(a) && string.IsNullOrWhiteSpace(b)) ||
        (!string.IsNullOrWhiteSpace(a) && !string.IsNullOrWhiteSpace(b) && SamePath(a, b));

    private static bool ProjectMatches(ProjectIdentity? a, ProjectIdentity? b) =>
        (a == null && b == null) || (a != null && a.Matches(b));

    private static bool SelectionMatches(Inputs a, Inputs b)
    {
        if (!SamePath(a.NuttxRoot, b.NuttxRoot) ||
            !SamePath(a.AppsRoot, b.AppsRoot) ||
            !ProjectMatches(a.Project, b.Project) ||
            !SameOptionalPath(a.BoardDll, b.BoardDll) ||
            !string.Equals(a.Board.Id, b.Board.Id, StringComparison.Ordinal) ||
            !string.Equals(a.Board.Profile, b.Board.Profile, StringComparison.Ordinal) ||
            !SamePath(a.Board.Baseline, b.Board.Baseline) ||
            !string.Equals(a.Board.Module, b.Board.Module, StringComparison.Ordinal) ||
            !SameOptionalPath(a.Board.DeviceTreeAuthor, b.Board.DeviceTreeAuthor) ||
            !SameOptionalPath(a.Board.ConfigsDir, b.Board.ConfigsDir) ||
            !SameOptionalPath(a.Board.LinkerScript, b.Board.LinkerScript) ||
            !SameOptionalPath(a.Board.ToolchainFile, b.Board.ToolchainFile) ||
            a.Modules.Length != b.Modules.Length)
        {
            return false;
        }

        for (int i = 0; i < a.Modules.Length; i++)
        {
            var ma = a.Modules[i];
            var mb = b.Modules[i];
            if (!string.Equals(ma.Id, mb.Id, StringComparison.Ordinal) ||
                !string.Equals(ma.Kind, mb.Kind, StringComparison.Ordinal) ||
                !string.Equals(ma.Version, mb.Version, StringComparison.Ordinal) ||
                !SamePath(ma.Root, mb.Root) ||
                !SamePath(ma.Manifest, mb.Manifest) ||
                !string.Equals(ma.CmakeTarget, mb.CmakeTarget, StringComparison.Ordinal) ||
                !Equals(ma.Package, mb.Package) ||
                !SameOptionalPath(ma.NativeDir, mb.NativeDir) ||
                !SameOptionalPath(ma.IncludeDir, mb.IncludeDir) ||
                !SameOptionalPath(ma.HostDir, mb.HostDir) ||
                !SameOptionalPath(ma.DeviceTreeRoot, mb.DeviceTreeRoot) ||
                !SameOptionalPath(ma.DeviceTreeAuthor, mb.DeviceTreeAuthor) ||
                !SameOptionalPath(ma.ConfigsDir, mb.ConfigsDir) ||
                !SameOptionalPath(ma.LinkerScript, mb.LinkerScript) ||
                !SameOptionalPath(ma.ToolchainFile, mb.ToolchainFile) ||
                !SameOptionalPath(ma.Csconfig, mb.Csconfig))
            {
                return false;
            }
        }

        return true;
    }

    public void RequireRegisteredProject()
    {
        if (Project == null)
            throw new InvalidOperationException("This workspace has no registered kernel/apps identity. Configure a registered project with the current tools to create an editable .csconfig file.");
    }

    public void VerifyFreshLocked(ConvertedConfig? model = null) =>
        VerifyWorkspaceFreshLocked(model);

    private void VerifyWorkspaceFreshLocked(ConvertedConfig? model = null)
    {
        var current = Open(WorkspaceDirectory);
        if (!string.Equals(current.BoardConfig, BoardConfig, StringComparison.Ordinal) ||
            !string.Equals(current.catalog, catalog, StringComparison.Ordinal) ||
            !string.Equals(current.catalogDefinition, catalogDefinition, StringComparison.Ordinal) ||
            !string.Equals(current.definitionId, definitionId, StringComparison.Ordinal) ||
            !string.Equals(current.catalogSha256, catalogSha256, StringComparison.Ordinal) ||
            !ProjectMatches(current.Project, Project) ||
            !SelectionMatches(current.selection, selection))
        {
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before saving.");
        }
        if (model != null && current.Project != null)
            current.Project.RequireMatch(model.ProjectIdentity);
    }

    public void SaveUserConfig(ConvertedConfig model, string? path = null)
    {
        ArgumentNullException.ThrowIfNull(model);
        if (Project != null)
            Project.RequireMatch(model.ProjectIdentity);
        using var publication = LockPublication(WorkspaceDirectory);
        VerifyWorkspaceFreshLocked(model);
        string target = string.IsNullOrWhiteSpace(path) ? UserFile : path;
        bool savingWorkspaceUserFile = SamePath(target, UserFile);
        model.SaveUserConfig(target);
        if (savingWorkspaceUserFile && SnapshotFile != null)
        {
            try
            {
                model.SaveDiagnosticSnapshot(SnapshotFile);
            }
            catch
            {
                WorkspacePublication.TryDeleteFile(SnapshotFile);
                throw;
            }
        }
    }

    public void SaveBaseline(ConvertedConfig model, string? path = null)
    {
        ArgumentNullException.ThrowIfNull(model);
        if (Project != null)
            Project.RequireMatch(model.ProjectIdentity);
        string targetPath = Path.GetFullPath(path ?? selection.Board.Baseline);

        using var publication = LockPublication(WorkspaceDirectory);
        VerifyWorkspaceFreshLocked(model);
        var profile = LoadBoardProfileInProcess();
        var modules = LoadWorkspaceModules(profile);
        var sidecarRoots = GetModuleSidecarRoots(profile);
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
        var profile = configuredHardware ?? LoadBoardProfileInProcess();
        ConfigModule[] modules = preloadedModules ?? LoadWorkspaceModules(profile);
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
            GetModuleSidecarRoots(profile));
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

    public IWorkspaceSession ConfigureSelected(string workspaceDirectory, string inputsJsonPath, bool resetOnProfileChange = false, string? boardDllPath = null) =>
        ConfigWorkspace.ConfigureSelected(workspaceDirectory, inputsJsonPath, resetOnProfileChange, boardDllPath);

    public IWorkspaceSession OpenForUserFile(string userConfigPath) =>
        ConfigWorkspace.OpenForUserFile(userConfigPath);

    public ConvertedConfig LoadCatalog(string? sourceRoot = null, string? baselinePath = null)
    {
        string resolvedRoot = NuttXSidecarProvider.ResolveRepoRoot(sourceRoot);
        LoadedBaseline? loadedBaseline = !string.IsNullOrWhiteSpace(baselinePath)
            ? NuttXConfigExporter.Instance.ReadBaseline(baselinePath, normalizeHostBaseline: false)
            : null;

        return ConvertedConfig.Load(BoardProfiles.CreateLoadOptions(
            repoRoot: resolvedRoot,
            precompiledModules: null,
            loadedBaseline: loadedBaseline,
            sourceRootForOriginMapping: !string.IsNullOrWhiteSpace(sourceRoot) ? Path.GetFullPath(sourceRoot) : null));
    }

    public IDisposable LockPublication(string workspaceDirectory) =>
        ConfigWorkspace.LockPublication(workspaceDirectory);

    public string FormatMissingProjectMessage(ProjectIdentity project, string issue)
    {
        ArgumentNullException.ThrowIfNull(project);
        return $"{issue}\n所需内核 {project.Kernel}，apps {project.Apps}，板配置 {project.Board}" +
               string.Concat((project.Packages ?? []).Select(kv => $"\n模块包 {kv.Key}@{kv.Value}")) +
               string.Concat((project.Features ?? []).Select(feature => $"\n功能 {feature}")) +
               "\n请使用 nuttx-sdk register <包根目录> 注册所需版本并重新配置 CMake/MSBuild 工程。";
    }
}
