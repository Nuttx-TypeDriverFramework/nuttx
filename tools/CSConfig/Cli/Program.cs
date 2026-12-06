using System.CommandLine;
using System.Security.Cryptography;
using System.Text;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.Runtime;

namespace CSConfig.Cli;

internal static class Program
{
    public static int Main(string[] args)
    {
        var rootCommand = new RootCommand("CSConfig unified configuration and executable C# hardware description compiler.");

        var hostOpt = new Option<string?>("--host")
        {
            Description = "Host plugin id, directory, or assembly path (overrides automatic discovery).",
            Recursive = true
        };
        rootCommand.Add(hostOpt);

        IHostAdapter RequireHost(ParseResult parseResult) =>
            HostPluginLoader.DiscoverRequired(parseResult.GetValue(hostOpt));

        IHostAdapter? TryHost(ParseResult parseResult)
        {
            string? selector = parseResult.GetValue(hostOpt);
            return string.IsNullOrWhiteSpace(selector)
                ? HostPluginLoader.TryDiscover()
                : HostPluginLoader.DiscoverRequired(selector);
        }

        // 1. configure-selected
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Workspace build directory to initialize.", Required = true };
            var inputsOpt = new Option<string>("--inputs") { Description = "Resolved package inputs JSON file path.", Required = true };
            var resetOpt = new Option<bool>("--reset-on-profile-change", "--reset-on-board-change") { Description = "Reset workspace artifacts if previously configured for a different profile." };

            var cmd = new Command("configure-selected", "Initialize a CSConfig workspace from resolved inputs.")
            {
                workspaceOpt, inputsOpt, resetOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                var session = host.Workspace.ConfigureSelected(
                    parseResult.GetValue(workspaceOpt)!,
                    parseResult.GetValue(inputsOpt)!,
                    parseResult.GetValue(resetOpt));
                Console.WriteLine($"CSConfig {session.Profile} in {session.WorkspaceDirectory}");
            }));
            rootCommand.Add(cmd);
        }

        // 3. export-devicetree
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
            var dtbOutOpt = new Option<string?>("--dtb-out") { Description = "Optional output directory for standalone <board>.dtb and <board>-dtb.hex bundles." };

            var cmd = new Command("export-devicetree", "Generate hardware description outputs and binary DTB without modifying configuration headers.")
            {
                workspaceOpt, dtbOutOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                string dtDir = parseResult.GetValue(workspaceOpt)!;
                string? dtbOut = parseResult.GetValue(dtbOutOpt);
                using var publication = host.Workspace.LockPublication(dtDir);
                var session = host.Workspace.Open(dtDir);
                bool registeredHardware = session.Project != null && session.HasHardware;
                try
                {
                    var model = session.LoadModel(out var warnings);
                    if (registeredHardware && warnings.Count != 0)
                        throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
                    foreach (var warning in warnings)
                        Console.Error.WriteLine("Warning: " + warning);
                    var hardware = host.Hardware.LoadFromWorkspace(session)
                        ?? throw new InvalidOperationException("Hardware export requires a workspace with a C# hardware description.");
                    var result = host.FirmwareGenerator.Generate(new FirmwareGenerationRequest(
                        session, model, hardware, dtbOut));
                    Console.WriteLine($"DeviceTree [{result.ModeLabel}] -> {result.OutputDirectory}");
                }
                catch
                {
                    host.FirmwareGenerator.Invalidate(session);
                    throw;
                }
            }));
            rootCommand.Add(cmd);
        }

        // 4. export-header
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
            var userConfigOpt = new Option<string?>("--user-config") { Description = "Explicit .csconfig user selections file (requires registered project)." };

            var cmd = new Command("export-header", "Generate configuration header and resolved config outputs without modifying hardware outputs.")
            {
                workspaceOpt, userConfigOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                string buildDirectory = parseResult.GetValue(workspaceOpt)!;
                string? explicitUser = parseResult.GetValue(userConfigOpt);
                var session = host.Workspace.Open(buildDirectory);
                if (explicitUser != null)
                    session.RequireRegisteredProject();
                using var publication = host.Workspace.LockPublication(buildDirectory);
                bool registeredHardware = session.Project != null && session.HasHardware;
                try
                {
                    var config = session.LoadModel(out var warnings, explicitUser);
                    if (registeredHardware && warnings.Count != 0)
                        throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
                    foreach (var warning in warnings)
                        Console.Error.WriteLine("Warning: " + warning);
                    host.ConfigExporter.Export(config, new ConfigExportOptions(session.HeaderFile, session.ResolvedConfigFile));
                    if (session.SnapshotFile != null)
                        config.SaveDiagnosticSnapshot(session.SnapshotFile);
                }
                catch when (registeredHardware)
                {
                    TryDeleteFile(session.HeaderFile);
                    if (session.ResolvedConfigFile != null)
                        TryDeleteFile(session.ResolvedConfigFile);
                    throw;
                }
                Console.WriteLine(session.HeaderFile);
            }));
            rootCommand.Add(cmd);
        }

        // 5. sync-build
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
            var stampOpt = new Option<string>("--stamp") { Description = "Stamp file updated via Write-If-Changed when synced firmware inputs change.", Required = true };
            var requireUserOpt = new Option<bool>("--require-user-file") { Description = "Require the workspace user configuration file (.csconfig) to exist." };
            var dtbOutOpt = new Option<string?>("--dtb-out") { Description = "Optional output directory for standalone <board>.dtb and <board>-dtb.hex bundles." };

            var cmd = new Command("sync-build", "Synchronize hardware outputs and configuration header via Write-If-Changed prior to firmware compilation.")
            {
                workspaceOpt, stampOpt, requireUserOpt, dtbOutOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                string syncDir = parseResult.GetValue(workspaceOpt)!;
                string stampFile = parseResult.GetValue(stampOpt)!;
                bool requireUserFile = parseResult.GetValue(requireUserOpt);
                string? dtbOut = parseResult.GetValue(dtbOutOpt);

                using var publication = host.Workspace.LockPublication(syncDir);
                var session = host.Workspace.Open(syncDir);
                if (requireUserFile && !File.Exists(session.UserConfigFile))
                    throw new InvalidOperationException($"Save the selected CSConfig configuration in {session.UserConfigFile}");
                bool registeredHardware = session.Project != null && session.HasHardware;
                var model = session.LoadModel(out var warnings);
                if (registeredHardware && warnings.Count != 0)
                    throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
                foreach (var warning in warnings)
                    Console.Error.WriteLine("Warning: " + warning);

                if (session.HasHardware)
                {
                    var hardware = host.Hardware.LoadFromWorkspace(session)
                        ?? throw new InvalidOperationException("Firmware artifact sync requires a workspace with a C# hardware description.");

                    host.FirmwareGenerator.Generate(new FirmwareGenerationRequest(
                        session, model, hardware, dtbOut));
                }
                host.ConfigExporter.Export(model, new ConfigExportOptions(session.HeaderFile, session.ResolvedConfigFile));
                if (session.SnapshotFile != null)
                    model.SaveDiagnosticSnapshot(session.SnapshotFile);

                string digest = host.FirmwareGenerator.ComputeInputsDigest(session);
                ArtifactStaging.WriteIfChanged(stampFile, digest + "\n");
            }));
            rootCommand.Add(cmd);
        }

        // 6. decode-dtb
        {
            var dtbArg = new Argument<string>("dtb-file") { Description = "Path to the standard FDT binary .dtb file." };
            var outputOpt = new Option<string?>("--output", "-o") { Description = "Optional output JSON file path (writes to stdout if omitted)." };

            var cmd = new Command("decode-dtb", "Decode a standard FDT binary .dtb file into human-readable structured JSON.")
            {
                dtbArg, outputOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                string dtbPath = Path.GetFullPath(parseResult.GetValue(dtbArg)!);
                if (!File.Exists(dtbPath))
                    throw new FileNotFoundException($"DTB file not found: {dtbPath}", dtbPath);
                byte[] dtbBytes = File.ReadAllBytes(dtbPath);
                IHostAdapter? host = TryHost(parseResult);
                string json = host != null
                    ? host.FirmwareGenerator.DecodeDtbToJson(dtbBytes)
                    : FdtDecoder.DecodeToJson(dtbBytes);
                string? outPath = parseResult.GetValue(outputOpt);
                if (string.IsNullOrWhiteSpace(outPath))
                {
                    Console.Out.Write(json);
                }
                else
                {
                    string fullOut = Path.GetFullPath(outPath);
                    if (Path.GetDirectoryName(fullOut) is { Length: > 0 } dir)
                        Directory.CreateDirectory(dir);
                    File.WriteAllText(fullOut, json, new UTF8Encoding(false));
                    Console.WriteLine(fullOut);
                }
            }));
            rootCommand.Add(cmd);
        }

        // 7. save-user
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized registered CSConfig workspace directory.", Required = true };
            var outputOpt = new Option<string>("--output", "-o") { Description = "Destination .csconfig file path.", Required = true };
            var userConfigOpt = new Option<string?>("--user-config") { Description = "Optional existing .csconfig file to load before applying edits." };
            var editsOpt = new Option<string?>("--edits") { Description = "Optional JSON file of symbol overrides." };

            var cmd = new Command("save-user", "Evaluate and save a .csconfig user configuration file.")
            {
                workspaceOpt, outputOpt, userConfigOpt, editsOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                var session = host.Workspace.Open(parseResult.GetValue(workspaceOpt)!);
                session.RequireRegisteredProject();
                string newFile = parseResult.GetValue(outputOpt)!;
                string? loadFile = parseResult.GetValue(userConfigOpt);
                string? edits = parseResult.GetValue(editsOpt);
                ConvertedConfig.ValidateUserFilePath(newFile);
                var config = session.LoadModel(out var warnings, loadFile, loadDefaultUserFile: false);
                if (warnings.Count != 0)
                    throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
                if (edits != null)
                {
                    if (Path.GetFullPath(edits).Equals(Path.GetFullPath(newFile),
                        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
                        throw new ArgumentException("Choose separate paths for edits and the saved configuration.");
                    config.SetValues(ConvertedConfig.ReadSelections(edits));
                }
                session.SaveUserConfig(config, newFile);
                Console.WriteLine(Path.GetFullPath(newFile));
            }));
            rootCommand.Add(cmd);
        }

        // 8. open-user
        {
            var userConfigOpt = new Option<string>("--user-config") { Description = "Saved .csconfig file with registered project identity.", Required = true };
            var headerOpt = new Option<string>("--export-header") { Description = "Destination C header file path.", Required = true };
            var editsOpt = new Option<string?>("--edits") { Description = "Optional JSON file of symbol overrides." };
            var saveUserOpt = new Option<string?>("--save-user") { Description = "Optional .csconfig destination to save updated selections." };

            var cmd = new Command("open-user", "Restore a portable .csconfig file via its registered project identity and export a C header.")
            {
                userConfigOpt, headerOpt, editsOpt, saveUserOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                string file = parseResult.GetValue(userConfigOpt)!;
                string header = parseResult.GetValue(headerOpt)!;
                string? edits = parseResult.GetValue(editsOpt);
                string? saveFile = parseResult.GetValue(saveUserOpt);
                if (saveFile != null)
                    ConvertedConfig.ValidateUserFilePath(saveFile);
                var pathComparison = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
                bool Same(string first, string second) => pathComparison.Equals(Path.GetFullPath(first), Path.GetFullPath(second));
                if (new[] { file, edits, saveFile }.Any(input => input != null && Same(input, header)) ||
                    (saveFile != null && edits != null && Same(saveFile, edits)))
                    throw new ArgumentException("Choose separate paths for the header, edits and configuration.");
                var session = host.Workspace.OpenForUserFile(file);
                var config = session.LoadModel(out var warnings, file);
                foreach (string warning in warnings)
                    Console.Error.WriteLine("Warning: " + warning);
                if (edits != null)
                    config.SetValues(ConvertedConfig.ReadSelections(edits));
                host.ConfigExporter.Export(config, new ConfigExportOptions(header));
                if (saveFile != null)
                    session.SaveUserConfig(config, saveFile);
                Console.WriteLine(Path.GetFullPath(header));
            }));
            rootCommand.Add(cmd);
        }

        // 9. export-standalone
        {
            var outputOpt = new Option<string>("--output", "-o") { Description = "Destination C header file path.", Required = true };
            var sourceOpt = new Option<string>("--source")
            {
                Description = "Catalog source: 'compiled', 'authoring-example', or path to source root.",
                DefaultValueFactory = _ => "compiled"
            };
            var editsOpt = new Option<string?>("--edits") { Description = "Optional JSON file of symbol overrides." };
            var baselineOpt = new Option<string?>("--baseline") { Description = "Optional baseline configuration file." };
            var saveUserGuardOpt = new Option<string?>("--save-user") { Description = "Unsupported in standalone mode (requires registered project identity)." };
            var loadUserGuardOpt = new Option<string?>("--user-config") { Description = "Unsupported in standalone mode (requires registered project identity)." };

            var cmd = new Command("export-standalone", "Evaluate standalone C# catalog or authoring example and export a C header.")
            {
                outputOpt, sourceOpt, editsOpt, baselineOpt, saveUserGuardOpt, loadUserGuardOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                if (parseResult.GetValue(saveUserGuardOpt) is { } badSave)
                {
                    ConvertedConfig.ValidateUserFilePath(badSave);
                    throw new ArgumentException("This mode has no registered project identity. Use 'open-user' or 'save-user --workspace' with a registered project.");
                }
                if (parseResult.GetValue(loadUserGuardOpt) is { } badLoad)
                {
                    ConvertedConfig.ValidateUserFilePath(badLoad);
                    throw new ArgumentException("This mode has no registered project identity. Use 'open-user' or 'export-header --workspace' with a registered project.");
                }
                string output = Path.GetFullPath(parseResult.GetValue(outputOpt)!);
                string source = parseResult.GetValue(sourceOpt)!;
                string? edits = parseResult.GetValue(editsOpt);
                string? baseline = parseResult.GetValue(baselineOpt);
                var paths = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
                if ((edits != null && paths.Equals(Path.GetFullPath(edits), output)) ||
                    (baseline != null && paths.Equals(Path.GetFullPath(baseline), output)))
                    throw new ArgumentException("Choose different files for the exported header and its inputs.");

                ConvertedConfig model;
                IHostAdapter? exporterHost = null;
                if (source == "authoring-example")
                {
                    if (baseline != null)
                        throw new ArgumentException("The authoring-example source does not accept a --baseline file.");
                    if (!string.IsNullOrWhiteSpace(parseResult.GetValue(hostOpt)))
                        _ = RequireHost(parseResult);
                    model = LoadAuthoringExample();
                }
                else
                {
                    string? explicitHost = parseResult.GetValue(hostOpt);
                    if (source != "compiled" && !Directory.Exists(source))
                        throw new DirectoryNotFoundException($"Source directory not found: {source}");

                    if (source != "compiled" && string.IsNullOrWhiteSpace(explicitHost) &&
                        File.Exists(Path.Combine(source, "CSConfig.cs")) && baseline == null)
                    {
                        string fullRoot = Path.GetFullPath(source);
                        model = ConvertedConfig.Load(new SidecarLoadOptions
                        {
                            EntrySource = "CSConfig.cs",
                            Roots = [new SidecarRootSpec("", fullRoot)]
                        });
                    }
                    else
                    {
                        exporterHost = TryHost(parseResult) ?? RequireHost(parseResult);
                        model = exporterHost.Workspace.LoadCatalog(source == "compiled" ? null : source, baseline);
                    }
                }

                if (edits != null)
                    model.SetValues(ConvertedConfig.ReadSelections(edits));
                if (exporterHost != null)
                    exporterHost.ConfigExporter.Export(model, new ConfigExportOptions(output));
                else
                    model.ExportHeader(output);
                Console.WriteLine($"{output} ({model.UnreachableSources.Count} unreachable C# sources)");
                foreach (string info in model.Diagnostics)
                    Console.WriteLine(info);
            }));
            rootCommand.Add(cmd);
        }

        // 10. save-baseline
        {
            var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
            var outputOpt = new Option<string?>("--output", "-o") { Description = "Destination baseline .csconfig file path (defaults to the workspace board baseline)." };
            var userConfigOpt = new Option<string?>("--user-config") { Description = "Optional .csconfig user selections file to include in the saved baseline." };
            var editsOpt = new Option<string?>("--edits") { Description = "Optional JSON file of symbol overrides." };

            var cmd = new Command("save-baseline", "Export the current configuration as a minimal deterministic native-JSON .csconfig baseline.")
            {
                workspaceOpt, outputOpt, userConfigOpt, editsOpt
            };
            cmd.SetAction(RunSafely(parseResult =>
            {
                var host = RequireHost(parseResult);
                var session = host.Workspace.Open(parseResult.GetValue(workspaceOpt)!);
                string target = parseResult.GetValue(outputOpt)
                    ?? session.BaselineFile
                    ?? throw new ArgumentException("Specify --output for a workspace without a default baseline path.");
                string? loadFile = parseResult.GetValue(userConfigOpt);
                string? edits = parseResult.GetValue(editsOpt);
                ConvertedConfig.ValidateUserFilePath(target);
                var config = session.LoadModel(out var warnings, loadFile, loadDefaultUserFile: loadFile == null);
                foreach (string warning in warnings)
                    Console.Error.WriteLine("Warning: " + warning);
                if (edits != null)
                {
                    if (Path.GetFullPath(edits).Equals(Path.GetFullPath(target),
                        OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
                        throw new ArgumentException("Choose separate paths for edits and the saved baseline.");
                    config.SetValues(ConvertedConfig.ReadSelections(edits));
                }
                session.SaveBaseline(config, target);
                Console.WriteLine(Path.GetFullPath(target));
            }));
            rootCommand.Add(cmd);
        }

        return rootCommand.Parse(args).Invoke();
    }

    private static ConvertedConfig LoadAuthoringExample()
    {
        using var stream = typeof(Program).Assembly.GetManifestResourceStream("CSConfig.AuthoringExample.cs")
            ?? throw new InvalidOperationException("Embedded authoring example resource is missing.");
        using var reader = new StreamReader(stream, Encoding.UTF8);
        string sourceText = reader.ReadToEnd();
        string hash = Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(sourceText)))[..12];
        string exampleDir = Path.Combine(CSConfigCache.Root, "examples", "sum-" + hash);
        string examplePath = Path.Combine(exampleDir, "CSConfig.cs");
        ArtifactStaging.PublishDirectory(exampleDir, staging =>
            File.WriteAllText(Path.Combine(staging, "CSConfig.cs"), sourceText, new UTF8Encoding(false)));
        var module = SidecarCompiler.CompileSingleFile(examplePath, "examples/Sum/CSConfig.cs");
        return ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = module.Source,
            PrecompiledModules = [module]
        });
    }

    private static void TryDeleteFile(string path)
    {
        if (File.Exists(path))
            File.Delete(path);
    }

    private static Func<ParseResult, int> RunSafely(Action<ParseResult> action) => parseResult =>
    {
        try
        {
            action(parseResult);
            return 0;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error.Message);
            return 1;
        }
    };
}
