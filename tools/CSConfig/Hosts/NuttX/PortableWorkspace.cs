using System.Diagnostics;
using System.Text.Json;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed partial class ConfigWorkspace
{
    internal const string NoProjectInSnapshot =
        "This snapshot was saved without a registered project identity and can only be viewed. Create a new file from a configured registered project.";

    public static ConfigWorkspace OpenForUserFile(string path)
    {
        var project = ConvertedConfig.ReadSnapshot(path, NuttXSymbolFormat.Instance).Project
            ?? throw new InvalidDataException(NoProjectInSnapshot);
        project.Validate();
        var temporary = Directory.CreateTempSubdirectory("CSConfig-restore-");
        string build = Path.Combine(temporary.FullName, "build");
        try
        {
            string source = temporary.FullName;
            using (var template = typeof(ConfigWorkspace).Assembly.GetManifestResourceStream("CSConfig.Project.cmake.in")!)
            using (var cmakeLists = File.Create(Path.Combine(source, "CMakeLists.txt")))
                template.CopyTo(cmakeLists);
            File.WriteAllText(
                Path.Combine(source, "csconfig-project.json"),
                JsonSerializer.Serialize(
                    new PortableProjectFile(2, project.Kernel, project.Apps, project.Modules, project.Board, project.Features),
                    WorkspaceJsonContext.Default.PortableProjectFile));
            var command = new ProcessStartInfo("cmake")
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                WorkingDirectory = source,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            foreach (string arg in new[] { "-S", source, "-B", build, "-G", "Ninja" }) command.ArgumentList.Add(arg);
            using var process = Process.Start(command) ?? throw new IOException("Cannot start CMake for the registered project.");
            var output = process.StandardOutput.ReadToEndAsync();
            var error = process.StandardError.ReadToEndAsync();
            process.WaitForExit();
            string diagnostics = error.GetAwaiter().GetResult() + "\n" + output.GetAwaiter().GetResult();
            if (process.ExitCode != 0)
                throw new InvalidDataException($"Could not restore kernel '{project.Kernel}', apps '{project.Apps}', board '{project.Board.Module}/{project.Board.Name}:{project.Board.Config}'.\n{diagnostics.Trim()}");
            var workspace = Open(build);
            project.RequireMatch(workspace.Project);
            AppDomain.CurrentDomain.ProcessExit += (_, _) => RemoveRestoreDirectory(temporary);
            return workspace;
        }
        catch
        {
            RemoveRestoreDirectory(temporary);
            throw;
        }
    }

    static void RemoveRestoreDirectory(DirectoryInfo temporary)
    {
        try { temporary.Delete(true); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }
}
