#:project ../ConvertedRuntime/CSConfig.ConvertedRuntime.csproj
using CSConfig.Runtime;
using System.Text.Json;

string output = args.Length == 1 ? Path.GetFullPath(args[0]) : Directory.CreateTempSubdirectory().FullName;
Directory.CreateDirectory(output);
var old = Version(1);
old.SetValues(new Dictionary<string,string> { ["MOVED"] = "11", ["REMOVED"] = "y", ["SLOW"] = "y",
    ["NEW_TYPE"] = "5", ["GATED"] = "y", ["KEEP"] = "13" });
string saved = Path.Combine(output, "v1.json");
old.SaveUserConfig(saved);
old.ExportHeader(Path.Combine(output,"v1.h"));
var original = File.ReadAllBytes(saved);
using var document = JsonDocument.Parse(original);
Check(document.RootElement.GetProperty("selections").EnumerateObject().Count() == 6, "only explicit selections");
var next = Version(2);
var warnings = next.LoadUserConfig(saved);
string header = Path.Combine(output,"v2.h");
string nativeConfig = Path.Combine(output, ".config");
next.ExportHeader(header, nativeConfig);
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
next.SaveUserConfig(Path.Combine(output,"v2.json"));
var restored = Version(2);
restored.LoadUserConfig(Path.Combine(output,"v2.json"));
Check(restored.Find("TOTAL").Value == "24", "v2 save/reload");
var empty = Version(3);
empty.SetValues(new Dictionary<string,string> { ["MOVED"] = "19" });
try { empty.LoadUserConfig(saved); throw new Exception("Expected no legal choice member"); }
catch (InvalidDataException ex) when (ex.Message.Contains("no available member")) { }
Check(empty.Find("MOVED").Value == "19" && File.ReadAllBytes(saved).SequenceEqual(original), "failed load rolls back");
string legacy = Path.Combine(output,"legacy.json");
File.WriteAllText(legacy,"""{"CONFIG_MOVED":"7","REMOVED":"y"}""");
restored.LoadUserConfig(legacy);
Check(restored.Find("MOVED").Value == "7" && restored.Find("KEEP").Value == "2", "replace from legacy flat file");
CheckRepeatedMounts(output);
CheckObjectMenu(output);
File.WriteAllLines(Path.Combine(output,"warnings.txt"), warnings);
Console.WriteLine("User configuration round-trip and cross-version migration passed: " + output);

static ConvertedConfig Version(int v) => ConvertedConfig.FromModule(new ConfigModule($"v{v}/CSConfig.cs", m =>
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
}));

static void Check(bool condition, string message)
{
    if (!condition) throw new Exception(message);
}

static void CheckRepeatedMounts(string output)
{
    static void Device(IMenu menu) => menu.Choice<FlashMode>("DEVICE_MODE", c =>
    {
        c.Prompt("Flash mode");
        c.Option(FlashMode.A, "FLASH_A", "A");
        c.Option(FlashMode.B, "FLASH_B", "B");
    });
    static void OtherDevice(IMenu menu) => Device(menu);
    static ConvertedConfig Model(bool distinct) => ConvertedConfig.FromModule(new("root/CSConfig.cs", menu =>
    {
        var second = menu.Config("SECOND_MOUNT", "Use second mount", false);
        AuthorBranches.If(menu, () => second.Value, () => menu.Include(distinct ? OtherDevice : Device), () => menu.Include(Device));
    }), new Dictionary<ConfigMount,ConfigModule>
    {
        [ConfigMount.Architecture] = new("device/CSConfig.cs", Device),
        [ConfigMount.Board] = new("other/CSConfig.cs", OtherDevice)
    });

    var first = Model(false);
    first.SetValues(new Dictionary<string,string> { ["SECOND_MOUNT"] = "y", ["FLASH_B"] = "y" });
    string saved = Path.Combine(output, "repeated-mount.json");
    first.Session.Save(saved);
    var second = Model(false);
    var warnings = second.LoadUserConfig(saved);
    Check(warnings.Count == 0 && second.Find("SECOND_MOUNT").Value == "y" && second.Find("FLASH_B").Value == "y",
        "restoring the gate and selected option uses the newly visible mount");

    string ambiguous = Path.Combine(output, "distinct-sources.json");
    File.WriteAllText(ambiguous, """{"formatVersion":1,"selections":{"FLASH_B":{"value":"y","type":"bool","choice":"DEVICE_MODE"}}}""");
    try { Model(true).LoadUserConfig(ambiguous); throw new Exception("Expected ambiguous choices from distinct source files"); }
    catch (InvalidDataException ex) when (ex.Message.Contains("multiple choices")) { }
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
    string path = Path.Combine(output,"object-menu.json");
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
