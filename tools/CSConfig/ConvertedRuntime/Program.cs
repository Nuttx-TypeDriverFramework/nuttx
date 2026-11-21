using CSConfig.Runtime;
using Nuttx.CSConfig;

try
{
    if (args is ["--configure-selected", var selectedDirectory, var inputs, var assembly])
    {
        var selected = ConfigWorkspace.ConfigureSelected(selectedDirectory, inputs, assembly);
        Console.WriteLine($"CSConfig {selected.BoardConfig} in {selected.WorkspaceDirectory}");
        return 0;
    }
    if (args is ["--configure-workspace", var directory, var root, var board])
    {
        var workspace = ConfigWorkspace.Configure(directory, root, board);
        Console.WriteLine($"CSConfig {workspace.BoardConfig} in {workspace.WorkspaceDirectory}");
        return 0;
    }
    if (args is ["--build-dir", var buildDirectory, "--export-header"])
    {
        var workspace = ConfigWorkspace.Open(buildDirectory);
        var config = workspace.LoadModel(out var warnings);
        foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
        config.ExportHeader(workspace.HeaderFile, Path.Combine(workspace.WorkspaceDirectory, ".config"));
        Console.WriteLine(workspace.HeaderFile);
        return 0;
    }
    var positional = new List<string>();
    string? load = null, save = null;
    for (int i = 0; i < args.Length; i++)
    {
        if (args[i] is "--load-user" or "--save-user")
        {
            string option = args[i];
            if (++i == args.Length) throw new ArgumentException("Missing file for " + option);
            if (option == "--load-user") load = args[i]; else save = args[i];
        }
        else positional.Add(args[i]);
    }
    if (positional.Count is < 2 or > 4)
        throw new ArgumentException("Usage: ConvertedRuntime --compiled|CUSTOMER_ROOT|--authoring-example OUTPUT_CONFIG_H [strict-selections.json|-] [baseline.config] [--load-user FILE] [--save-user FILE]");
    string output = Path.GetFullPath(positional[1]);
    var paths = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
    if (positional.Skip(2).Append(load).Append(save).Any(path => path != null && path != "-" && paths.Equals(Path.GetFullPath(path), output)))
        throw new ArgumentException("Choose different files for the exported header and the configuration.");
    var model = positional[0] == "--authoring-example" ? ConvertedConfig.LoadAuthoringExample() :
        ConvertedConfig.Load(positional[0] == "--compiled" ? null : positional[0], positional.Count == 4 ? positional[3] : null);
    if (load != null)
        foreach (string warning in model.LoadUserConfig(load)) Console.Error.WriteLine("Warning: " + warning);
    if (positional.Count >= 3 && positional[2] != "-")
        model.SetValues(ConfigPublication.ReadSelections(positional[2]));
    model.ExportHeader(positional[1]);
    if (save != null) model.SaveUserConfig(save);
    Console.WriteLine($"{Path.GetFullPath(positional[1])} ({model.UnreachableSources.Count} unreachable C# sources)");
    foreach (string info in model.Diagnostics) Console.WriteLine(info);
    return 0;
}
catch (Exception error) { Console.Error.WriteLine(error.Message); return 1; }
