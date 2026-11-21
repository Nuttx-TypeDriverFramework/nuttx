using System.Text.Json;
using System.Runtime.Loader;

namespace CSConfig.Runtime;

public sealed class ConfigWorkspace
{
    private sealed record Descriptor(int FormatVersion, string SourceRoot, string BoardConfig,
        Inputs? Selection = null, string? Catalog = null);
    private sealed record Inputs(string NuttxRoot, string AppsRoot, string BoardConfig, Board Board, Module[] Modules, string? KernelAlias = null);
    private sealed record Board(string Defconfig, string? Module);
    private sealed record Module(string Key, string Root, string Manifest, string Target);
    private readonly Inputs? selection;
    private readonly string? catalog;
    public bool HasSelectedSources => selection != null;
    public string SourceSummary => selection == null ? SourceRoot : string.Join(Environment.NewLine,
        new[] { $"NuttX  {selection.NuttxRoot}", $"apps  {selection.AppsRoot}" }
        .Concat(selection.Modules.Select(module => $"{module.Target}  {module.Root}")));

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
    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web) { WriteIndented = true };
    private const string DescriptorName = "csconfig-workspace.json";

    public string WorkspaceDirectory { get; }
    public string SourceRoot { get; }
    public string BoardConfig { get; }
    public string UserFile => Path.Combine(WorkspaceDirectory, "csconfig-user.json");
    public string HeaderFile => BoardConfig == "ics-stm32h723zg:typed-base"
        ? Path.Combine(WorkspaceDirectory, "include", "csconfig", "uart-config.h")
        : Path.Combine(WorkspaceDirectory, "include", "nuttx", "config.h");

    private ConfigWorkspace(string directory, string sourceRoot, string boardConfig, Inputs? selection = null, string? catalog = null)
    {
        WorkspaceDirectory = Path.GetFullPath(directory);
        SourceRoot = sourceRoot;
        BoardConfig = boardConfig;
        this.selection = selection;
        this.catalog = catalog;
    }

    public static ConfigWorkspace Open(string directory)
    {
        var data = JsonSerializer.Deserialize<Descriptor>(
            File.ReadAllBytes(Path.Combine(directory, DescriptorName)), Json);
        if (data is { FormatVersion: 2, Selection: { } selected, Catalog: not null })
        {
            if (!File.Exists(Path.Combine(selected.NuttxRoot, "CSConfig.cs")) || !Directory.Exists(selected.AppsRoot)
                || !File.Exists(selected.Board.Defconfig) || selected.Modules.Any(module => !File.Exists(module.Manifest)))
                throw new DirectoryNotFoundException("A selected repository, board configuration or module is unavailable. Reconfigure this project.");
            return new(directory, data.SourceRoot, data.BoardConfig, selected, data.Catalog);
        }
        if (data is not { FormatVersion: 1 } || string.IsNullOrWhiteSpace(data.SourceRoot) ||
            !Path.IsPathFullyQualified(data.SourceRoot) || string.IsNullOrWhiteSpace(data.BoardConfig))
            throw new InvalidDataException("Invalid CSConfig workspace descriptor: " + directory);
        if (!File.Exists(Path.Combine(data.SourceRoot, "nuttx", "CSConfig.cs")))
            throw new DirectoryNotFoundException("Workspace source tree is unavailable: " + data.SourceRoot);
        return new ConfigWorkspace(directory, data.SourceRoot, data.BoardConfig);
    }

    internal static ConfigWorkspace Configure(string directory, string root, string board)
    {
        var workspace = new ConfigWorkspace(directory, Path.GetFullPath(root), board);
        string path = Path.Combine(workspace.WorkspaceDirectory, DescriptorName);
        if (File.Exists(path))
        {
            var existing = Open(directory);
            if (existing.BoardConfig != board || !string.Equals(existing.SourceRoot, workspace.SourceRoot,
                OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
                throw new InvalidOperationException($"This build directory belongs to {existing.BoardConfig} at {existing.SourceRoot}. Choose a new build directory.");
        }
        workspace.LoadModel(out var warnings);
        foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
        if (!File.Exists(path))
        {
            Directory.CreateDirectory(directory);
            string temporary = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
            try
            {
                File.WriteAllText(temporary, JsonSerializer.Serialize(new Descriptor(1, workspace.SourceRoot, board), Json) + "\n");
                File.Move(temporary, path);
            }
            finally { File.Delete(temporary); }
        }
        return workspace;
    }

    internal static ConfigWorkspace ConfigureSelected(string directory, string inputFile, string assemblyFile)
    {
        var selected = JsonSerializer.Deserialize<Inputs>(File.ReadAllBytes(inputFile), Json)
            ?? throw new InvalidDataException("Missing selected repositories.");
        string profile = selected.Board.Module != null && selected.Modules.Any(m => m.Key == selected.Board.Module &&
            m.Target == "NuttxModule::IcsH723Board") && selected.BoardConfig.EndsWith(":typed-base", StringComparison.Ordinal)
            ? "ics-stm32h723zg:typed-base" : selected.BoardConfig;
        string path = Path.Combine(directory, DescriptorName);
        var previous = File.Exists(path) ? JsonSerializer.Deserialize<Descriptor>(File.ReadAllBytes(path), Json) : null;
        if (previous != null && (previous.Selection is not { } prior || previous.BoardConfig != profile
            || (prior.KernelAlias != null && prior.KernelAlias != selected.KernelAlias) || !SamePath(prior.NuttxRoot, selected.NuttxRoot)
            || !SamePath(prior.AppsRoot, selected.AppsRoot) || !SamePath(prior.Board.Defconfig, selected.Board.Defconfig)))
            throw new InvalidOperationException("Use a new build directory for a different kernel, apps tree or board.");
        string dll = Path.Combine("catalog", Guid.NewGuid().ToString("N") + ".dll");
        string destination = Path.Combine(directory, dll);
        File.Copy(assemblyFile, destination);
        string temporary = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        var workspace = new ConfigWorkspace(directory, selected.NuttxRoot, profile, selected, dll);
        try
        {
            workspace.LoadModel(out var warnings);
            foreach (string warning in warnings) Console.Error.WriteLine(warning);
            var descriptor = new Descriptor(2, selected.NuttxRoot, profile, selected, dll);
            File.WriteAllText(temporary, JsonSerializer.Serialize(descriptor, Json));
            File.Move(temporary, path, true);
        }
        catch { File.Delete(destination); throw; }
        finally { File.Delete(temporary); }
        if (previous?.Catalog != null) File.Delete(Path.Combine(directory, previous.Catalog));
        return workspace;
    }

    static bool SamePath(string a, string b) => string.Equals(Path.GetFullPath(a), Path.GetFullPath(b),
        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal);

    public void SaveUserConfig(ConvertedConfig model)
    {
        var current = Open(WorkspaceDirectory);
        if (current.BoardConfig != BoardConfig || current.catalog != catalog)
            throw new InvalidOperationException("The build directory was reconfigured. Reopen it before saving.");
        model.Session.Save(UserFile);
    }

    public ConvertedConfig LoadModel(out IReadOnlyList<string> warnings)
    {
        ConfigModule[]? modules = null;
        if (catalog != null)
        {
            using var dll = new FileStream(Path.Combine(WorkspaceDirectory, catalog), FileMode.Open, FileAccess.Read,
                FileShare.Read | FileShare.Delete);
            var context = new AssemblyLoadContext(null, isCollectible: true);
            try
            {
                var entry = context.LoadFromStream(dll).GetType("WorkspaceDescriptions", throwOnError: true)!;
                modules = entry.GetMethod("Modules")!.CreateDelegate<Func<ConfigModule[]>>()();
            }
            finally { context.Unload(); }
        }
        var model = ConvertedConfig.LoadBoard(selection?.NuttxRoot ?? Path.Combine(SourceRoot, "nuttx"), BoardConfig,
            Path.Combine(WorkspaceDirectory, "board-tree"), modules, selection?.Board.Defconfig);
        warnings = File.Exists(UserFile) ? model.LoadUserConfig(UserFile) : [];
        return model;
    }
}
