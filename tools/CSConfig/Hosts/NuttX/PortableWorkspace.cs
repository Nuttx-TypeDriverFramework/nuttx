using System.Diagnostics;
using System.Text;
using System.Text.Json;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed partial class ConfigWorkspace
{
    internal const string NoProjectInSnapshot =
        "This snapshot was saved without a registered project identity and can only be viewed. Create a new file from a configured registered project.";

    public static ConfigWorkspace OpenForUserFile(string path)
    {
        var project = ConvertedConfig.ReadProductFile(path, NuttXSymbolFormat.Instance).Project
            ?? throw new InvalidDataException(NoProjectInSnapshot);
        project.Validate();
        var temporary = Directory.CreateTempSubdirectory("CSConfig-restore-");
        string build = Path.Combine(temporary.FullName, "build");
        string inputsPath = Path.Combine(build, "csconfig-inputs.json");
        try
        {
            string source = temporary.FullName;
            File.WriteAllText(
                Path.Combine(source, "csconfig-project.json"),
                JsonSerializer.Serialize(project, FormattedJson.ProjectIdentity) + "\n",
                new UTF8Encoding(false));

            string projectScript = ResolveProjectInitScript();
            string pythonExe = FindPythonExecutable();

            var command = new ProcessStartInfo(pythonExe)
            {
                UseShellExecute = false,
                CreateNoWindow = true,
                WorkingDirectory = source,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            foreach (string arg in new[] { "-B", projectScript, "resolve", source, "--output", inputsPath })
                command.ArgumentList.Add(arg);

            using var process = Process.Start(command)
                ?? throw new IOException($"Cannot start Python '{pythonExe}' to resolve the registered project.");
            var output = process.StandardOutput.ReadToEndAsync();
            var error = process.StandardError.ReadToEndAsync();
            process.WaitForExit();
            string diagnostics = error.GetAwaiter().GetResult() + "\n" + output.GetAwaiter().GetResult();
            if (process.ExitCode != 0)
            {
                throw new InvalidDataException(
                    $"Could not restore kernel '{project.Kernel}', apps '{project.Apps}', board '{project.Board}'.\n{diagnostics.Trim()}");
            }

            var workspace = ConfigureSelected(build, inputsPath);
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

    internal static string ResolveProjectInitScript()
    {
        if (NuttXSidecarProvider.TryResolveDefaultRepoRoot() is { } repoRoot)
        {
            string inRepo = Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "ProjectInit", "project.py");
            if (File.Exists(inRepo))
                return inRepo;
        }

        for (var dir = new DirectoryInfo(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            string direct = Path.Combine(dir.FullName, "ProjectInit", "project.py");
            if (File.Exists(direct))
                return direct;
            string viaTools = Path.Combine(dir.FullName, "nuttx", "tools", "CSConfig", "ProjectInit", "project.py");
            if (File.Exists(viaTools))
                return viaTools;
        }

        throw new FileNotFoundException(
            "Cannot locate ProjectInit/project.py for portable project resolution.",
            Path.Combine(AppContext.BaseDirectory, "ProjectInit", "project.py"));
    }

    private static string FindPythonExecutable()
    {
        string[] candidates = OperatingSystem.IsWindows() ? ["python", "python3"] : ["python3", "python"];
        foreach (string candidate in candidates)
        {
            try
            {
                var psi = new ProcessStartInfo(candidate)
                {
                    UseShellExecute = false,
                    CreateNoWindow = true,
                    RedirectStandardOutput = true,
                    RedirectStandardError = true
                };
                psi.ArgumentList.Add("--version");
                using var proc = Process.Start(psi);
                if (proc == null)
                    continue;
                proc.WaitForExit(5000);
                if (proc.HasExited && proc.ExitCode == 0)
                    return candidate;
            }
            catch { }
        }
        throw new FileNotFoundException("Python 3 interpreter is required to resolve registered CSConfig packages.");
    }

    static void RemoveRestoreDirectory(DirectoryInfo temporary)
    {
        try { temporary.Delete(true); }
        catch (IOException) { }
        catch (UnauthorizedAccessException) { }
    }
}
