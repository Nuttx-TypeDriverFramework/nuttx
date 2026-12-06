#:project ../Config/CSConfig.Config.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
using CSConfig.Config;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.Runtime;
using System.Text.Json;
using System.Text.Json.Nodes;

var host = new NuttXHostAdapter();
var symbolFormat = host.ConfigExporter.SymbolFormat;

var tempDir = Directory.CreateTempSubdirectory("csconfig-usercfg-");
string output = tempDir.FullName;
try
{
var old = Version(1);
old.SetValues(new Dictionary<string,string> { ["MOVED"] = "11", ["REMOVED"] = "y", ["SLOW"] = "y",
    ["NEW_TYPE"] = "5", ["GATED"] = "y", ["KEEP"] = "13" });
string saved = Path.Combine(output, "v1.csconfig");
old.SaveUserConfig(saved);
string diagPath = Path.Combine(output, ConvertedConfig.DiagnosticSnapshotFileName);
old.SaveDiagnosticSnapshot(diagPath);
host.ConfigExporter.Export(old, new ConfigExportOptions(Path.Combine(output, "v1.h")));
var original = File.ReadAllBytes(saved);
string savedText = File.ReadAllText(saved);
Check(!savedText.Contains("\r\n", StringComparison.Ordinal), "pure LF line endings");
Check(!savedText.Contains("\\u002B", StringComparison.Ordinal), "zero \\u002B escaping noise");
var productNode = JsonNode.Parse(original)!.AsObject();
Check((string?)productNode["kind"] == "product", "pure product kind");
Check(!productNode.ContainsKey("formatVersion") && !productNode.ContainsKey("profile") &&
      !productNode.ContainsKey("snapshot") && !productNode.ContainsKey("choices"),
      "product.csconfig omits formatVersion, profile, snapshot, and redundant choices");
var topValues = productNode["values"]!.AsObject();
Check(topValues.Count == 6 &&
      topValues["CONFIG_MOVED"]!.GetValue<int>() == 11 &&
      topValues["CONFIG_KEEP"]!.GetValue<int>() == 13 &&
      topValues["CONFIG_NEW_TYPE"]!.GetValue<int>() == 5 &&
      topValues["CONFIG_REMOVED"]!.GetValue<bool>() == true &&
      topValues["CONFIG_SLOW"]!.GetValue<bool>() == true &&
      topValues["CONFIG_GATED"]!.GetValue<bool>() == true,
      "six explicit user values encoded as native JSON bool/int");

var diagDoc = JsonNode.Parse(File.ReadAllText(diagPath))!.AsObject();
var rows = diagDoc["symbols"]!.AsObject();
Check(rows.Count(row => row.Value!["userValue"] != null) == 6, "diagnostic snapshot marks six explicit selections");
Check((string?)rows["CONFIG_TOTAL"]!["effectiveValue"] == "24" && (string?)rows["CONFIG_TOTAL"]!["origin"] == "computed" &&
      (string?)rows["CONFIG_FAST"]!["effectiveValue"] == "n", "diagnostic snapshot includes computation and unselected member");
Check(rows.Select(row => row.Key).SequenceEqual(rows.Select(row => row.Key).Order(StringComparer.Ordinal)), "stable symbol order");

string edited = Path.Combine(output, "edited.csconfig");
topValues["CONFIG_MOVED"] = 17;
File.WriteAllText(edited, productNode.ToJsonString());
var manual = Version(1);
var recomputed = manual.LoadUserConfig(edited);
Check(recomputed.Count == 0, "valid user edit reloads with zero warnings");
Check(manual.Find("MOVED").Value == "17" && manual.Find("TOTAL").Value == "30", "user input is authoritative");

File.WriteAllText(edited, productNode.ToJsonString()[..^1]);
try { manual.LoadUserConfig(edited); throw new Exception("Accepted truncated product file"); }
catch (InvalidDataException) { }
Check(manual.Find("MOVED").Value == "17", "truncated product file leaves model intact");

File.WriteAllText(edited, File.ReadAllText(saved).Replace("\"kind\": \"product\"", "\"kind\": \"product\", \"kind\": \"product\""));
try { ConvertedConfig.ReadProductFile(edited, symbolFormat); throw new Exception("Accepted duplicate JSON field"); }
catch (InvalidDataException) { }

File.WriteAllText(edited, "# CSConfig 2\n# settings 1\nCONFIG_BASE_DEFCONFIG=\"old\"\n");
try { manual.LoadUserConfig(edited); throw new Exception("Accepted the intermediate text format"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }

File.WriteAllText(edited, """{"formatVersion":4,"symbols":{"CONFIG_BASE_DEFCONFIG":{"type":"string","effectiveValue":"old","origin":"identity"}}}""");
try { manual.LoadUserConfig(edited); throw new Exception("Accepted legacy v4 archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }

File.WriteAllText(edited, """{"formatVersion":5,"kind":"product","profile":"v1","values":{"CONFIG_MOVED":"7"},"snapshot":{}}""");
try { manual.LoadUserConfig(edited); throw new Exception("Accepted legacy v5 archive with formatVersion/profile/snapshot"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }

File.WriteAllText(edited, """{"kind":"baseline","values":{"CONFIG_MOVED":7}}""");
try { manual.LoadUserConfig(edited); throw new Exception("Accepted baseline archive as product user config"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }

var next = Version(2);
var warnings = next.LoadUserConfig(saved);
string header = Path.Combine(output,"v2.h");
string nativeConfig = Path.Combine(output, ".config");
host.ConfigExporter.Export(next, new ConfigExportOptions(header, nativeConfig));
var assignments = File.ReadAllLines(nativeConfig);
Check(assignments.Contains("CONFIG_MOVED=11") && assignments.Contains("CONFIG_FAST=y") &&
    assignments.Count(line => line.StartsWith("CONFIG_BASE_DEFCONFIG=")) == 1,
    "native CMake input contains resolved values and a single board identity");
Check(next.Find("MOVED").Value == "11" && next.Find("KEEP").Value == "13", "moving the menu preserves independent values");
Check(next.Find("FAST").Value == "y" && next.Find("NEW_TYPE").Value == "v2", "choice fallback and changed type");
Check(warnings.Any(w => w.Contains("SLOW")) &&
      warnings.Any(w => w.Contains("REMOVED")) &&
      warnings.Any(w => w.Contains("NEW_TYPE") && w.Contains("int") && w.Contains("string")) &&
      warnings.Any(w => w.Contains("GATED")),
      "per-setting migration diagnostics (including ValueKind NEW_TYPE detection): " + string.Join("; ", warnings));
Check(File.ReadAllBytes(saved).SequenceEqual(original), "load modified old file");
Check(File.ReadAllText(header).Contains("#define CONFIG_TOTAL 24"), "export uses recalculated value");

string v2Saved = Path.Combine(output, "v2.csconfig");
next.SaveUserConfig(v2Saved);
string v2Diag = Path.Combine(output, "v2-snapshot.json");
next.SaveDiagnosticSnapshot(v2Diag);
var exportRows = JsonNode.Parse(File.ReadAllText(v2Diag))!["symbols"]!.AsObject();
foreach (var (name, row) in exportRows.Where(pair => pair.Value!["emitted"]!.GetValue<bool>()))
{
    var value = (string)row!["effectiveValue"]!;
    string assignment = (string?)row["type"] == "string" ? $"{name}=\"{value}\"" :
        value == "n" ? $"# {name} is not set" : name + "=" + value;
    Check(assignments.Contains(assignment), "NuttX config matches diagnostic snapshot JSON for " + name);
}
var restored = Version(2);
restored.LoadUserConfig(v2Saved);
Check(restored.Find("TOTAL").Value == "24", "v2 save/reload");

var empty = Version(3);
empty.SetValues(new Dictionary<string,string> { ["MOVED"] = "19" });
string emptyChoiceFile = Path.Combine(output, "empty-choice.csconfig");
File.WriteAllText(emptyChoiceFile, """{"kind":"product","values":{"CONFIG_MOVED":11},"choices":{"DRIVER_MODE":"CONFIG_SLOW"}}""");
try { empty.LoadUserConfig(emptyChoiceFile); throw new Exception("Expected no legal choice member"); }
catch (InvalidDataException ex) when (ex.Message.Contains("no available member")) { }
Check(empty.Find("MOVED").Value == "19" && File.ReadAllBytes(saved).SequenceEqual(original), "failed load rolls back");

string legacy = Path.Combine(output,"legacy.json");
File.WriteAllBytes(legacy,original);
try { restored.LoadUserConfig(legacy); throw new Exception("Accepted .json user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains(".csconfig")) { }
try { restored.SaveUserConfig(legacy); throw new Exception("Overwrote .json user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains(".csconfig")) { }

string flat = Path.Combine(output,"flat.csconfig");
File.WriteAllText(flat,"""{"CONFIG_MOVED":7}""");
try { restored.LoadUserConfig(flat); throw new Exception("Accepted flat user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }
File.WriteAllText(flat, """{"formatVersion":1,"selections":{}}""");
try { restored.LoadUserConfig(flat); throw new Exception("Accepted v1 sparse .csconfig"); }
catch (InvalidDataException ex) when (ex.Message.Contains("product")) { }
Check(File.ReadAllBytes(legacy).SequenceEqual(original) && restored.Find("MOVED").Value == "11", "invalid archives preserve state");

// Project identity (zero definitionId, 100% isomorphic to csconfig-project.json)
productNode["project"] = JsonNode.Parse("""
    {"kernel":{"id":"kernel","version":"1.0.0"},"apps":{"id":"apps","version":"2.0.0"},
     "packages":{"board-pack":"3.0.0"},"board":{"id":"board-pack.demo","profile":"base"}}
    """);
File.WriteAllText(edited, productNode.ToJsonString());
Check(ConvertedConfig.ReadProductFile(edited, symbolFormat).Project!.Packages!["board-pack"] == "3.0.0",
    "reads the exact compact project identity without definitionId");
productNode["project"]!["definitionId"] = "forbidden";
File.WriteAllText(edited, productNode.ToJsonString());
try { ConvertedConfig.ReadProductFile(edited, symbolFormat); throw new Exception("Accepted forbidden definitionId in product.csconfig"); }
catch (InvalidDataException) { }
productNode["project"]!.AsObject().Remove("definitionId");
productNode["project"]!["packages"]!["kernel"] = "4.0.0";
File.WriteAllText(edited, productNode.ToJsonString());
try { ConvertedConfig.ReadProductFile(edited, symbolFormat); throw new Exception("Accepted duplicate kernel package id"); }
catch (InvalidDataException ex) when (ex.Message.Contains("exactly one version")) { }

CheckRepeatedMounts(output, symbolFormat);
CheckObjectMenu(output);
CheckMaskedRequests(output, symbolFormat);
CheckPureBaselineLifecycle(output, symbolFormat);
File.WriteAllLines(Path.Combine(output,"warnings.txt"), warnings);
Console.WriteLine("User configuration round-trip, pure native-JSON baseline lifecycle, and cross-version migration passed: " + output);
}
finally
{
    tempDir.Delete(recursive: true);
}

ConvertedConfig Version(int v) => ConvertedConfig.Load(new SidecarLoadOptions
{
    EntrySource = $"v{v}/CSConfig.cs",
    PrecompiledModules = [new ConfigModule($"v{v}/CSConfig.cs", m =>
    {
        Config<int>? moved = null;
        if (v == 1)
        {
            m.Menu("Menu deleted in v2", menu =>
            {
                moved = menu.Config("MOVED","Moved",1);
                menu.Config("REMOVED","Removed",false);
            });
            m.Config("NEW_TYPE","Changes type",1);
            m.Config("GATED","Changed dependency",true);
        }
        else
        {
            moved = m.Config("MOVED","Moved",1);
            m.Config("NEW_TYPE","Changes type","v2");
            // This file-based test builds the menu directly, bypassing the sidecar compiler.
            AuthorBranches.If(m, () => false, () => m.Config("GATED","Changed dependency",false));
        }
        var keep = m.Config("KEEP","Keep",2);
        m.Computed("TOTAL","Total",() => moved!.Value + keep.Value);
        m.Choice<bool>("DRIVER_MODE", choice =>
        {
            choice.Prompt("Driver");
            if (v == 1) choice.Member("SLOW","Slow");
            if (v != 3) choice.DefaultMember(choice.Member("FAST","Fast"));
        });
    })],
    SymbolFormat = symbolFormat
});

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}

static void CheckRepeatedMounts(string output, ISymbolFormat symbolFormat)
{
    static void Device(IMenu menu) => menu.Choice<FlashMode>("DEVICE_MODE", c =>
    {
        c.Prompt("Flash mode");
        c.Option(FlashMode.A, "FLASH_A", "A");
        c.Option(FlashMode.B, "FLASH_B", "B");
    });
    static void OtherDevice(IMenu menu) => Device(menu);
    ConvertedConfig Model(bool distinct) => ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = "root/CSConfig.cs",
        PrecompiledModules = [new ConfigModule("root/CSConfig.cs", menu =>
        {
            var second = menu.Config("SECOND_MOUNT", "Use second mount", false);
            AuthorBranches.If(menu, () => second.Value, () => menu.Include(distinct ? OtherDevice : Device), () => menu.Include(Device));
        })],
        Mounts = new Dictionary<ConfigMount,ConfigModule>
        {
            [ConfigMount.Architecture] = new("device/CSConfig.cs", Device),
            [ConfigMount.Board] = new("other/CSConfig.cs", OtherDevice)
        },
        SymbolFormat = symbolFormat
    });

    var first = Model(false);
    first.SetValues(new Dictionary<string,string> { ["SECOND_MOUNT"] = "y", ["FLASH_B"] = "y" });
    string saved = Path.Combine(output, "repeated-mount.csconfig");
    first.Session.Save(saved);
    var savedJson = JsonNode.Parse(File.ReadAllText(saved))!.AsObject();
    Check(!savedJson.ContainsKey("choices") && savedJson["values"]!["CONFIG_FLASH_B"]!.GetValue<bool>() == true,
        "same logical repeated mount writes CONFIG_FLASH_B: true directly in values without choices");
    var second = Model(false);
    var warnings = second.LoadUserConfig(saved);
    Check(warnings.Count == 0 && second.Find("SECOND_MOUNT").Value == "y" && second.Find("FLASH_B").Value == "y",
        "restoring the gate and selected option uses the newly visible mount");

    // Distinct source files owning the same symbol require disambiguation:
    // loading bare values["CONFIG_FLASH_B"] = true must fail as ambiguous.
    try { Model(true).LoadUserConfig(saved); throw new Exception("Expected ambiguous choices from distinct source files"); }
    catch (InvalidDataException ex) when (ex.Message.Contains("multiple choices")) { }

    // Saving from distinct sources emits minimal clean disambiguated "choices" (no CLR name, no members).
    var distinctModel = Model(true);
    distinctModel.SetValues(new Dictionary<string, string> { ["SECOND_MOUNT"] = "y", ["FLASH_B"] = "y" });
    string distinctSaved = Path.Combine(output, "distinct-disambiguated.csconfig");
    distinctModel.SaveUserConfig(distinctSaved);
    string distinctText = File.ReadAllText(distinctSaved);
    Check(!distinctText.Contains("members", StringComparison.Ordinal) && !distinctText.Contains("\\u002B", StringComparison.Ordinal),
        "disambiguated choices never emit members or CLR escape noise");
    var distinctDoc = JsonNode.Parse(distinctText)!.AsObject();
    Check(distinctDoc["choices"]!.AsObject().Count == 1, "genuine multi-group symbol emits minimal choices entry");
    var reloadedDistinct = Model(true);
    var distinctWarnings = reloadedDistinct.LoadUserConfig(distinctSaved);
    Check(distinctWarnings.Count == 0 && reloadedDistinct.Find("SECOND_MOUNT").Value == "y" && reloadedDistinct.Find("FLASH_B").Value == "y",
        "disambiguated choice reloads cleanly");
}

static void CheckMaskedRequests(string output, ISymbolFormat symbolFormat)
{
    ConvertedConfig Model() => ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = "forced/CSConfig.cs",
        PrecompiledModules = [new ConfigModule("forced/CSConfig.cs", menu =>
        {
            var first = menu.Config("FIRST", "First source", false);
            var second = menu.Config("SECOND", "Second source", false);
            var feature = menu.Config("TARGET", "Target", true);
            AuthorBranches.Run(menu, () => { if (first.Value) feature.Value = true; });
            AuthorBranches.Run(menu, () => { if (second.Value) feature.Value = true; });
        })],
        SymbolFormat = symbolFormat
    });
    var model = Model();
    model.SetValue(model.Find("TARGET"), "n");
    model.SetValues(new Dictionary<string,string> { ["FIRST"] = "y", ["SECOND"] = "y" });
    string path = Path.Combine(output, "forced.csconfig");
    string snapPath = Path.Combine(output, "forced-snapshot.json");
    model.SaveUserConfig(path);
    model.SaveDiagnosticSnapshot(snapPath);
    var productDoc = JsonNode.Parse(File.ReadAllText(path))!.AsObject();
    Check(!productDoc.ContainsKey("snapshot") &&
          productDoc["values"]!["CONFIG_TARGET"]!.GetValue<bool>() == false &&
          productDoc["values"]!["CONFIG_FIRST"]!.GetValue<bool>() == true &&
          productDoc["values"]!["CONFIG_SECOND"]!.GetValue<bool>() == true,
        "pure product.csconfig stores explicit masked false without embedded snapshot");

    var forcedSnap = JsonNode.Parse(File.ReadAllText(snapPath))!;
    var target = forcedSnap["symbols"]!["CONFIG_TARGET"]!;
    Check((string?)target["effectiveValue"] == "y" && (string?)target["userValue"] == "n" && (string?)target["origin"] == "rule",
        "diagnostic snapshot separates forced value and explicit request");
    var keys = target["reasons"]!.AsArray().SelectMany(reason => reason!["inputs"]!.AsArray()).Select(key => (string?)key).ToHashSet();
    Check(keys.SetEquals(["CONFIG_FIRST","CONFIG_SECOND"]), "records both actual rule inputs");

    // Reload pure product.csconfig WITHOUT any snapshot — masked Origin == "rule" request is preserved!
    model = Model();
    var warnings = model.LoadUserConfig(path);
    Check(warnings.Count == 0, string.Join(", ", warnings));
    model.SetValue(model.Find("FIRST"), "n");
    Check(model.Find("TARGET").Value == "y", "second source remains active");
    model.SaveDiagnosticSnapshot(snapPath);
    var remaining = JsonNode.Parse(File.ReadAllText(snapPath))!["symbols"]!["CONFIG_TARGET"]!["reasons"]!.AsArray();
    Check(remaining.Count == 1 && (string?)remaining[0]!["inputs"]![0] == "CONFIG_SECOND", "rule sources are recalculated");
    model.SetValue(model.Find("SECOND"), "n");
    Check(model.Find("TARGET").Value == "n", "withdrawing both sources restores original user request");
}

static void CheckObjectMenu(string output)
{
    var root = new HardwareMenu();
    var model = ConvertedConfig.FromMenu("hardware/CSConfig.cs", root);
    var bus = root.Bus;
    Check(!bus.Mode.IsVisible && !bus.Mode.IsActive, "initial object flags");
    bus.Enabled.Value = true;
    Check(bus.Mode.IsVisible && bus.Mode.IsActive && bus.Mode.Value == FlashMode.A, "event enables choice");
    bus.Mode.Value = FlashMode.B;
    bus.Enabled.Value = false;
    string path = Path.Combine(output,"object-menu.csconfig");
    model.SaveUserConfig(path);
    var reopened = new HardwareMenu();
    model = ConvertedConfig.FromMenu("hardware/CSConfig.cs", reopened);
    Check(model.LoadUserConfig(path).Count == 0 && !reopened.Bus.Mode.IsActive, "restore dormant object choice");
    reopened.Bus.Enabled.Value = true;
    Check(reopened.Bus.Mode.Value == FlashMode.B && !bus.Enabled.Value, "per-session typed object selection");
    object? sender = null;
    reopened.Bus.Changed += (source, _) => sender = source;
    reopened.Bus.IsReadOnly = true;
    Check(sender == reopened.Bus && reopened.Bus.Mode.IsReadOnly && reopened.Bus.Enabled.IsReadOnly,
        "object menu supplies event sender and locks its children");
}

static void CheckPureBaselineLifecycle(string output, ISymbolFormat symbolFormat)
{
    var facts = new TestHardwareFacts
    {
        Identity = "demo-board",
        Fingerprint = "fp-demo",
        SourceLabel = "board.cs",
        Symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
        {
            ["ARCH_ARM"] = new("ARCH_ARM", ConfigValueType.Bool, "y", "board.cs:Chip"),
            ["HW_FREQ"] = new("HW_FREQ", ConfigValueType.Int, "480000", "board.cs:Clock"),
            ["UNUSED_DRV"] = new("UNUSED_DRV", ConfigValueType.Bool, "n", "board.cs:not-used")
        },
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["REQ_DRV"] = new("REQ_DRV", true, true, ["board.cs:Devices[0]"])
        }
    };

    var module = new ConfigModule("baseline-test/CSConfig.cs", menu =>
    {
        menu.Choice<CpuChoice>("CPU_ARCH", c =>
        {
            c.Prompt("CPU Architecture");
            c.Option(CpuChoice.Arm, "ARCH_ARM", "ARM");
            c.Option(CpuChoice.Riscv, "ARCH_RISCV", "RISC-V");
        });
        menu.Choice<OptChoice>(c =>
        {
            c.Prompt("Optimization Level");
            c.Default(OptChoice.None);
            c.Option(OptChoice.None, "OPT_NONE", "No optimization");
            c.Option(OptChoice.Full, "OPT_FULL", "Full optimization");
        });
        menu.Config("HW_FREQ", "CPU Frequency", 100000);
        menu.Config<bool>("UNUSED_DRV");
        var req = menu.Config<bool>("REQ_DRV");
        AuthorBranches.Run(menu, () => req.Value = true);
        menu.Config("HOST_WINDOWS", "Windows host", false);
        var feat = menu.Config("ENABLE_FEAT", "Enable feature", false);
        AuthorBranches.If(menu, () => feat.Value, () =>
        {
            menu.Config("NEWLY_VISIBLE_DEFAULT", "Newly visible default", 64);
            menu.Config("ENTRY_NAME", "Entry name", "default_entry");
            menu.Config("STACK_SIZE", "Stack size", 1024);
            menu.Config("BASE_ADDR", "Base address", new Hex(0x08000000));
        });
        var derived = menu.Config("DERIVED_FLAG", "Derived", false);
        AuthorBranches.Run(menu, () => { if (feat.Value) derived.Value = true; });
        menu.Config("KEEP_DEFAULT", "Keep default", 10);
    });

    ConvertedConfig Build(
        IReadOnlyDictionary<string, JsonElement>? values = null,
        IReadOnlyDictionary<string, string>? choices = null,
        IHardwareFacts? hw = null,
        bool enforceLocks = true) =>
        ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = module.Source,
            PrecompiledModules = [module],
            BaselineJsonValues = values,
            BaselineChoices = choices,
            BaselineValuesAreDecoded = values != null || choices != null,
            EnforceHardwareLocksOnBaseline = enforceLocks,
            ProfileIdentity = "demo-board/nsh",
            HardwareFacts = hw ?? facts,
            SymbolFormat = symbolFormat
        });

    var live = Build();
    live.SetValues(new Dictionary<string, string>
    {
        ["HOST_WINDOWS"] = "y",
        ["ENABLE_FEAT"] = "y",
        ["ENTRY_NAME"] = "nsh \"main\"",
        ["STACK_SIZE"] = "4096",
        ["BASE_ADDR"] = "0x080e0000",
        ["OPT_FULL"] = "y"
    });
    string baselinePath = Path.Combine(output, "demo.csconfig");
    var excluded = new HashSet<string>(StringComparer.Ordinal) { "HOST_WINDOWS" };
    live.SaveBaseline(baselinePath, (v, c) => Build(v, c), excluded);

    string rawBaseline = File.ReadAllText(baselinePath);
    Check(!rawBaseline.Contains("\r\n", StringComparison.Ordinal), "baseline uses pure LF");
    Check(!rawBaseline.Contains("formatVersion", StringComparison.Ordinal) &&
          !rawBaseline.Contains("\"profile\"", StringComparison.Ordinal) &&
          !rawBaseline.Contains("\"choices\"", StringComparison.Ordinal) &&
          !rawBaseline.Contains("\\u002B", StringComparison.Ordinal) &&
          !rawBaseline.Contains("OptChoice", StringComparison.Ordinal),
        "baseline omits formatVersion, profile, choices, CLR reflection names, and \\u002B");

    var savedBaseline = ConvertedConfig.ReadBaselineFile(baselinePath, symbolFormat);
    Check(savedBaseline.Kind == "baseline" && savedBaseline.Choices == null, "pure baseline metadata");
    Check(savedBaseline.Values.Count == 5 &&
          savedBaseline.Values["CONFIG_ENABLE_FEAT"].ValueKind == JsonValueKind.True &&
          savedBaseline.Values["CONFIG_OPT_FULL"].ValueKind == JsonValueKind.True &&
          savedBaseline.Values["CONFIG_STACK_SIZE"].ValueKind == JsonValueKind.Number &&
          savedBaseline.Values["CONFIG_STACK_SIZE"].GetInt32() == 4096 &&
          savedBaseline.Values["CONFIG_BASE_ADDR"].GetString() == "0x080e0000" &&
          savedBaseline.Values["CONFIG_ENTRY_NAME"].GetString() == "nsh \"main\"",
        "minimal diff uses native JSON types and excludes HostOs, hardware-locked, derived, and newly-visible defaults");

    // Reject legacy Kconfig string literals ("y" for bool, "4096" for int) in baseline!
    static JsonElement El(string json) { using var d = JsonDocument.Parse(json); return d.RootElement.Clone(); }
    try
    {
        _ = Build(new Dictionary<string, JsonElement> { ["ENABLE_FEAT"] = El("\"y\"") });
        throw new Exception("Accepted legacy string \"y\" for bool in baseline");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("expects bool")) { }

    try
    {
        _ = Build(new Dictionary<string, JsonElement> { ["ENABLE_FEAT"] = El("true"), ["STACK_SIZE"] = El("\"4096\"") });
        throw new Exception("Accepted legacy string \"4096\" for int in baseline");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("expects int")) { }

    // String quoting normalization: loading unquoted JSON string reproduces quoted Settings() with zero diff
    var reloaded = Build(
        savedBaseline.Values.ToDictionary(kv => symbolFormat.StripPrefix(kv.Key), kv => kv.Value, StringComparer.Ordinal),
        savedBaseline.Choices);
    Check(reloaded.Find("ENTRY_NAME").Value == "nsh \"main\"" &&
          reloaded.Find("NEWLY_VISIBLE_DEFAULT").Value == "64" &&
          reloaded.Find("OPT_FULL").Value == "y" &&
          reloaded.Find("STACK_SIZE").Value == "4096" &&
          reloaded.Find("BASE_ADDR").Value == "0x080e0000",
        "pure baseline restores bool/int/hex/string/choice and newly-visible default cleanly");
    Check(reloaded.EvaluateSettings()["ENTRY_NAME"] == "\"nsh \\\"main\\\"\"",
        "reloaded string setting is properly C-quoted");

    // Hardware-lock enforcement: all 3 classes must be rejected when HardwareFacts != null
    void ExpectBaselineLock(IReadOnlyDictionary<string, JsonElement>? badVals, IReadOnlyDictionary<string, string>? badChoices, string label)
    {
        try
        {
            _ = Build(badVals, badChoices);
            throw new Exception("Expected hardware-lock rejection for: " + label);
        }
        catch (InvalidDataException ex) when (ex.Message.Contains("hardware-locked", StringComparison.OrdinalIgnoreCase)) { }
    }

    ExpectBaselineLock(new Dictionary<string, JsonElement> { ["HW_FREQ"] = El("480000") }, null, "HardwareFacts.Symbols (int)");
    ExpectBaselineLock(new Dictionary<string, JsonElement> { ["UNUSED_DRV"] = El("false") }, null, "HardwareFacts.Symbols (promptless false)");
    ExpectBaselineLock(new Dictionary<string, JsonElement> { ["REQ_DRV"] = El("true") }, null, "HardwareFacts.Requirements");
    ExpectBaselineLock(new Dictionary<string, JsonElement> { ["ARCH_RISCV"] = El("true") }, null, "HardwareLockedChoiceCandidate sibling");
    ExpectBaselineLock(null, new Dictionary<string, string>
    {
        ["CPU_ARCH"] = "CONFIG_ARCH_ARM"
    }, "HardwareLockedChoiceCandidate choice group");

    // Reject product archive when reading baseline
    string prodPath = Path.Combine(output, "not-a-baseline.csconfig");
    reloaded.SaveUserConfig(prodPath);
    try
    {
        ConvertedConfig.ReadBaselineFile(prodPath, symbolFormat);
        throw new Exception("Accepted product archive as baseline");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("baseline")) { }
}

sealed class HardwareMenu() : Menu("Hardware")
{
    public BusMenu Bus { get; } = new();
}

sealed class BusMenu : Menu
{
    public Config<bool> Enabled { get; } = new("Enable bus",false);
    public Choice<FlashMode> Mode { get; } = new("Flash mode",FlashMode.A);
    public BusMenu() : base("Bus")
    {
        Update();
        Enabled.Changed += (_,_) => Update();
    }
    void Update() => Mode.IsVisible = Mode.IsActive = Enabled.Value;
}

enum FlashMode { A, B }
enum CpuChoice { Arm, Riscv }
enum OptChoice { None, Full }

sealed class TestHardwareFacts : IHardwareFacts
{
    public required string Identity { get; init; }
    public required string Fingerprint { get; init; }
    public required string SourceLabel { get; init; }
    public required IReadOnlyDictionary<string, HardwareSymbolFact> Symbols { get; init; }
    public required IReadOnlyDictionary<string, HardwareRequirementFact> Requirements { get; init; }
    public IReadOnlyList<string> SupersededChoicePrefixes { get; init; } = [];
    public HardwareViewSummary? ViewSummary => null;
    public bool ShouldIncludeModule(string logicalSource) => true;
    public IReadOnlyList<string> GetRequirementSources(string symbol) =>
        Requirements.TryGetValue(symbol, out var req) ? req.Sources : [];
}
