#:project ../Config/CSConfig.Config.csproj
#:project ../Hosting/CSConfig.Hosting.csproj
#:project ../Hosts/NuttX/CSConfig.NuttX.csproj
using CSConfig.Config;
using CSConfig.Hosting;
using CSConfig.NuttX;
using CSConfig.Runtime;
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
host.ConfigExporter.Export(old, new ConfigExportOptions(Path.Combine(output, "v1.h")));
var original = File.ReadAllBytes(saved);
var snapshot = JsonNode.Parse(original)!;
var rows = snapshot["symbols"]!.AsObject();
Check(rows.Count(row => row.Value!["userValue"] != null) == 6, "six explicit choices marked");
Check((string?)rows["CONFIG_TOTAL"]!["effectiveValue"] == "24" && (string?)rows["CONFIG_TOTAL"]!["origin"] == "computed" &&
      (string?)rows["CONFIG_FAST"]!["effectiveValue"] == "n", "snapshot includes computation and unselected member");
Check(rows.Select(row => row.Key).SequenceEqual(rows.Select(row => row.Key).Order(StringComparer.Ordinal)), "stable symbol order");
string edited = Path.Combine(output, "edited.csconfig");
rows["CONFIG_MOVED"]!["userValue"] = "17";
File.WriteAllText(edited, snapshot.ToJsonString());
var manual = Version(1);
var recomputed = manual.LoadUserConfig(edited);
Check(recomputed.Any(w => w.Contains("CONFIG_TOTAL: 24 -> 30")), "derived snapshot changes are reported");
Check(manual.Find("MOVED").Value == "17" && manual.Find("TOTAL").Value == "30", "user input is authoritative");
File.WriteAllText(edited, snapshot.ToJsonString()[..^1]);
try { manual.LoadUserConfig(edited); throw new Exception("Accepted truncated snapshot"); }
catch (InvalidDataException) { }
Check(manual.Find("MOVED").Value == "17", "truncated snapshot leaves model intact");
File.WriteAllText(edited, File.ReadAllText(saved).Replace("\"formatVersion\": 4", "\"formatVersion\": 4, \"formatVersion\": 4"));
try { ConvertedConfig.ReadSnapshot(edited, symbolFormat); throw new Exception("Accepted duplicate JSON field"); }
catch (InvalidDataException) { }
File.WriteAllText(edited, "# CSConfig 2\n# settings 1\nCONFIG_BASE_DEFCONFIG=\"old\"\n");
try { manual.LoadUserConfig(edited); throw new Exception("Accepted the intermediate text format"); }
catch (InvalidDataException ex) when (ex.Message.Contains("version 4")) { }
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
Check(warnings.Any(w => w.Contains("SLOW") && w.Contains("FAST")) &&
      warnings.Any(w => w.Contains("REMOVED")) && warnings.Any(w => w.Contains("NEW_TYPE")) &&
      warnings.Any(w => w.Contains("GATED")), "per-setting migration diagnostics");
Check(File.ReadAllBytes(saved).SequenceEqual(original), "load modified old file");
Check(File.ReadAllText(header).Contains("#define CONFIG_TOTAL 24"), "export uses recalculated value");
next.SaveUserConfig(Path.Combine(output,"v2.csconfig"));
var exportRows = JsonNode.Parse(File.ReadAllText(Path.Combine(output,"v2.csconfig")))!["symbols"]!.AsObject();
foreach (var (name, row) in exportRows.Where(pair => pair.Value!["emitted"]!.GetValue<bool>()))
{
    var value = (string)row!["effectiveValue"]!;
    string assignment = (string?)row["type"] == "string" ? $"{name}=\"{value}\"" :
        value == "n" ? $"# {name} is not set" : name + "=" + value;
    Check(assignments.Contains(assignment), "NuttX config matches JSON for " + name);
}
var restored = Version(2);
restored.LoadUserConfig(Path.Combine(output,"v2.csconfig"));
Check(restored.Find("TOTAL").Value == "24", "v2 save/reload");
var empty = Version(3);
empty.SetValues(new Dictionary<string,string> { ["MOVED"] = "19" });
try { empty.LoadUserConfig(saved); throw new Exception("Expected no legal choice member"); }
catch (InvalidDataException ex) when (ex.Message.Contains("no available member")) { }
Check(empty.Find("MOVED").Value == "19" && File.ReadAllBytes(saved).SequenceEqual(original), "failed load rolls back");
string legacy = Path.Combine(output,"legacy.json");
File.WriteAllBytes(legacy,original);
try { restored.LoadUserConfig(legacy); throw new Exception("Accepted .json user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains(".csconfig")) { }
try { restored.SaveUserConfig(legacy); throw new Exception("Overwrote .json user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains(".csconfig")) { }
string flat = Path.Combine(output,"flat.csconfig");
File.WriteAllText(flat,"""{"CONFIG_MOVED":"7"}""");
try { restored.LoadUserConfig(flat); throw new Exception("Accepted flat user archive"); }
catch (InvalidDataException ex) when (ex.Message.Contains("version 4")) { }
File.WriteAllText(flat, """{"formatVersion":1,"selections":{}}""");
try { restored.LoadUserConfig(flat); throw new Exception("Accepted v1 sparse .csconfig"); }
catch (InvalidDataException ex) when (ex.Message.Contains("version 4")) { }
Check(File.ReadAllBytes(legacy).SequenceEqual(original) && restored.Find("MOVED").Value == "11", "invalid archives preserve state");
snapshot["project"] = JsonNode.Parse("""
    {"kernel":{"id":"kernel","version":"1"},"apps":{"id":"apps","version":"2"},
     "modules":[{"id":"board-pack","version":"3"}],"board":{"module":"board-pack","name":"demo","config":"base"},
     "definitionId":"definitions"}
    """);
File.WriteAllText(edited, snapshot.ToJsonString());
Check(ConvertedConfig.ReadSnapshot(edited, symbolFormat).Project!.Modules.Single() == new PackageIdentity("board-pack","3"),
    "v4 reads the exact board package identity");
snapshot["project"]!["modules"]!.AsArray().Add(JsonNode.Parse("""{"id":"board-pack","version":"4"}"""));
File.WriteAllText(edited, snapshot.ToJsonString());
try { ConvertedConfig.ReadSnapshot(edited, symbolFormat); throw new Exception("Accepted two versions of the board package"); }
catch (InvalidDataException ex) when (ex.Message.Contains("exactly one version")) { }
CheckRepeatedMounts(output, symbolFormat);
CheckObjectMenu(output);
CheckMaskedRequests(output, symbolFormat);
File.WriteAllLines(Path.Combine(output,"warnings.txt"), warnings);
Console.WriteLine("User configuration round-trip and cross-version migration passed: " + output);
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
    var second = Model(false);
    var warnings = second.LoadUserConfig(saved);
    Check(warnings.Count == 0 && second.Find("SECOND_MOUNT").Value == "y" && second.Find("FLASH_B").Value == "y",
        "restoring the gate and selected option uses the newly visible mount");

    string ambiguous = Path.Combine(output, "distinct-sources.csconfig");
    var ambiguousFile = JsonNode.Parse(File.ReadAllText(saved))!;
    var member = ambiguousFile["symbols"]!["CONFIG_FLASH_B"]!.AsObject();
    member.Remove("choiceGroup");
    member["choice"] = "DEVICE_MODE";
    File.WriteAllText(ambiguous, ambiguousFile.ToJsonString());
    try { Model(true).LoadUserConfig(ambiguous); throw new Exception("Expected ambiguous choices from distinct source files"); }
    catch (InvalidDataException ex) when (ex.Message.Contains("multiple choices")) { }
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
    model.SaveUserConfig(path);
    var forced = JsonNode.Parse(File.ReadAllText(path))!;
    var target = forced["symbols"]!["CONFIG_TARGET"]!;
    Check((string?)target["effectiveValue"] == "y" && (string?)target["userValue"] == "n" && (string?)target["origin"] == "rule",
        "snapshot separates forced value and explicit request");
    var keys = target["reasons"]!.AsArray().SelectMany(reason => reason!["inputs"]!.AsArray()).Select(key => (string?)key).ToHashSet();
    Check(keys.SetEquals(["CONFIG_FIRST","CONFIG_SECOND"]), "records both actual rule inputs");
    target["reasons"]![0]!["location"] = "obsolete";
    File.WriteAllText(path, forced.ToJsonString());
    model = Model();
    var warnings = model.LoadUserConfig(path);
    Check(warnings.Count == 0, string.Join(", ", warnings));
    model.SetValue(model.Find("FIRST"), "n");
    Check(model.Find("TARGET").Value == "y", "second source remains active");
    model.SaveUserConfig(path);
    var remaining = JsonNode.Parse(File.ReadAllText(path))!["symbols"]!["CONFIG_TARGET"]!["reasons"]!.AsArray();
    Check(remaining.Count == 1 && (string?)remaining[0]!["inputs"]![0] == "CONFIG_SECOND" &&
        (string?)remaining[0]!["location"] != "obsolete", "rule sources are recalculated");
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
