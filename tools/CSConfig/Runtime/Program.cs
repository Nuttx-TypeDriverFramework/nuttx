using System.CommandLine;
using System.Security.Cryptography;
using System.Text;
using CSConfig.Runtime;
using Nuttx.DeviceTree;

var rootCommand = new RootCommand("CSConfig unified NuttX software configuration and executable C# DeviceTree compiler.");

// 1. configure-workspace
{
    var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Workspace build directory to initialize.", Required = true };
    var sourceRootOpt = new Option<string>("--source-root") { Description = "Repository root containing nuttx/ and apps/.", Required = true };
    var boardOpt = new Option<string>("--board") { Description = "Board configuration identifier (e.g. <board>:<profile> or sim:nsh).", Required = true };
    var defconfigOpt = new Option<string?>("--defconfig") { Description = "Optional board defconfig file path." };
    var boardManifestOpt = new Option<string?>("--board-manifest") { Description = "Optional board module.json path." };
    var socManifestOpt = new Option<string?>("--soc-manifest") { Description = "Optional SoC module.json path." };
    var resetOpt = new Option<bool>("--reset-on-board-change") { Description = "Reset workspace artifacts if previously configured for a different board profile." };

    var cmd = new Command("configure-workspace", "Initialize a lightweight CSConfig workspace without generating build outputs.")
    {
        workspaceOpt, sourceRootOpt, boardOpt, defconfigOpt, boardManifestOpt, socManifestOpt, resetOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        var workspace = ConfigWorkspace.Configure(
            parseResult.GetValue(workspaceOpt)!,
            parseResult.GetValue(sourceRootOpt)!,
            parseResult.GetValue(boardOpt)!,
            parseResult.GetValue(defconfigOpt),
            parseResult.GetValue(boardManifestOpt),
            parseResult.GetValue(socManifestOpt),
            parseResult.GetValue(resetOpt));
        Console.WriteLine($"CSConfig {workspace.BoardConfig} in {workspace.WorkspaceDirectory}");
    }));
    rootCommand.Add(cmd);
}

// 2. configure-selected
{
    var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Workspace build directory to initialize.", Required = true };
    var inputsOpt = new Option<string>("--inputs") { Description = "Resolved csconfig-inputs.json path.", Required = true };

    var cmd = new Command("configure-selected", "Initialize a CSConfig workspace from locked registered packages.")
    {
        workspaceOpt, inputsOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        var selected = ConfigWorkspace.ConfigureSelected(
            parseResult.GetValue(workspaceOpt)!,
            parseResult.GetValue(inputsOpt)!);
        Console.WriteLine($"CSConfig {selected.BoardConfig} in {selected.WorkspaceDirectory}");
    }));
    rootCommand.Add(cmd);
}

// 3. export-devicetree
{
    var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
    var exportDtbOpt = new Option<bool>("--export-dtb") { Description = "Also emit binary board.dtb alongside BuiltIn C/Header outputs." };

    var cmd = new Command("export-devicetree", "Generate DeviceTree outputs (BuiltIn C/Headers or binary board.dtb) without touching config.h.")
    {
        workspaceOpt, exportDtbOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        string dtDir = parseResult.GetValue(workspaceOpt)!;
        bool forceDtb = parseResult.GetValue(exportDtbOpt);
        using var publication = ConfigWorkspace.LockPublication(dtDir);
        var workspace = ConfigWorkspace.Open(dtDir);
        bool registeredHardware = workspace.Project != null && workspace.HasBoardTree;
        bool externalDtb;
        bool exportDtb;
        try
        {
            var model = workspace.LoadModel(out var warnings);
            if (registeredHardware && warnings.Count != 0)
                throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
            foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
            var profile = model.HardwareProfile
                ?? throw new InvalidOperationException("DeviceTree export requires a board with a C# device tree (board.cs).");
            externalDtb = model.Find("BOOT_SOURCE_EXTERNAL").Value == "y";
            exportDtb = forceDtb || model.Find("EXPORT_DTB").Value == "y";
            profile.Hardware.WriteHardwareCmake(workspace.HardwareCmakeFile);
            PlatformArtifacts.Write(dtDir, profile.Hardware, externalDtb, exportDtb,
                model.Find("EXTERNAL_DTB_LOCATION").Value);
        }
        catch
        {
            File.Delete(workspace.HardwareCmakeFile);
            PlatformArtifacts.Invalidate(dtDir);
            throw;
        }
        string modeLabel = externalDtb ? "ExternalDtb (board.dtb)"
            : exportDtb ? "BuiltIn (C/Headers + board.dtb)"
            : "BuiltIn (C/Headers)";
        Console.WriteLine($"DeviceTree [{modeLabel}] -> {PlatformArtifacts.OutputDirectory(dtDir)}");
    }));
    rootCommand.Add(cmd);
}

// 4. export-header
{
    var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
    var userConfigOpt = new Option<string?>("--user-config") { Description = "Explicit .csconfig user selections file (requires registered project)." };

    var cmd = new Command("export-header", "Generate include/nuttx/config.h and .config without touching DeviceTree outputs.")
    {
        workspaceOpt, userConfigOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        string buildDirectory = parseResult.GetValue(workspaceOpt)!;
        string? explicitUser = parseResult.GetValue(userConfigOpt);
        var workspace = ConfigWorkspace.Open(buildDirectory);
        if (explicitUser != null) workspace.RequireRegisteredProject();
        using var publication = ConfigWorkspace.LockPublication(buildDirectory);
        bool registeredHardware = workspace.Project != null && workspace.HasBoardTree;
        try
        {
            var config = workspace.LoadModel(out var warnings, explicitUser);
            if (registeredHardware && warnings.Count != 0)
                throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
            foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
            config.ExportHeader(workspace.HeaderFile, Path.Combine(workspace.WorkspaceDirectory, ".config"));
        }
        catch when (registeredHardware)
        {
            File.Delete(workspace.HeaderFile);
            File.Delete(Path.Combine(buildDirectory, ".config"));
            throw;
        }
        Console.WriteLine(workspace.HeaderFile);
    }));
    rootCommand.Add(cmd);
}

// 5. sync-build
{
    var workspaceOpt = new Option<string>("--workspace", "-w") { Description = "Initialized CSConfig workspace directory.", Required = true };
    var stampOpt = new Option<string>("--stamp") { Description = "Stamp file updated via Write-If-Changed when synced firmware inputs change.", Required = true };
    var requireUserOpt = new Option<bool>("--require-user-file") { Description = "Require product.csconfig to exist in the workspace." };
    var requireBuiltinOpt = new Option<bool>("--require-builtin-dtb-support") { Description = "Enforce architecture BuiltIn DeviceTree delivery support before compiling firmware." };
    var boardManifestOpt = new Option<string?>("--board-manifest") { Description = "Optional firmware board module.json for relocated-package verification." };
    var socManifestOpt = new Option<string?>("--soc-manifest") { Description = "Optional firmware SoC module.json for relocated-package verification." };
    var profileOpt = new Option<string?>("--profile") { Description = "Optional firmware board profile name for relocated-package verification." };

    var cmd = new Command("sync-build", "Synchronize DeviceTree outputs and config.h via Write-If-Changed prior to firmware compilation.")
    {
        workspaceOpt, stampOpt, requireUserOpt, requireBuiltinOpt, boardManifestOpt, socManifestOpt, profileOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        string syncDir = parseResult.GetValue(workspaceOpt)!;
        string stampFile = parseResult.GetValue(stampOpt)!;
        bool requireUserFile = parseResult.GetValue(requireUserOpt);
        bool requireBuiltin = parseResult.GetValue(requireBuiltinOpt);
        string? relocBoard = parseResult.GetValue(boardManifestOpt);
        string? relocSoc = parseResult.GetValue(socManifestOpt);
        string? relocCfg = parseResult.GetValue(profileOpt);

        using var publication = ConfigWorkspace.LockPublication(syncDir);
        var workspace = ConfigWorkspace.Open(syncDir);
        if (requireUserFile && !File.Exists(workspace.UserFile))
            throw new InvalidOperationException($"Save the selected CSConfig configuration in {workspace.UserFile}");
        bool registeredHardware = workspace.Project != null && workspace.HasBoardTree;
        var model = workspace.LoadModel(out var warnings);
        if (registeredHardware && warnings.Count != 0)
            throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
        foreach (var warning in warnings) Console.Error.WriteLine("Warning: " + warning);
        var profile = model.HardwareProfile
            ?? throw new InvalidOperationException("Firmware artifact sync requires a board with a C# device tree (board.cs).");

        if (relocBoard != null || relocSoc != null || relocCfg != null)
        {
            if (string.IsNullOrWhiteSpace(relocBoard) || string.IsNullOrWhiteSpace(relocSoc) || string.IsNullOrWhiteSpace(relocCfg))
                throw new ArgumentException("Specify --board-manifest, --soc-manifest, and --profile together for relocated verification.");
            var relocated = BoardTreeLoader.Load(relocBoard, relocSoc, relocCfg);
            if (relocated.Fingerprint() != profile.Hardware.Fingerprint())
                throw new InvalidDataException("CSConfig hardware device tree differs from the relocated firmware packages.");
        }

        bool externalDtb = model.Find("BOOT_SOURCE_EXTERNAL").Value == "y";
        if (externalDtb && (requireBuiltin || (profile.Hardware.Architecture == "arm" && profile.Hardware.ArchFamily == "armv7-m")))
            throw new InvalidOperationException(
                "ExternalDtb firmware is deferred: the ARMv7-M reset vector uses r0 for MSP. Select BuiltIn for this H723 firmware.");

        bool exportDtb = model.Find("EXPORT_DTB").Value == "y";
        profile.Hardware.WriteHardwareCmake(workspace.HardwareCmakeFile);
        PlatformArtifacts.Write(syncDir, profile.Hardware, externalDtb, exportDtb,
            model.Find("EXTERNAL_DTB_LOCATION").Value);
        model.ExportHeader(workspace.HeaderFile, Path.Combine(workspace.WorkspaceDirectory, ".config"));

        string digest = ComputeFirmwareInputsDigest(workspace);
        ConvertedConfig.WriteIfChangedAtomically(stampFile, digest + "\n");
    }));
    rootCommand.Add(cmd);
}

// 6. decode-dtb
{
    var dtbArg = new Argument<string>("dtb-file") { Description = "Path to the binary Flattened Device Tree (.dtb) file." };
    var outputOpt = new Option<string?>("--output", "-o") { Description = "Optional output JSON file path (writes to stdout if omitted)." };

    var cmd = new Command("decode-dtb", "Decode a binary .dtb (0xd00dfeed) file into human-readable structured JSON.")
    {
        dtbArg, outputOpt
    };
    cmd.SetAction(RunSafely(parseResult =>
    {
        string dtbPath = Path.GetFullPath(parseResult.GetValue(dtbArg)!);
        if (!File.Exists(dtbPath))
            throw new FileNotFoundException($"DTB file not found: {dtbPath}", dtbPath);
        string json = FdtDecoder.DecodeToJson(File.ReadAllBytes(dtbPath));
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
        var workspace = ConfigWorkspace.Open(parseResult.GetValue(workspaceOpt)!);
        workspace.RequireRegisteredProject();
        string newFile = parseResult.GetValue(outputOpt)!;
        string? loadFile = parseResult.GetValue(userConfigOpt);
        string? edits = parseResult.GetValue(editsOpt);
        ConvertedConfig.ValidateUserFilePath(newFile);
        var config = workspace.LoadModel(out var warnings, loadFile, loadDefaultUserFile: false);
        if (warnings.Count != 0)
            throw new InvalidDataException(string.Join(Environment.NewLine, warnings));
        if (edits != null)
        {
            if (Path.GetFullPath(edits).Equals(Path.GetFullPath(newFile),
                OperatingSystem.IsWindows() ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal))
                throw new ArgumentException("Choose separate paths for edits and the saved configuration.");
            config.SetValues(ConvertedConfig.ReadSelections(edits));
        }
        workspace.SaveUserConfig(config, newFile);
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
        string file = parseResult.GetValue(userConfigOpt)!;
        string header = parseResult.GetValue(headerOpt)!;
        string? edits = parseResult.GetValue(editsOpt);
        string? saveFile = parseResult.GetValue(saveUserOpt);
        if (saveFile != null) ConvertedConfig.ValidateUserFilePath(saveFile);
        var pathComparison = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        bool Same(string first, string second) => pathComparison.Equals(Path.GetFullPath(first), Path.GetFullPath(second));
        if (new[] { file, edits, saveFile }.Any(input => input != null && Same(input, header)) ||
            (saveFile != null && edits != null && Same(saveFile, edits)))
            throw new ArgumentException("Choose separate paths for the header, edits and configuration.");
        var workspace = ConfigWorkspace.OpenForUserFile(file);
        var config = workspace.LoadModel(out var warnings, file);
        foreach (string warning in warnings) Console.Error.WriteLine("Warning: " + warning);
        if (edits != null) config.SetValues(ConvertedConfig.ReadSelections(edits));
        config.ExportHeader(header);
        if (saveFile != null) workspace.SaveUserConfig(config, saveFile);
        Console.WriteLine(Path.GetFullPath(header));
    }));
    rootCommand.Add(cmd);
}

// 9. export-standalone
{
    var outputOpt = new Option<string>("--output", "-o") { Description = "Destination C header file path.", Required = true };
    var sourceOpt = new Option<string>("--source")
    {
        Description = "Catalog source: 'compiled', 'authoring-example', or path to repository root.",
        DefaultValueFactory = _ => "compiled"
    };
    var editsOpt = new Option<string?>("--edits") { Description = "Optional JSON file of symbol overrides." };
    var baselineOpt = new Option<string?>("--baseline") { Description = "Optional baseline .config or defconfig file." };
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
            throw new ArgumentException("This mode has no registered kernel/apps identity. Use 'open-user' or 'save-user --workspace' with a registered project.");
        }
        if (parseResult.GetValue(loadUserGuardOpt) is { } badLoad)
        {
            ConvertedConfig.ValidateUserFilePath(badLoad);
            throw new ArgumentException("This mode has no registered kernel/apps identity. Use 'open-user' or 'export-header --workspace' with a registered project.");
        }
        string output = Path.GetFullPath(parseResult.GetValue(outputOpt)!);
        string source = parseResult.GetValue(sourceOpt)!;
        string? edits = parseResult.GetValue(editsOpt);
        string? baseline = parseResult.GetValue(baselineOpt);
        var paths = OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;
        if ((edits != null && paths.Equals(Path.GetFullPath(edits), output)) ||
            (baseline != null && paths.Equals(Path.GetFullPath(baseline), output)))
            throw new ArgumentException("Choose different files for the exported header and its inputs.");
        var model = source == "authoring-example"
            ? ConvertedConfig.LoadAuthoringExample()
            : ConvertedConfig.Load(source == "compiled" ? null : source, baseline);
        if (edits != null)
            model.SetValues(ConvertedConfig.ReadSelections(edits));
        model.ExportHeader(output);
        Console.WriteLine($"{output} ({model.UnreachableSources.Count} unreachable C# sources)");
        foreach (string info in model.Diagnostics) Console.WriteLine(info);
    }));
    rootCommand.Add(cmd);
}

return rootCommand.Parse(args).Invoke();

static Func<ParseResult, int> RunSafely(Action<ParseResult> action) => parseResult =>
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

static string ComputeFirmwareInputsDigest(ConfigWorkspace workspace)
{
    using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
    void AppendFile(string label, string filePath)
    {
        hash.AppendData(Encoding.UTF8.GetBytes(label + "\0"));
        if (File.Exists(filePath))
        {
            byte[] bytes = File.ReadAllBytes(filePath);
            hash.AppendData(BitConverter.GetBytes(bytes.Length));
            hash.AppendData(bytes);
        }
        else
        {
            hash.AppendData(BitConverter.GetBytes(-1));
        }
    }
    AppendFile("hardware.cmake", workspace.HardwareCmakeFile);
    AppendFile("config.h", workspace.HeaderFile);
    AppendFile(".config", Path.Combine(workspace.WorkspaceDirectory, ".config"));
    string genDir = PlatformArtifacts.OutputDirectory(workspace.WorkspaceDirectory);
    if (Directory.Exists(genDir))
    {
        foreach (string f in Directory.GetFiles(genDir).OrderBy(Path.GetFileName, StringComparer.Ordinal))
            AppendFile("gen/" + Path.GetFileName(f), f);
    }
    return Convert.ToHexStringLower(hash.GetHashAndReset());
}
