using System.Diagnostics;
using System.Text;
using System.Text.Json;

namespace Nuttx.PlatformConfig.Compiler;

internal static class Program
{
    private static readonly HashSet<string> ValueOptions = ["--source", "--profile",
        "--output", "--configuration", "--identity-base", "--diagnostics",
        "--resolved-config", "--selected-manifest", "--product-interface-manifest",
        "--target-abi-layout", "--target-abi-provenance",
        "--target-abi-expected", "--target-abi-registry",
        "--target-compiler", "--target-objcopy"];
    private static readonly HashSet<string> SwitchOptions = ["--emit-dtb-array", "--emit-canonical-json", "--emit-dts"];

    private static async Task<int> Main(string[] args)
    {
        string? diagnosticPath = null;
        string? sourcePath = null;
        try
        {
            var options = Parse(args);
            var stageOnly = args[0] == "stage";
            diagnosticPath = options.GetValueOrDefault("--diagnostics");
            var source = Path.GetFullPath(options["--source"]);
            sourcePath = source;
            var profile = Path.GetFullPath(options["--profile"]);
            var output = Path.GetFullPath(options["--output"]);
            var identityBase = options.TryGetValue("--identity-base", out var baseName)
                ? Path.GetFullPath(baseName) : null;
            if (Path.GetExtension(source) != ".cs" || !File.Exists(source) || !File.Exists(profile))
                throw new CliError("OSCFG_ARGUMENT", "source and profile must exist", 5);
            try
            {
                SelectedManifestReader.VerifyOpenedPlatform(
                    options["--selected-manifest"], source);
            }
            catch (InvalidDataException error)
            {
                const string prefix = "OSCFG_BINDING_VERSION: ";
                throw new CliError("OSCFG_BINDING_VERSION",
                    error.Message.StartsWith(prefix, StringComparison.Ordinal) ?
                    error.Message[prefix.Length..] : error.Message, 5);
            }
            if (identityBase is not null && !File.Exists(identityBase))
                throw new CliError("OSCFG_IDENTITY_CONFLICT", "identity base does not exist", 3);
            if (Path.GetFullPath(source) == output || Path.GetFullPath(profile) == output)
                throw new CliError("OSCFG_ARGUMENT", "output overlaps an input or target package", 5);
            if (diagnosticPath is not null)
            {
                var diagnostic = Path.GetFullPath(diagnosticPath);
                if (diagnostic == source || diagnostic == profile ||
                    diagnostic == identityBase || diagnostic == Path.Combine(output, "CURRENT") ||
                    diagnostic.StartsWith(output + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                    throw new CliError("OSCFG_ARGUMENT", "diagnostics overlaps an input or generation", 5);
            }

            var start = new ProcessStartInfo("dotnet") { UseShellExecute = false };
            start.ArgumentList.Add("run");
            start.ArgumentList.Add("--configuration");
            start.ArgumentList.Add(options.GetValueOrDefault("--configuration", "Release"));
            start.ArgumentList.Add("--verbosity");
            start.ArgumentList.Add("quiet");
            start.ArgumentList.Add("--file");
            start.ArgumentList.Add(source);
            start.ArgumentList.Add("--");
            if (stageOnly) start.ArgumentList.Add("--stage");
            start.ArgumentList.Add("--configuration");
            start.ArgumentList.Add(options.GetValueOrDefault("--configuration", "Release"));
            foreach (var (key, value) in options)
            {
                if (key is "--source" or "--configuration") continue;
                start.ArgumentList.Add(key);
                if (value.Length != 0) start.ArgumentList.Add(value);
            }
            using var child = Process.Start(start) ?? throw new CliError("OSCFG_ENVIRONMENT", "dotnet could not start", 5);
            await child.WaitForExitAsync();
            return child.ExitCode is 0 or 2 or 3 or 4 or 5 ? child.ExitCode : 2;
        }
        catch (CliError error)
        {
            Console.Error.WriteLine($"{error.Code}: {error.Message}");
            if (diagnosticPath is not null)
                TryWriteDiagnostic(diagnosticPath, error, sourcePath);
            return error.ExitCode;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception)
        {
            Console.Error.WriteLine($"OSCFG_ENVIRONMENT: {error.Message}");
            if (diagnosticPath is not null) TryWriteDiagnostic(diagnosticPath,
                new CliError("OSCFG_ENVIRONMENT", error.Message, 5), sourcePath);
            return 5;
        }
    }

    private static Dictionary<string, string> Parse(string[] args)
    {
        if (args.Length == 0 || args[0] is not ("build" or "stage"))
            throw new CliError("OSCFG_ARGUMENT", "expected build or stage", 5);
        var options = new Dictionary<string, string>(StringComparer.Ordinal);
        for (var i = 1; i < args.Length; i++)
        {
            var key = args[i];
            if (!ValueOptions.Contains(key) && !SwitchOptions.Contains(key) || options.ContainsKey(key))
                throw new CliError("OSCFG_ARGUMENT", $"unknown or duplicate argument {key}", 5);
            if (SwitchOptions.Contains(key)) options.Add(key, "");
            else
            {
                if (++i == args.Length || args[i].StartsWith("--", StringComparison.Ordinal))
                    throw new CliError("OSCFG_ARGUMENT", $"missing value for {key}", 5);
                options.Add(key, args[i]);
            }
        }
        foreach (var required in new[] { "--source", "--profile", "--output",
                     "--selected-manifest", "--product-interface-manifest", "--resolved-config",
                     "--target-abi-layout", "--target-abi-provenance",
                     "--target-abi-expected", "--target-abi-registry",
                     "--target-compiler", "--target-objcopy" })
            if (!options.ContainsKey(required)) throw new CliError("OSCFG_ARGUMENT", $"missing {required}", 5);
        if (options.TryGetValue("--configuration", out var configuration) && configuration is not ("Debug" or "Release"))
            throw new CliError("OSCFG_ARGUMENT", "configuration must be Debug or Release", 5);
        return options;
    }

    private static void TryWriteDiagnostic(string path, CliError error,
        string? sourcePath)
    {
        try
        {
            var data = new
            {
                formatVersion = 1,
                exitCode = error.ExitCode,
                diagnostics = new[] { new { code = error.Code, message = error.Message,
                    origin = new { file = sourcePath ?? "", line = 0,
                        column = 0, fieldPath = "/", expression = "" },
                    requested = "", supported = "", severity = "error" } }
            };
            File.WriteAllText(Path.GetFullPath(path), JsonSerializer.Serialize(data) + "\n", new UTF8Encoding(false));
        }
        catch (Exception writeError) when (writeError is IOException or UnauthorizedAccessException)
        {
            Console.Error.WriteLine($"OSCFG_OUTPUT_COMMIT: diagnostics: {writeError.Message}");
        }
    }

    private sealed class CliError(string code, string message, int exitCode) : Exception(message)
    {
        public string Code { get; } = code;
        public int ExitCode { get; } = exitCode;
    }
}
