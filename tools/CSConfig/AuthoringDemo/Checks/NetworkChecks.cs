#:property PublishAot=false
#:project ../Core/CSConfig.AuthoringDemo.Core.csproj
using System.Text.Json.Nodes;
using CSConfig.AuthoringDemo;

void Check(bool ok, string message)
{
    if (!ok) throw new Exception(message);
    Console.WriteLine("PASS " + message);
}
string temp = Directory.CreateTempSubdirectory("csconfig-network-tests-").FullName;
string saved = Path.Combine(temp, "selections.json");
string exported = Path.Combine(temp, "effective.json");
string snapshot = Path.Combine(temp, "compare.json");
Config<int> number = null!;
Choice<int> choice = null!;
Menu parent = null!, child = null!;
int runs = 0;
bool echo = false;
Config<bool> trigger = null!, a = null!, b = null!;
Config<int> result = null!;
var probe = new MenuSession(root =>
{
    parent = root.Menu("parent", "Parent", p =>
    {
        child = p.Menu("child", "Child", c =>
        {
            number = c.Config<int>("number", "Number", 7);
            choice = c.Choice<int>("choice", "Choice", [new("a", "A", 11), new("b", "B", 22)]);
        });
    });
    root.Menu("cycle", "Cycle", m =>
    {
        trigger = m.Config<bool>("trigger", "Trigger", false);
        a = m.Config<bool>("a", "A", false);
        b = m.Config<bool>("b", "B", false);
        result = m.Computed("result", "Result", () => a.Value ? 2 : 1);
        trigger.Changed += (_, _) => { if (trigger.Value) a.Value = true; };
        a.Changed += (_, _) => { if (trigger.Value) { number.IsVisible = false; b.Value = a.Value; } };
        b.Changed += (_, _) => { if (trigger.Value) a.Value = !b.Value; };
        number.Changed += (_, _) => { if (echo) { runs++; number.Value = number.Value; } };
    });
});
Field Get(string key) => probe.Find(key) ?? throw new Exception("Missing " + key);
try
{
    var network = new MenuSession(RegionSettings.Define);
    Field Net(string name) => network.Find("network/" + name)!;
    void Set(string name, bool value) => network.Edit("network/" + name, value.ToString());
    void Required(bool value, params string[] sources)
    {
        var n = Net("enabled");
        Check(bool.Parse(n.DisplayValue) == value && n.IsReadOnly == (sources.Length > 0) &&
              n.RequiredBy.Order().SequenceEqual(sources.Select(s => "network/" + s).Order()),
              $"effective network={value}, sources=[{string.Join(",", sources)}]");
    }
    Set("enabled", true);
    Set("upload", true);
    Set("diagnostics", true);
    Required(true, "upload", "diagnostics");
    Set("diagnostics", false);
    Required(true, "upload");
    Set("upload", false);
    Required(true);
    Set("enabled", false);
    Set("upload", true);
    Set("diagnostics", true);
    network.Save(saved);
    network.ExportEffective(exported);
    var sel = JsonNode.Parse(File.ReadAllText(saved))!["selections"]!;
    var eff = JsonNode.Parse(File.ReadAllText(exported))!;
    Check(!bool.Parse(sel["network/enabled"]!.ToString()) && bool.Parse(eff["network/enabled"]!.ToString()) &&
          eff["network/timeout"]!.ToString() == "30" && !Net("timeout").IsVisible && Net("timeout").IsActive,
          "saved request remains false; effective network true and hidden active timeout 30 exported");
    var loaded = new MenuSession(RegionSettings.Define);
    loaded.Load(saved);
    Check(!bool.Parse(loaded.Find("network/enabled")!.UserValue!) && loaded.Find("network/enabled")!.RequiredBy.Count == 2,
          "loading user intent reconstructs both independent requirements");
    Set("upload", false);
    Required(true, "diagnostics");
    Set("diagnostics", false);
    Required(false);
    network.ExportEffective(exported);
    Check(JsonNode.Parse(File.ReadAllText(exported))!["network/timeout"] == null && !Net("timeout").IsActive,
          "inactive timeout excluded from export");

    foreach (IItem item in new IItem[] { number, choice, child })
    {
        item.IsVisible = false;
        item.IsActive = false;
        item.IsReadOnly = true;
        Check(!item.IsVisible && !item.IsActive && item.IsReadOnly, $"local three states {item.GetType().Name}");
        item.IsVisible = true;
        item.IsActive = true;
        item.IsReadOnly = false;
    }
    number.IsReadOnly = true;
    choice.IsActive = false;
    parent.IsReadOnly = true;
    parent.IsActive = false;
    Check(Get("parent/child/number").IsReadOnly && !Get("parent/child/number").IsActive &&
          Get("parent/child/choice").IsReadOnly && !Get("parent/child/choice").IsActive, "ancestor forces both descendant states");
    parent.IsReadOnly = false;
    parent.IsActive = true;
    Check(Get("parent/child/number").IsReadOnly && Get("parent/child/number").IsActive &&
          !Get("parent/child/choice").IsReadOnly && !Get("parent/child/choice").IsActive, "lifting ancestor restores each descendant's local state");
    number.IsReadOnly = false;
    choice.IsActive = true;
    parent.IsVisible = false;
    probe.ExportEffective(exported);
    JsonNode Effective() => JsonNode.Parse(File.ReadAllText(exported))!;
    Check(!Get("parent/child/number").IsVisible && Effective()["parent/child/number"] != null &&
          Effective()["parent/child/choice"]!.ToString() == "a", "hidden active number and stable choice key are exported");
    parent.IsVisible = true;
    echo = true;
    probe.Edit("parent/child/number", "9");
    Check(runs == 1 && number.Value == 9, "same-value writeback inside Changed converges after one notification");
    probe.Edit("parent/child/number", "9");
    Check(runs == 1, "same user value produces no second notification");
    probe.Save(saved);
    probe.ExportEffective(exported);
    var originalSelection = File.ReadAllBytes(saved);
    var originalEffective = File.ReadAllBytes(exported);
    try { probe.Edit("cycle/trigger", "true"); throw new Exception("Bad cycle accepted"); }
    catch (ConfigCycleException error)
    {
        Console.WriteLine("cycle chain: " + error.Message);
        Check(error.Message.Contains("cycle/a") && error.Message.Contains("cycle/b"), "cycle error names both participating stable paths");
    }
    probe.Save(snapshot);
    Check(!trigger.Value && !a.Value && !b.Value && result.Value == 1 && number.IsVisible &&
          originalSelection.SequenceEqual(File.ReadAllBytes(saved)) && originalSelection.SequenceEqual(File.ReadAllBytes(snapshot)),
          "cycle restores source values, derived value, visibility, user selections and saved file");
    probe.ExportEffective(snapshot);
    Check(originalEffective.SequenceEqual(File.ReadAllBytes(snapshot)), "effective export identical after failed transaction");
    probe.Edit("parent/child/number", "12");
    Check(number.Value == 12, "another edit succeeds after rejected cycle");
}
finally { Directory.Delete(temp, true); }
