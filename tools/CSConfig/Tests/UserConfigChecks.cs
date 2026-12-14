#:project ../Config/CSConfig.Config.csproj
#:project ../Hardware/CSConfig.Hardware.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
using System.Diagnostics;
using System.Reflection;
using System.Runtime.InteropServices;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hardware;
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
CheckOptionalHardwareRequirementNotLocked(symbolFormat);
CheckAuthoritativeHardwareRequirements(output, symbolFormat);
CheckRoslynSidecarDiscoveryAndParsing(output, symbolFormat);
CheckCacheLockFailFast(output);
CheckSidecarAbsentRootFastStatInvalidation(output, symbolFormat);
CheckSidecarMarkerFastStatInvalidation(output, symbolFormat);
CheckSidecarFastStatToctouGuard(output);
CheckWorkspaceDllExpectedSha256Enforcement(output);
CheckReadyToRunCachePathIsolationAndWarmFastStat(output);
CheckSidecarInspectorEnumChoiceContent(output);
CheckNumericVersionSorting();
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

static void CheckOptionalHardwareRequirementNotLocked(ISymbolFormat symbolFormat)
{
    var modelFacts = new HardwareFactsModel
    {
        Identity = "opt-req-board",
        Fingerprint = "fp-opt-req",
        SourceLabel = "board.cs",
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["REQ_DRV"] = new("REQ_DRV", DefaultValue: true, Required: true, Sources: ["board.cs:Devices[0]"]),
            ["OPT_REQ"] = new("OPT_REQ", DefaultValue: false, Required: false, Sources: ["board.cs:Advisory[0]"])
        }
    };

    Check(modelFacts.GetRequirementSources("REQ_DRV").SequenceEqual(["board.cs:Devices[0]"]),
        "HardwareFactsModel.GetRequirementSources must return sources when Required=true");
    Check(modelFacts.GetRequirementSources("OPT_REQ").Count == 0,
        "HardwareFactsModel.GetRequirementSources must return empty when Required=false");

    var module = new ConfigModule("opt-req-test/CSConfig.cs", menu =>
    {
        var req = menu.Config<bool>("REQ_DRV");
        AuthorBranches.Run(menu, () => req.Value = true);
        menu.Config("OPT_REQ", "Optional hardware feature", false);
    });

    ConvertedConfig Build(
        IHardwareFacts facts,
        IReadOnlyDictionary<string, JsonElement>? values = null,
        IReadOnlyDictionary<string, string>? choices = null) =>
        ConvertedConfig.Load(new SidecarLoadOptions
        {
            EntrySource = module.Source,
            PrecompiledModules = [module],
            BaselineJsonValues = values,
            BaselineChoices = choices,
            BaselineValuesAreDecoded = values != null || choices != null,
            EnforceHardwareLocksOnBaseline = true,
            ProfileIdentity = "opt-req-board/nsh",
            HardwareFacts = facts,
            SymbolFormat = symbolFormat
        });

    static bool IsLocked(ConvertedConfig cfg, string name)
    {
        var method = typeof(ConvertedConfig).GetMethod("IsHardwareLockedSymbol", BindingFlags.Instance | BindingFlags.NonPublic)!;
        object?[] invokeArgs = [name, null];
        return (bool)method.Invoke(cfg, invokeArgs)!;
    }

    static JsonElement El(string json) { using var d = JsonDocument.Parse(json); return d.RootElement.Clone(); }

    // 1. IsHardwareLockedSymbol: Required=false is unlocked, Required=true stays locked.
    var cfg = Build(modelFacts);
    Check(!IsLocked(cfg, "OPT_REQ") && cfg.Find("OPT_REQ").Editable,
        "HardwareRequirementFact(Required: false) must not lock symbol");
    Check(IsLocked(cfg, "REQ_DRV"),
        "HardwareRequirementFact(Required: true) must remain locked");

    // 2. ApplyBaseline accepts overrides for Required=false while rejecting Required=true.
    var withBaselineOverride = Build(modelFacts, new Dictionary<string, JsonElement> { ["OPT_REQ"] = El("true") });
    Check(withBaselineOverride.Find("OPT_REQ").Value == "y",
        "ApplyBaseline must accept override on Required=false requirement");

    try
    {
        _ = Build(modelFacts, new Dictionary<string, JsonElement> { ["REQ_DRV"] = El("true") });
        throw new Exception("Expected hardware-lock rejection for Required=true REQ_DRV");
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("hardware-locked", StringComparison.OrdinalIgnoreCase)) { }

    // 3. BuildBaseline preserves the unlocked Required=false symbol when edited away from default.
    cfg.SetValue(cfg.Find("OPT_REQ"), "y");
    var baselineFile = cfg.BuildBaseline((v, c) => Build(modelFacts, v, c));
    Check(baselineFile.Values.TryGetValue("CONFIG_OPT_REQ", out var optBaselineVal) &&
          optBaselineVal.ValueKind == JsonValueKind.True &&
          !baselineFile.Values.ContainsKey("CONFIG_REQ_DRV"),
        "BuildBaseline must preserve unlocked Required=false symbol and exclude Required=true symbol");

    // 4. BuildDiagnosticSnapshot does not force origin="rule" for Required=false
    //    (both via HardwareFactsModel and via a custom IHardwareFacts whose GetRequirementSources ignores Required).
    var snap = cfg.BuildDiagnosticSnapshot();
    var optRow = snap.Symbols["CONFIG_OPT_REQ"];
    var reqRow = snap.Symbols["CONFIG_REQ_DRV"];
    Check(optRow.Origin == "user" && optRow.EffectiveValue == "y" && optRow.Reasons == null,
        $"BuildDiagnosticSnapshot must not force origin='rule' for Required=false (got origin={optRow.Origin})");
    Check(reqRow.Origin == "rule" && reqRow.EffectiveValue == "y" &&
          reqRow.Reasons?.Any(r => r.Location == "board.cs:Devices[0]") == true,
        "BuildDiagnosticSnapshot must keep origin='rule' and source for Required=true");

    var defaultSnap = Build(modelFacts).BuildDiagnosticSnapshot();
    Check(defaultSnap.Symbols["CONFIG_OPT_REQ"].Origin == "default" &&
          defaultSnap.Symbols["CONFIG_OPT_REQ"].Reasons == null,
        "Default Required=false symbol must keep origin='default' with no forced rule reasons");

    var customFacts = new TestHardwareFacts
    {
        Identity = "opt-req-board",
        Fingerprint = "fp-opt-req",
        SourceLabel = "board.cs",
        Symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal),
        Requirements = modelFacts.Requirements
    };
    var customCfg = Build(customFacts);
    customCfg.SetValue(customCfg.Find("OPT_REQ"), "y");
    var customSnap = customCfg.BuildDiagnosticSnapshot();
    Check(customSnap.Symbols["CONFIG_OPT_REQ"].Origin == "user" &&
          customSnap.Symbols["CONFIG_OPT_REQ"].Reasons == null,
        "UserConfig.BuildDiagnosticSnapshot must guard against Required=false even with custom IHardwareFacts");
}

static void CheckAuthoritativeHardwareRequirements(string output, ISymbolFormat symbolFormat)
{
    // 1. Standalone CSConfig.Config with IHardwareFacts.Requirements (NO NuttX synthetic AuthorBranches.Run module)
    //    enforces Required=true bool symbols (visible, promptless, and undeclared) to 'y' (origin='rule', read-only),
    //    while leaving Required=false unlocked at its default.
    var standaloneModule = new ConfigModule("standalone-hw-req/CSConfig.cs", menu =>
    {
        menu.Config("VIS_REQ", "Visible hardware requirement", false);
        menu.Config<bool>("PROMPTLESS_REQ");
        menu.Config("OPT_ADV", "Optional advisory requirement", false);
        menu.Config("USER_FLAG", "Normal user flag", false);
        menu.Config("INT_SYM", "Non-boolean symbol", 42);
        menu.Choice<OptChoice>("MODE_CHOICE", c =>
        {
            c.Prompt("Mode choice");
            c.Default(OptChoice.None);
            c.Option(OptChoice.None, "OPT_NONE", "None");
            c.Option(OptChoice.Full, "OPT_FULL", "Full");
        });
    });

    var standaloneFacts = new HardwareFactsModel
    {
        Identity = "standalone-board",
        Fingerprint = "fp-standalone",
        SourceLabel = "board.cs",
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["VIS_REQ"] = new("VIS_REQ", DefaultValue: true, Required: true, Sources: ["board.cs:dev0"]),
            ["PROMPTLESS_REQ"] = new("PROMPTLESS_REQ", DefaultValue: true, Required: true, Sources: ["board.cs:dev1"]),
            ["UNDECLARED_REQ"] = new("UNDECLARED_REQ", DefaultValue: true, Required: true, Sources: ["board.cs:dev2"]),
            ["OPT_ADV"] = new("OPT_ADV", DefaultValue: false, Required: false, Sources: ["board.cs:advisory"])
        }
    };

    ConvertedConfig LoadStandalone(IHardwareFacts facts) => ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = standaloneModule.Source,
        PrecompiledModules = [standaloneModule],
        HardwareFacts = facts,
        SymbolFormat = symbolFormat
    });

    var cfg = LoadStandalone(standaloneFacts);
    foreach (string reqSym in new[] { "VIS_REQ", "PROMPTLESS_REQ", "UNDECLARED_REQ" })
    {
        var node = cfg.Find(reqSym);
        Check(node.Value == "y" && !node.Editable,
            $"Standalone CSConfig.Config must enforce Required=true '{reqSym}' to 'y' and read-only without a synthetic module.");
    }
    var snap = cfg.BuildDiagnosticSnapshot();
    Check(snap.Symbols["CONFIG_VIS_REQ"].EffectiveValue == "y" && snap.Symbols["CONFIG_VIS_REQ"].Origin == "rule" &&
          snap.Symbols["CONFIG_PROMPTLESS_REQ"].EffectiveValue == "y" && snap.Symbols["CONFIG_PROMPTLESS_REQ"].Origin == "rule" &&
          snap.Symbols["CONFIG_UNDECLARED_REQ"].EffectiveValue == "y" && snap.Symbols["CONFIG_UNDECLARED_REQ"].Origin == "rule",
        "Standalone CSConfig.Config must record origin='rule' and effectiveValue='y' for Required=true requirements.");
    Check(cfg.Find("OPT_ADV").Value == "n" && cfg.Find("OPT_ADV").Editable,
        "Standalone CSConfig.Config must leave Required=false symbol at default and editable.");

    // 2. SetValues() must reject Required=true hardware requirements (both 'y' and 'n', even on visible symbols),
    //    matching SetValue(), and LoadUserConfig must warn and NOT persist hardware-locked entries.
    foreach (string attempted in new[] { "y", "n" })
    {
        try
        {
            cfg.SetValue(cfg.Find("VIS_REQ"), attempted);
            throw new Exception($"SetValue accepted Required=true VIS_REQ={attempted}");
        }
        catch (ArgumentException) { }

        try
        {
            cfg.SetValues(new Dictionary<string, string> { ["VIS_REQ"] = attempted });
            throw new Exception($"SetValues accepted Required=true VIS_REQ={attempted}");
        }
        catch (ArgumentException ex) when (ex.Message.Contains("VIS_REQ", StringComparison.Ordinal)) { }
    }

    string lockedUserCfg = Path.Combine(output, "hw-req-user.csconfig");
    File.WriteAllText(lockedUserCfg, """{"kind":"product","values":{"CONFIG_VIS_REQ":true,"CONFIG_USER_FLAG":true}}""");
    var reloadModel = LoadStandalone(standaloneFacts);
    var reloadWarnings = reloadModel.LoadUserConfig(lockedUserCfg);
    Check(reloadWarnings.Any(w => w.Contains("CONFIG_VIS_REQ", StringComparison.Ordinal)),
        "LoadUserConfig must warn on hardware-locked Required=true symbol instead of silently accepting it.");
    Check(reloadModel.Find("USER_FLAG").Value == "y",
        "LoadUserConfig must still apply valid sibling user selections.");
    string resavedPath = Path.Combine(output, "hw-req-resaved.csconfig");
    reloadModel.SaveUserConfig(resavedPath);
    var resavedValues = JsonNode.Parse(File.ReadAllText(resavedPath))!["values"]!.AsObject();
    Check(!resavedValues.ContainsKey("CONFIG_VIS_REQ") && resavedValues["CONFIG_USER_FLAG"]!.GetValue<bool>(),
        "SaveUserConfig must not persist rejected hardware-locked requirement entries.");

    // 3. ValidateHardwareRequirements must throw when a Required=true symbol does not evaluate to 'y':
    //    (a) conflicting HardwareFacts.Symbols["VIS_REQ"] = "n"
    var conflictingSymbolFacts = new HardwareFactsModel
    {
        Identity = "conflict-board",
        Fingerprint = "fp-conflict",
        SourceLabel = "board.cs",
        Symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
        {
            ["VIS_REQ"] = new("VIS_REQ", ConfigValueType.Bool, "n", "board.cs:conflict")
        },
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["VIS_REQ"] = new("VIS_REQ", DefaultValue: true, Required: true, Sources: ["board.cs:dev0"])
        }
    };
    try
    {
        _ = LoadStandalone(conflictingSymbolFacts);
        throw new Exception("Expected ValidateHardwareRequirements to reject conflicting Symbols[X]='n' + Requirements[X].Required=true.");
    }
    catch (ArgumentException ex) when (ex.Message.Contains("CONFIG_VIS_REQ", StringComparison.Ordinal)) { }

    //    (b) non-selected choice member required by hardware
    var unselectedChoiceFacts = new HardwareFactsModel
    {
        Identity = "choice-conflict-board",
        Fingerprint = "fp-choice-conflict",
        SourceLabel = "board.cs",
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["OPT_FULL"] = new("OPT_FULL", DefaultValue: true, Required: true, Sources: ["board.cs:dev0"])
        }
    };
    try
    {
        _ = LoadStandalone(unselectedChoiceFacts);
        throw new Exception("Expected ValidateHardwareRequirements to reject unselected choice member with Required=true.");
    }
    catch (ArgumentException ex) when (ex.Message.Contains("CONFIG_OPT_FULL", StringComparison.Ordinal)) { }

    //    (c) non-boolean symbol required by hardware
    var nonBoolFacts = new HardwareFactsModel
    {
        Identity = "nonbool-conflict-board",
        Fingerprint = "fp-nonbool-conflict",
        SourceLabel = "board.cs",
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["INT_SYM"] = new("INT_SYM", DefaultValue: true, Required: true, Sources: ["board.cs:dev0"])
        }
    };
    try
    {
        _ = LoadStandalone(nonBoolFacts);
        throw new Exception("Expected ValidateHardwareRequirements to reject non-boolean symbol with Required=true.");
    }
    catch (ArgumentException ex) when (ex.Message.Contains("CONFIG_INT_SYM", StringComparison.Ordinal)) { }

    // 4. [Macro P3] Undeclared symbol present in BOTH HardwareFacts.Symbols and HardwareFacts.Requirements (Required=true)
    //    must register exactly ONE ConfigNode (no duplicate node in Roots or internal node lists).
    var undeclaredBothFacts = new HardwareFactsModel
    {
        Identity = "undeclared-both-board",
        Fingerprint = "fp-undeclared-both",
        SourceLabel = "board.cs",
        Symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
        {
            ["UNDECLARED_BOTH"] = new("UNDECLARED_BOTH", ConfigValueType.Bool, "y", "board.cs:both")
        },
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["UNDECLARED_BOTH"] = new("UNDECLARED_BOTH", DefaultValue: true, Required: true, Sources: ["board.cs:both"])
        }
    };
    var bothCfg = LoadStandalone(undeclaredBothFacts);
    var allNodesField = typeof(ConvertedConfig).GetField("all", BindingFlags.Instance | BindingFlags.NonPublic)!;
    var symbolsField = typeof(ConvertedConfig).GetField("symbols", BindingFlags.Instance | BindingFlags.NonPublic)!;
    var allNodes = (List<ConfigNode>)allNodesField.GetValue(bothCfg)!;
    var symbolMap = (Dictionary<string, List<ConfigNode>>)symbolsField.GetValue(bothCfg)!;
    Check(bothCfg.Roots.Count(n => n.Name == "UNDECLARED_BOTH") == 1 &&
          allNodes.Count(n => n.Name == "UNDECLARED_BOTH") == 1 &&
          symbolMap["UNDECLARED_BOTH"].Count == 1 &&
          bothCfg.Find("UNDECLARED_BOTH").Value == "y" &&
          !bothCfg.Find("UNDECLARED_BOTH").Editable,
        "Macro P3: Undeclared symbol in both HardwareFacts.Symbols and HardwareFacts.Requirements must register exactly one ConfigNode.");

    var undeclaredConflictFacts = new HardwareFactsModel
    {
        Identity = "undeclared-both-conflict-board",
        Fingerprint = "fp-undeclared-both-conflict",
        SourceLabel = "board.cs",
        Symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal)
        {
            ["UNDECLARED_BOTH_CONFLICT"] = new("UNDECLARED_BOTH_CONFLICT", ConfigValueType.Bool, "n", "board.cs:conflict")
        },
        Requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal)
        {
            ["UNDECLARED_BOTH_CONFLICT"] = new("UNDECLARED_BOTH_CONFLICT", DefaultValue: true, Required: true, Sources: ["board.cs:req"])
        }
    };
    try
    {
        _ = LoadStandalone(undeclaredConflictFacts);
        throw new Exception("Expected ValidateHardwareRequirements to reject conflicting undeclared Symbols[X]='n' + Requirements[X].Required=true.");
    }
    catch (ArgumentException ex) when (ex.Message.Contains("CONFIG_UNDECLARED_BOTH_CONFLICT", StringComparison.Ordinal)) { }
}

static void CheckRoslynSidecarDiscoveryAndParsing(string output, ISymbolFormat symbolFormat)
{
    string roslynRoot = Path.Combine(output, "roslyn-sidecar-checks");
    string dirA = Path.Combine(roslynRoot, "a");
    string dirB = Path.Combine(roslynRoot, "b");
    Directory.CreateDirectory(dirA);
    Directory.CreateDirectory(dirB);

    // 1. Block-scoped namespace + commented legacy namespace & static class + commented/string-literal fake Config calls.
    string fileA = Path.Combine(dirA, "CSConfig.cs");
    File.WriteAllText(fileA, """
        // namespace Old.Legacy.Namespace;
        /* static class LegacyStaticEntry
         * {
         *     public static void Define(IMenu m) { m.Config<int>("MY_SYM", "fake", 1); }
         * }
         */
        using CSConfig.Runtime;

        namespace Foo.Bar
        {
            internal sealed class BlockScopedMenu : Menu
            {
                public Config<bool> RealFlag { get; }

                internal BlockScopedMenu() : base("Block Scoped Menu")
                {
                    // this.Config<int>("MY_SYM", "commented int override", 99);
                    /* this.Config<bool>("PHANTOM_BLOCK_SYM", "block commented", true); */
                    RealFlag = this.Config("REAL_FLAG", "Real flag", false)
                        .Help("e.g. Config<bool>(\"MY_SYM\") or Option(FakeEnum.A, \"PHANTOM_STR_SYM\")");

                    if (Symbols.MySym.Value == "ok")
                    {
                        RealFlag.Value = true;
                    }
                }
            }
        }
        """ + "\n");

    // 2. Second sidecar declares real MY_SYM as string; phantom comments/help strings in fileA must NOT corrupt Symbols.MySym!
    string fileB = Path.Combine(dirB, "CSConfig.cs");
    File.WriteAllText(fileB, """
        using CSConfig.Runtime;

        namespace Foo.Baz
        {
            internal sealed class StringSymMenu : Menu
            {
                public Config<string> MySym { get; }

                internal StringSymMenu() : base("String Sym Menu")
                {
                    MySym = this.Config("MY_SYM", "Real string symbol", "ok");
                }
            }
        }
        """ + "\n");

    // CompileSingleFile must handle block-scoped namespace + commented legacy headers cleanly.
    var singleMod = SidecarCompiler.CompileSingleFile(fileB, "b/CSConfig.cs");
    Check(singleMod.Source == "b/CSConfig.cs", "CompileSingleFile must accept block-scoped namespace.");

    // CompileOrLoad must compile both sidecars together without phantom symbols or Symbol<T> corruption.
    var modules = SidecarCompiler.CompileOrLoad([new SidecarRootSpec("test", roslynRoot)]);
    Check(modules.Length == 2, $"Expected 2 compiled sidecars, got {modules.Length}.");

    var cfg = ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = "test/a/CSConfig.cs",
        PrecompiledModules = modules,
        AdditionalRootSources = ["test/b/CSConfig.cs"],
        SymbolFormat = symbolFormat
    });

    Check(cfg.Find("MY_SYM").Type == "string" && cfg.Find("MY_SYM").Value == "ok",
        "Real MY_SYM must remain string='ok' without corruption from commented/string Config<int>/<bool>.");
    Check(cfg.Find("REAL_FLAG").Value == "y",
        "Symbols.MySym.Value == \"ok\" must bind to Symbol<string> and evaluate true.");
    Check(!cfg.HasSymbol("PHANTOM_BLOCK_SYM") && !cfg.HasSymbol("PHANTOM_STR_SYM"),
        "Commented and string-literal Config/Option declarations must not inject phantom symbols.");
}

static void CheckCacheLockFailFast(string output)
{
    var method = typeof(CSConfigCache).GetMethod("AcquireFileLock", BindingFlags.Static | BindingFlags.NonPublic)
        ?? throw new InvalidOperationException("Missing CSConfigCache.AcquireFileLock method.");

    // 1. Direct unit checks for shared IsLockContention helper (CSConfigCache + FileLockPolicy bridge).
    Check(!CSConfigCache.IsLockContention(new DirectoryNotFoundException("missing")),
        "D3-D #4: DirectoryNotFoundException must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new FileNotFoundException("missing")),
        "D3-D #4: FileNotFoundException must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new PathTooLongException("too long")),
        "D3-D #4: PathTooLongException must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new DriveNotFoundException("no drive")),
        "D3-D #4: DriveNotFoundException must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new EndOfStreamException("eof")),
        "D3-D #4: EndOfStreamException must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new IOException("disk full", unchecked((int)0x80070070))),
        "D3-D #4: ERROR_DISK_FULL must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new IOException("write protect", unchecked((int)0x80070013))),
        "D3-D #4: ERROR_WRITE_PROTECT must not be treated as lock contention.");
    Check(!CSConfigCache.IsLockContention(new IOException("is a directory", 21)),
        "D3-D #4: EISDIR must not be treated as lock contention.");
    Check(CSConfigCache.IsLockContention(new IOException("sharing", unchecked((int)0x80070020))),
        "D3-D #4: ERROR_SHARING_VIOLATION must be treated as lock contention.");
    Check(FileLockPolicy.IsLockContention(new IOException("lock", unchecked((int)0x80070021))),
        "D3-D #4: ERROR_LOCK_VIOLATION must be treated as lock contention via shared FileLockPolicy.");
    Check(!CSConfigCache.IsLockContention(new IOException("non-win32 facility 0x20", unchecked((int)0x80000020))),
        "D3-D #4: Non-FACILITY_WIN32 HResult with low 16 bits 0x0020 must not be treated as lock contention.");
    Check(!FileLockPolicy.IsLockContention(new IOException("non-win32 facility 0x21", unchecked((int)0x80000021))),
        "D3-D #4: Non-FACILITY_WIN32 HResult with low 16 bits 0x0021 must not be treated as lock contention.");

    // 2. Permanent DirectoryNotFoundException fails fast (< 2s) on both CSConfigCache and ArtifactStaging.
    string missingLockPath = Path.Combine(output, "nonexistent-lock-parent", "nested", ".cache.lock");
    var sw = Stopwatch.StartNew();
    try
    {
        _ = method.Invoke(null, [missingLockPath]);
        throw new Exception("Macro F1: AcquireFileLock succeeded on a non-existent directory.");
    }
    catch (TargetInvocationException ex) when (ex.InnerException is DirectoryNotFoundException)
    {
        sw.Stop();
        Check(sw.Elapsed < TimeSpan.FromSeconds(2),
            $"Macro F1: AcquireFileLock must fail fast on DirectoryNotFoundException (took {sw.Elapsed.TotalSeconds:F2}s).");
    }

    sw.Restart();
    try
    {
        using var _ = ArtifactStaging.AcquireLock(missingLockPath);
        throw new Exception("D3-D #4: ArtifactStaging.AcquireLock succeeded on a non-existent directory.");
    }
    catch (DirectoryNotFoundException)
    {
        sw.Stop();
        Check(sw.Elapsed < TimeSpan.FromSeconds(2),
            $"D3-D #4: ArtifactStaging.AcquireLock must fail fast on DirectoryNotFoundException (took {sw.Elapsed.TotalSeconds:F2}s).");
    }

    // 3. Permanent lock-path collision with an existing directory fails fast (< 2s) on both lock helpers.
    string dirCollisionPath = Path.Combine(output, "lock-collides-with-dir");
    Directory.CreateDirectory(dirCollisionPath);
    sw.Restart();
    try
    {
        _ = method.Invoke(null, [dirCollisionPath]);
        throw new Exception("D3-D #4: AcquireFileLock succeeded when lock path is an existing directory.");
    }
    catch (TargetInvocationException ex) when (ex.InnerException is IOException or UnauthorizedAccessException)
    {
        sw.Stop();
        Check(sw.Elapsed < TimeSpan.FromSeconds(2),
            $"D3-D #4: AcquireFileLock must fail fast on directory collision (took {sw.Elapsed.TotalSeconds:F2}s).");
    }

    sw.Restart();
    try
    {
        using var _ = ArtifactStaging.AcquireLock(dirCollisionPath);
        throw new Exception("D3-D #4: ArtifactStaging.AcquireLock succeeded when lock path is an existing directory.");
    }
    catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
    {
        sw.Stop();
        Check(sw.Elapsed < TimeSpan.FromSeconds(2),
            $"D3-D #4: ArtifactStaging.AcquireLock must fail fast on directory collision (took {sw.Elapsed.TotalSeconds:F2}s).");
    }

    // 4. Genuine transient lock contention retries cleanly and succeeds once the holder releases.
    string contendedCacheLock = Path.Combine(output, "contended-cache.lock");
    using (var holder = new FileStream(contendedCacheLock, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None))
    {
        var swWait = Stopwatch.StartNew();
        long acquiredMs = -1;
        using var started = new ManualResetEventSlim(false);
        var waiter = Task.Run(() =>
        {
            started.Set();
            using var stream = (FileStream)method.Invoke(null, [contendedCacheLock])!;
            acquiredMs = swWait.ElapsedMilliseconds;
        });
        Check(started.Wait(TimeSpan.FromSeconds(5)), "D3-D #4: Cache lock waiter failed to start.");
        Thread.Sleep(100);
        Check(!waiter.IsCompleted, "D3-D #4: Cache lock waiter must keep retrying while lock is held.");
        holder.Dispose();
        Check(waiter.Wait(TimeSpan.FromSeconds(10)) && acquiredMs >= 70,
            $"D3-D #4: Cache lock waiter did not retry and acquire cleanly ({acquiredMs} ms).");
    }

    string contendedStageLock = Path.Combine(output, "contended-stage.lock");
    using (var holder = new FileStream(contendedStageLock, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None))
    {
        var swWait = Stopwatch.StartNew();
        long acquiredMs = -1;
        using var started = new ManualResetEventSlim(false);
        var waiter = Task.Run(() =>
        {
            started.Set();
            using var lk = ArtifactStaging.AcquireLock(contendedStageLock);
            acquiredMs = swWait.ElapsedMilliseconds;
        });
        Check(started.Wait(TimeSpan.FromSeconds(5)), "D3-D #4: Staging lock waiter failed to start.");
        Thread.Sleep(100);
        Check(!waiter.IsCompleted, "D3-D #4: Staging lock waiter must keep retrying while lock is held.");
        holder.Dispose();
        Check(waiter.Wait(TimeSpan.FromSeconds(10)) && acquiredMs >= 70,
            $"D3-D #4: Staging lock waiter did not retry and acquire cleanly ({acquiredMs} ms).");
    }
}

static void CheckSidecarMarkerFastStatInvalidation(string output, ISymbolFormat symbolFormat)
{
    string rootDir = Path.Combine(output, "sidecar-marker-root");
    string nestedDir = Path.Combine(rootDir, "sub");
    Directory.CreateDirectory(nestedDir);

    File.WriteAllText(Path.Combine(rootDir, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.MarkerFastStat.Root;

        internal sealed class RootMarkerMenu : Menu
        {
            internal RootMarkerMenu() : base("Root Marker Menu")
            {
                this.Config("ROOT_MARKER_FLAG", "Root marker flag", true);
            }
        }
        """ + "\n");

    string markerPath = Path.Combine(nestedDir, "module.json");
    File.WriteAllText(markerPath, "{\"id\":\"Test.Nested\",\"kind\":\"driver\"}\n");
    File.WriteAllText(Path.Combine(nestedDir, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.MarkerFastStat.Nested;

        internal sealed class NestedMarkerMenu : Menu
        {
            internal NestedMarkerMenu() : base("Nested Marker Menu")
            {
                this.Config("NESTED_MARKER_SYM", "Nested marker symbol", 99);
            }
        }
        """ + "\n");

    SidecarRootSpec[] roots =
    [
        new SidecarRootSpec("pkg", rootDir, StopAtMarkerFile: true, MarkerFileName: "module.json")
    ];

    // 1. Cold compile with sub/module.json present -> prunes sub/, records MARKER|<sub/module.json> in FastStat.v6.
    var mods1 = SidecarCompiler.CompileOrLoad(roots);
    Check(mods1.Length == 1, $"D3-D #2: Expected 1 sidecar while sub/module.json exists, got {mods1.Length}.");

    string statDir = Path.Combine(CSConfigCache.Root, "sidecars");
    string? statFile = Directory.GetFiles(statDir, "stat-*.txt")
        .FirstOrDefault(p => File.ReadAllText(p).Contains("MARKER|" + Path.GetFullPath(markerPath), StringComparison.Ordinal));
    Check(statFile != null,
        "D3-D #2: FastStat.v6 must persist MARKER|<fullMarkerPath> for StopAtMarkerFile-pruned subdirectories.");

    // 2. Second call while marker still exists -> hits FastStat cleanly.
    var mods1Hit = SidecarCompiler.CompileOrLoad(roots);
    Check(mods1Hit.Length == 1, $"D3-D #2: Expected FastStat hit with 1 sidecar, got {mods1Hit.Length}.");

    // 3. Delete sub/module.json without touching rootDir -> FastStat MUST invalidate and discover sub/CSConfig.cs!
    File.Delete(markerPath);
    var mods2 = SidecarCompiler.CompileOrLoad(roots);
    Check(mods2.Length == 2,
        $"D3-D #2: Deleting nested sub/module.json must invalidate FastStat and discover sub/CSConfig.cs (got {mods2.Length}).");

    var cfg = ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = "pkg/CSConfig.cs",
        PrecompiledModules = mods2,
        AdditionalRootSources = ["pkg/sub/CSConfig.cs"],
        SymbolFormat = symbolFormat
    });
    Check(cfg.Find("NESTED_MARKER_SYM").Value == "99",
        "D3-D #2: Discovered sub/CSConfig.cs after marker deletion must expose NESTED_MARKER_SYM=99.");
}

static void CheckSidecarFastStatToctouGuard(string output)
{
    string dir = Path.Combine(output, "sidecar-toctou");
    string subDir = Path.Combine(dir, "nested");
    string absentDir = Path.Combine(output, "sidecar-toctou-absent");
    Directory.CreateDirectory(subDir);
    string scFile = Path.Combine(dir, "CSConfig.cs");
    string markerFile = Path.Combine(subDir, "module.json");
    File.WriteAllText(scFile, "/* v1 */\n");
    File.WriteAllText(markerFile, "{}\n");

    var asm = typeof(SidecarCompiler).Assembly;
    var dirStatType = asm.GetType("CSConfig.Config.DirStatSnapshot", throwOnError: true)!;
    var fileStatType = asm.GetType("CSConfig.Config.FileStatSnapshot", throwOnError: true)!;
    var snapshotType = typeof(SidecarCompiler).GetNestedType("FastStatSnapshot", BindingFlags.NonPublic)!;
    var isCurrentMethod = typeof(SidecarCompiler).GetMethod("IsSnapshotStillCurrent", BindingFlags.Static | BindingFlags.NonPublic)!;
    var writeStatMethod = typeof(SidecarCompiler).GetMethod("WriteFastStat", BindingFlags.Static | BindingFlags.NonPublic)!;
    var computePathMethod = typeof(SidecarCompiler).GetMethod("ComputeFastStatPath", BindingFlags.Static | BindingFlags.NonPublic)!;

    object MakeSnapshot()
    {
        var fi = new FileInfo(scFile);
        var extSnap = Activator.CreateInstance(fileStatType, "", false, -1L, 0L)!;
        var emptyExtra = Array.CreateInstance(fileStatType, 0);
        var sidecarArr = Array.CreateInstance(fileStatType, 1);
        sidecarArr.SetValue(Activator.CreateInstance(fileStatType, fi.FullName, true, fi.Length, fi.LastWriteTimeUtc.Ticks)!, 0);
        var dirArr = Array.CreateInstance(dirStatType, 1);
        dirArr.SetValue(Activator.CreateInstance(dirStatType, Path.GetFullPath(dir), Directory.GetLastWriteTimeUtc(dir).Ticks)!, 0);
        return Activator.CreateInstance(
            snapshotType,
            extSnap,
            emptyExtra,
            new[] { Path.GetFullPath(absentDir) },
            new[] { Path.GetFullPath(markerFile) },
            dirArr,
            sidecarArr)!;
    }

    object snap1 = MakeSnapshot();
    Check((bool)isCurrentMethod.Invoke(null, [snap1])!,
        "D3-D #3: Unchanged FastStatSnapshot must validate as current.");

    // (a) File mutation invalidates snapshot and prevents WriteFastStat from publishing poisoned stat-*.txt.
    SidecarRootSpec[] roots = [new SidecarRootSpec("toctou", dir)];
    string statPath = (string)computePathMethod.Invoke(null, [roots, null, null])!;
    if (File.Exists(statPath))
        File.Delete(statPath);

    File.WriteAllText(scFile, "/* v2 mutated during compile */\n");
    Check(!(bool)isCurrentMethod.Invoke(null, [snap1])!,
        "D3-D #3: Mutating a sidecar file must mark captured FastStatSnapshot stale.");
    writeStatMethod.Invoke(null, [roots, null, null, null, snap1, "deadbeef"]);
    Check(!File.Exists(statPath),
        "D3-D #3: WriteFastStat must refuse to write poisoned stat-*.txt when input file mutated post-snapshot.");

    // (b) Marker deletion invalidates snapshot.
    object snap2 = MakeSnapshot();
    Check((bool)isCurrentMethod.Invoke(null, [snap2])!, "D3-D #3: Fresh snapshot must be current.");
    File.Delete(markerFile);
    Check(!(bool)isCurrentMethod.Invoke(null, [snap2])!,
        "D3-D #3: Deleting a marker file must mark FastStatSnapshot stale.");

    // (c) Creating an absent root invalidates snapshot.
    File.WriteAllText(markerFile, "{}\n");
    object snap3 = MakeSnapshot();
    Check((bool)isCurrentMethod.Invoke(null, [snap3])!, "D3-D #3: Snapshot with restored marker must be current.");
    Directory.CreateDirectory(absentDir);
    Check(!(bool)isCurrentMethod.Invoke(null, [snap3])!,
        "D3-D #3: Creating a previously absent root directory must mark FastStatSnapshot stale.");
}

static void CheckWorkspaceDllExpectedSha256Enforcement(string output)
{
    string srcDir = Path.Combine(output, "sha-enforce-src");
    Directory.CreateDirectory(srcDir);
    File.WriteAllText(Path.Combine(srcDir, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.ShaEnforce;

        internal sealed class ShaEnforceMenu : Menu
        {
            internal ShaEnforceMenu() : base("SHA Enforce Menu")
            {
                this.Config("SHA_ENFORCE_FLAG", "SHA enforce flag", true);
            }
        }
        """ + "\n");

    var built = SidecarCompiler.BuildCatalog([new SidecarRootSpec("sha", srcDir)]);
    string expectedSha = SidecarCompiler.ComputeFileSha256Hex(built.CachedDllPath);
    string wsDll = Path.Combine(output, "ws-copy.dll");
    string missingCacheDll = Path.Combine(output, "absent-cache.dll");
    File.Copy(built.CachedDllPath, wsDll, overwrite: true);

    var validMods = SidecarCompiler.LoadModulesFromDllPath(wsDll, missingCacheDll, expectedSha);
    Check(validMods.Length == 1, "D3-D #5: Valid workspace DLL matching expectedSha256 must load cleanly.");

    // Corrupt workspace DLL while cache copy is absent -> must reject with InvalidDataException.
    byte[] corrupted = File.ReadAllBytes(wsDll);
    corrupted[^1] ^= 0xFF;
    File.WriteAllBytes(wsDll, corrupted);

    bool rejected = false;
    try
    {
        _ = SidecarCompiler.LoadModulesFromDllPath(wsDll, missingCacheDll, expectedSha);
    }
    catch (InvalidDataException ex) when (ex.Message.Contains("SHA-256", StringComparison.OrdinalIgnoreCase))
    {
        rejected = true;
    }
    Check(rejected, "D3-D #5: Corrupted workspace DLL must be rejected when expectedSha256 is supplied and cache copy is absent.");
}

static void CheckSidecarAbsentRootFastStatInvalidation(string output, ISymbolFormat symbolFormat)
{
    string baseRoot = Path.Combine(output, "sidecar-absent-base");
    string optRoot = Path.Combine(output, "sidecar-absent-opt");
    Directory.CreateDirectory(baseRoot);
    File.WriteAllText(Path.Combine(baseRoot, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.AbsentFastStat.Base;

        internal sealed class BaseAbsentMenu : Menu
        {
            internal BaseAbsentMenu() : base("Base Absent Menu")
            {
                this.Config("BASE_ABSENT_FLAG", "Base absent flag", false);
            }
        }
        """ + "\n");

    SidecarRootSpec[] roots =
    [
        new SidecarRootSpec("base", baseRoot),
        new SidecarRootSpec("opt", optRoot)
    ];

    // 1. First compile populates sidecar fast-stat cache while optRoot does not exist.
    var mods1 = SidecarCompiler.CompileOrLoad(roots);
    Check(mods1.Length == 1, $"D3-D-1: Expected 1 sidecar while optional root is absent, got {mods1.Length}.");

    // 2. Second call hits fast-stat cache while optRoot is still absent.
    var mods1Hit = SidecarCompiler.CompileOrLoad(roots);
    Check(mods1Hit.Length == 1, $"D3-D-1: Expected fast-stat cache hit with 1 sidecar, got {mods1Hit.Length}.");

    // 3. Create optional root and add a new sidecar defining OPT_LATE_SYM without touching baseRoot.
    Directory.CreateDirectory(optRoot);
    File.WriteAllText(Path.Combine(optRoot, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.AbsentFastStat.Opt;

        internal sealed class OptLateMenu : Menu
        {
            internal OptLateMenu() : base("Opt Late Menu")
            {
                this.Config("OPT_LATE_SYM", "Optional late symbol", 77);
            }
        }
        """ + "\n");

    var mods2 = SidecarCompiler.CompileOrLoad(roots);
    Check(mods2.Length == 2,
        $"D3-D-1: Creating absent optional sidecar root must invalidate fast-stat cache (expected 2 sidecars, got {mods2.Length}).");

    var cfg = ConvertedConfig.Load(new SidecarLoadOptions
    {
        EntrySource = "base/CSConfig.cs",
        PrecompiledModules = mods2,
        AdditionalRootSources = ["opt/CSConfig.cs"],
        SymbolFormat = symbolFormat
    });
    Check(cfg.Find("OPT_LATE_SYM").Value == "77",
        "D3-D-1: Reloaded sidecar catalog after absent root creation must expose OPT_LATE_SYM=77.");
}

static void CheckReadyToRunCachePathIsolationAndWarmFastStat(string output)
{
    string expectedOs = OperatingSystem.IsWindows() ? "win"
        : OperatingSystem.IsLinux() ? "linux"
        : OperatingSystem.IsMacOS() ? "osx"
        : "other";
    string expectedArch = RuntimeInformation.ProcessArchitecture.ToString().ToLowerInvariant();
    string expectedCoreLibMvid = typeof(object).Assembly.ManifestModule.ModuleVersionId.ToString("N")[..12];

    string hostId = CSConfigCache.GetReadyToRunHostIdentity();
    Check(hostId == $"{expectedOs}-{expectedArch}-{expectedCoreLibMvid}",
        $"Macro F2: GetReadyToRunHostIdentity() must encode OS + ProcessArchitecture + CoreLib MVID (got '{hostId}').");

    const string sampleHash = "0123456789abcdef0123456789abcdef";
    string r2rPath = CSConfigCache.GetDllPath("sidecars", sampleHash, enableReadyToRun: true);
    string portablePath = CSConfigCache.GetDllPath("sidecars", sampleHash, enableReadyToRun: false);
    Check(!string.Equals(r2rPath, portablePath, StringComparison.Ordinal),
        "Macro F2: R2R cache DLL path must be isolated from portable IL DLL path.");
    Check(r2rPath.Contains("r2r-" + hostId, StringComparison.Ordinal) &&
          !portablePath.Contains(hostId, StringComparison.Ordinal) &&
          Path.GetFileName(r2rPath) == sampleHash + ".dll" &&
          Path.GetFileName(portablePath) == sampleHash + ".dll",
        $"Macro F2: Unexpected cache DLL path derivation (r2r='{r2rPath}', portable='{portablePath}').");

    string sidecarDir = Path.Combine(output, "r2r-faststat-sidecar");
    Directory.CreateDirectory(sidecarDir);
    File.WriteAllText(Path.Combine(sidecarDir, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.R2RFastStat;

        internal sealed class R2RFastStatMenu : Menu
        {
            internal R2RFastStatMenu() : base("R2R FastStat Menu")
            {
                this.Config("R2R_FASTSTAT_FLAG", "R2R fast-stat flag", true);
            }
        }
        """ + "\n");

    SidecarRootSpec[] roots = [new SidecarRootSpec("r2r", sidecarDir)];
    var built1 = SidecarCompiler.BuildCatalog(roots);
    string sidecarHash = Path.GetFileNameWithoutExtension(built1.CachedDllPath);
    string expectedDllPath = CSConfigCache.GetDllPath("sidecars", sidecarHash, enableReadyToRun: true);
    string nonR2RPath = CSConfigCache.GetDllPath("sidecars", sidecarHash, enableReadyToRun: false);
    Check(string.Equals(Path.GetFullPath(built1.CachedDllPath), Path.GetFullPath(expectedDllPath), StringComparison.Ordinal),
        $"Macro F2: BuildCatalog must store sidecar DLL via CSConfigCache.GetDllPath(enableReadyToRun: true) (got '{built1.CachedDllPath}', expected '{expectedDllPath}').");
    Check(!File.Exists(nonR2RPath),
        "Macro F2: R2R sidecar build must not populate the portable non-R2R cache path.");

    var tryFastStat = typeof(SidecarCompiler).GetMethod("TryLoadViaFastStat", BindingFlags.Static | BindingFlags.NonPublic)
        ?? throw new InvalidOperationException("Missing SidecarCompiler.TryLoadViaFastStat.");
    object?[] fastArgs = [roots, null, null, null, null, null, null];
    bool hit = (bool)tryFastStat.Invoke(null, fastArgs)!;
    string hitDll = (string)fastArgs[3]!;
    string hitHash = (string)fastArgs[4]!;
    Check(hit &&
          string.Equals(hitHash, sidecarHash, StringComparison.Ordinal) &&
          string.Equals(Path.GetFullPath(hitDll), Path.GetFullPath(expectedDllPath), StringComparison.Ordinal),
        $"Macro F2: SidecarCompiler FastStat warm hit must resolve via CSConfigCache.GetDllPath (hit={hit}, dll='{hitDll}').");

    var built2 = SidecarCompiler.BuildCatalog(roots);
    Check(string.Equals(Path.GetFullPath(built2.CachedDllPath), Path.GetFullPath(expectedDllPath), StringComparison.Ordinal) &&
          built2.RulesId == built1.RulesId &&
          built2.Modules.Length == 1,
        "Macro F2: Warm BuildCatalog via FastStat must return identical R2R-isolated CachedDllPath and rules.");
}

static void CheckSidecarInspectorEnumChoiceContent(string output)
{
    string inspectDir = Path.Combine(output, "inspector-enum-choice-content");
    Directory.CreateDirectory(inspectDir);
    File.WriteAllText(Path.Combine(inspectDir, "CSConfig.cs"), """
        using CSConfig.Runtime;

        namespace Test.InspectorEnumChoice;

        internal enum InspectMode
        {
            Fast,
            Slow
        }

        internal sealed class InspectorChoiceMenu : Menu
        {
            internal InspectorChoiceMenu() : base("Inspector Choice Menu")
            {
                this.Config<bool>("TOP_PROMPTLESS_BOOL");

                this.Choice<InspectMode>("INSPECT_MODE", c =>
                {
                    c.Prompt("Inspect mode");
                    c.Default(InspectMode.Fast);
                    c.Option(InspectMode.Fast, "INSPECT_OPT_FAST", "Fast").Content(sub =>
                    {
                        sub.Config<bool>("PROMPTLESS_IN_ENUM_CONTENT");
                        sub.Choice<bool>("NESTED_BOOL_CHOICE", nested =>
                        {
                            nested.Prompt("Nested bool choice");
                            nested.Config<bool>("NESTED_BOOL_CHOICE_MEMBER");
                        });
                        sub.Config<bool>("PROMPTLESS_AFTER_NESTED_CHOICE");
                    });
                    c.Option(InspectMode.Slow, "INSPECT_OPT_SLOW", "Slow");
                });

                this.Choice<bool>("REG_BOOL_CHOICE", c =>
                {
                    c.Prompt("Regular bool choice");
                    c.Config<bool>("PROMPTLESS_BOOL_CHOICE_MEMBER");
                });
            }
        }
        """ + "\n");

    var discovered = SidecarInspector.DiscoverUnselectedPromptlessBoolSymbols([new SidecarRootSpec("inspect", inspectDir)])
        .Select(x => x.Symbol)
        .ToHashSet(StringComparer.Ordinal);

    Check(discovered.Contains("PROMPTLESS_IN_ENUM_CONTENT"),
        "D3-D P2 #2: Promptless bool declared inside Choice<TEnum>.Option(...).Content(...) must NOT be misclassified as InChoice=true.");
    Check(discovered.Contains("PROMPTLESS_AFTER_NESTED_CHOICE"),
        "D3-D P2 #2: Promptless bool declared after nested bool Choice inside enum ChoiceOption.Content must be discovered (choiceIsValueStack.Pop() restores outer enum-choice state).");
    Check(discovered.Contains("TOP_PROMPTLESS_BOOL"),
        "D3-D P2 #2: Top-level promptless bool must be discovered.");
    Check(!discovered.Contains("PROMPTLESS_BOOL_CHOICE_MEMBER"),
        "D3-D P2 #2: Regular bool Choice member (ChoiceKey == null) must remain InChoice=true and excluded.");
    Check(!discovered.Contains("NESTED_BOOL_CHOICE_MEMBER"),
        "D3-D P2 #2: Regular bool Choice nested inside enum ChoiceOption.Content must remain InChoice=true and excluded.");
    Check(!discovered.Contains("INSPECT_OPT_FAST") && !discovered.Contains("INSPECT_OPT_SLOW"),
        "D3-D P2 #2: Enum choice option candidates must remain InChoice=true and excluded.");
}

static void CheckNumericVersionSorting()
{
    var prop = typeof(CSConfigCache).GetProperty("VersionNameComparer", BindingFlags.Static | BindingFlags.NonPublic)
        ?? throw new InvalidOperationException("Missing CSConfigCache.VersionNameComparer.");
    var comparer = (IComparer<string?>)prop.GetValue(null)!;

    string[] candidates =
    [
        "10.0.2",
        "10.0.9",
        "10.0.10-rc.1",
        "10.0.10-rc.10",
        "10.0.10-rc.2",
        "10.0.10-preview.7",
        "10.0.10",
        "10.invalid"
    ];
    string[] sortedDesc = candidates.OrderByDescending(v => v, comparer).ToArray();
    string[] expectedDesc =
    [
        "10.0.10",
        "10.0.10-rc.10",
        "10.0.10-rc.2",
        "10.0.10-rc.1",
        "10.0.10-preview.7",
        "10.0.9",
        "10.0.2",
        "10.invalid"
    ];
    Check(sortedDesc.SequenceEqual(expectedDesc, StringComparer.Ordinal),
        $"D3-D P3 #3: Expected numeric version descending order [{string.Join(", ", expectedDesc)}], got [{string.Join(", ", sortedDesc)}].");
    Check(comparer.Compare("10.0.10", "10.0.9") > 0 &&
          comparer.Compare("10.0.10", "10.0.2") > 0 &&
          comparer.Compare("10.0.10", "10.0.10-rc.1") > 0,
        "D3-D P3 #3: 10.0.10 must sort strictly ahead of 10.0.9, 10.0.2, and 10.0.10-rc.1.");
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
