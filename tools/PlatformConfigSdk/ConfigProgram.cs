using System.Runtime.CompilerServices;
using Nuttx.PlatformConfig.Compiler;

namespace Nuttx.PlatformConfig;

public static class ConfigProgram
{
    public static int Run(string[] args,
        Func<TargetCapabilities, ConfigContext, PlatformDescription> build,
        [CallerFilePath] string sourcePath = "") =>
        RunCore(args, build, [], sourcePath);

    public static int Run(string[] args,
        Func<TargetCapabilities, ConfigContext, PlatformDescription> build,
        IReadOnlyList<GeneratedPackageBinding> selectedBindings,
        [CallerFilePath] string sourcePath = "") =>
        RunCore(args, build, selectedBindings, sourcePath);

    private static int RunCore(string[] args,
        Func<TargetCapabilities, ConfigContext, PlatformDescription> build,
        IReadOnlyList<GeneratedPackageBinding> selectedBindings,
        string sourcePath)
    {
        HostRunOptions? options = null;
        ConfigContext? context = null;
        try
        {
            ArgumentNullException.ThrowIfNull(build);
            ArgumentNullException.ThrowIfNull(selectedBindings);
            options = HostRunOptions.Parse(args);
            SelectedManifestReader.VerifyOpenedPlatform(
                options.SelectedManifestPath, sourcePath);
            var inputs = ConfigPreflight.Read(options);
            var target = ConfigTargetBuilder.Build(inputs, selectedBindings);
            var selectedPool = ProductMemoryProfile.Read(inputs.Profile,
                target.Memory.Compiled, target.Memory.HasSelectedDmaRoute);
            context = new ConfigContext(target.Target,
                new SourceCatalog(inputs.Schema, target.SelectedPackageHost),
                target.ClockTemplates,
                target.Roles, target.SelectedPackageHost,
                target.InterfaceTemplates,
                selectedPool?.PoolBytes ?? 0UL, sourcePath);
            PlatformDescription root;
            var standardOutput = Console.Out;
            try
            {
                Console.SetOut(Console.Error);
                root = build(target.Target, context) ??
                    throw new InvalidDataException("OSCFG_REFERENCE: board Build returned null");
            }
            catch (Exception error)
            {
                throw new ConfigScriptFailure(error);
            }
            finally { Console.SetOut(standardOutput); }
            context.Freeze(root);
            ConfigGraphValidator.Validate(context, root, inputs.Schema,
                inputs.Profile);
            var publisher = new GenerationPublisher(options.OutputRoot);
            var baseline = IdentityBaselineResolver.Read(options, publisher);
            var identity = ConfigIdentityCompiler.Assign(context, root,
                baseline.History);
            var files = CanonicalPlatformCompiler.Compile(inputs, target,
                context, root, identity, options);
            var receipt = publisher.Stage(files, baseline.Current);
            if (options.StageOnly)
            {
                if (!WriteDiagnostics(options.DiagnosticsPath, 0, []))
                    return 4;
                Console.Out.WriteLine("STAGED " + receipt.AbsoluteGenerationDir);
                return 0;
            }
            throw new InvalidDataException(
                "OSCFG_OUTPUT_COMMIT: final same-generation ELF/map proof is absent");
        }
        catch (Exception error)
        {
            var (code, exitCode, detail) = Classify(error);
            var diagnostic = new ConfigDiagnostic(code, detail,
                new SourceOrigin(sourcePath, 0, 0, "/", ""), "", "",
                DiagnosticSeverity.Error);
            var diagnostics = context is null ? [diagnostic] :
                context.Diagnostics.Concat([diagnostic]).ToArray();
            Console.Error.WriteLine($"{code}: {detail}");
            WriteDiagnostics(options?.DiagnosticsPath, exitCode,
                diagnostics);
            return exitCode;
        }
    }

    private static (string Code, int ExitCode, string Detail) Classify(
        Exception error)
    {
        if (error is ConfigScriptFailure failed &&
            failed.InnerException is InvalidDataException input)
            return Classify(input);
        if (error is ConfigScriptFailure script)
            return ("OSCFG_SCRIPT", 2, script.InnerException?.Message ??
                script.Message);
        var message = error.Message;
        var delimiter = message.IndexOf(':');
        var code = delimiter > 0 &&
            message[..delimiter].StartsWith("OSCFG_", StringComparison.Ordinal) ?
            message[..delimiter] : "OSCFG_ENVIRONMENT";
        var detail = delimiter > 0 && code != "OSCFG_ENVIRONMENT" ?
            message[(delimiter + 1)..].TrimStart() : message;
        var exit = code switch
        {
            "OSCFG_ARGUMENT" or "OSCFG_ENVIRONMENT" => 5,
            "OSCFG_OUTPUT_COMMIT" or "OSCFG_OUTPUT_BUSY" => 4,
            "OSCFG_IDENTITY_CONFLICT" or "OSCFG_REFERENCE" or
            "OSCFG_BUDGET" or "OSCFG_SCHEMA_VERSION" or
            "OSCFG_BINDING_VERSION" => 3,
            _ => 3
        };
        return (code, exit, detail);
    }

    private static bool WriteDiagnostics(string? path, int exitCode,
        IEnumerable<ConfigDiagnostic> diagnostics)
    {
        if (path is null) return true;
        try
        {
            ConfigDiagnosticsWriter.Write(path, exitCode, diagnostics);
            return true;
        }
        catch (Exception error) when (error is IOException or
            UnauthorizedAccessException)
        {
            Console.Error.WriteLine($"OSCFG_OUTPUT_COMMIT: diagnostics: {error.Message}");
            return false;
        }
    }

    private sealed class ConfigScriptFailure(Exception error) :
        Exception("board Build failed", error);
}
