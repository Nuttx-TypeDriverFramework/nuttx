#:property PublishAot=false
#:project ../Core/CSConfig.AuthoringDemo.Core.csproj
using CSConfig.AuthoringDemo;

var seen = new List<string>();
var snapshots = new List<string>();
Config<bool> enabled = null!;
Config<int> level = null!, limit = null!, doubled = null!;
Choice<int> choice = null!;
IItem parent = null!;
Config<bool> attach = null!;
int expected = 0;


void Require(bool ok, string message)
{
    if (!ok) throw new Exception(message);
}
void Observe(IItem item, string name)
{
    item.Changed += (sender, _) =>
    {
        Require(ReferenceEquals(sender, item), $"Wrong sender for {name}");
        seen.Add(name);
        if (name is "limit" or "choice") snapshots.Add($"{name}:{limit.Value}/{choice.Count}/{choice.Value}");
    };
}
void Events(string step, params string[] names)
{
    Console.WriteLine($"{step} -> [{string.Join(", ", seen)}]");
    Require(seen.Count == names.Length && names.Order().SequenceEqual(seen.Order()),
            $"Expected [{string.Join(", ", names)}] at {step}");
    seen.Clear();
    expected++;
}
var session = new MenuSession(root =>
{
    parent = root.Menu("parent", "Menu", menu =>
    {
        enabled = menu.Config("enabled", "Enabled", false);
        level = menu.Config("level", "Level", 1);
        level.IsVisible = enabled.Value;
        Observe(enabled, "enabled");
        Observe(level, "level");
        enabled.Changed += (_, _) => level.IsVisible = enabled.Value;
        limit = menu.Config("limit", "Limit", 2);
        var payload = menu.Config<int>("payload", "Second value", 22);
        choice = menu.Choice<int>("choice", "Choice", () =>
        {
            Candidate<int>[] options = [new("first", "A", 11), new("second", "B", payload.Value)];
            return options.Take(limit.Value).ToArray();
        });
        Observe(limit, "limit");
        Observe(choice, "choice");
        attach = menu.Config("attach", "Attach", false);
        Observe(attach, "attach");
        menu.Branch("conditional", branch =>
        {
            if (attach.Value) branch.Config<int>("extra", "Extra", 7);
        });
        var nested = menu.Menu("nested", "Nested", nested =>
        {
            var value = nested.Config<int>("value", "Value", 1);
            doubled = nested.Computed("doubled", "Doubled", () => value.Value * 2);
            Observe(value, "deep");
            Observe(doubled, "doubled");
        });
        Observe(nested, "nested");
    });
    Observe(parent, "parent");
});
Events("initial");
Require(!session.Find("parent/level")!.IsVisible && level.Value == 1, "Initial visibility/value.");
session.Edit("parent/enabled", "true");
Require(seen.SequenceEqual(["enabled", "level"]), "Enabled must notify before the visibility it changes.");
Events("enable", "enabled", "level");
session.Edit("parent/enabled", "True");
Events("same enabled");
session.Edit("parent/level", "7");
Events("level edit", "level");
session.Edit("parent/enabled", "false");
Events("disable", "enabled", "level");
Require(level.Value == 7 && !session.Find("parent/level")!.IsVisible, "Hidden value lost.");
session.Edit("parent/payload", "222");
Require(choice.Value == 11 && choice.Count == 2, "Changing an unselected payload should preserve the current choice.");
Events("same keys/labels and selected value; second payload 22 -> 222", "choice");
session.Edit("parent/choice", "second");
Require(choice.Value == 222, "Selected typed payload.");
Events("select second", "choice");
session.Edit("parent/choice", "second");
Events("same selected key and identical list");
session.Edit("parent/choice", "first");
Events("select first", "choice");
snapshots.Clear();
session.Edit("parent/limit", "1");
Require(seen.SequenceEqual(["limit", "choice"]) && snapshots.SequenceEqual(["limit:1/1/11", "choice:1/1/11"]),
        "A source callback must see the settled dependent option list; the choice must follow its source.");
Console.WriteLine("observer snapshots: " + string.Join(", ", snapshots));
Events("same selected A, options 2 -> 1", "limit", "choice");
session.Edit("parent/nested/value", "4");
Require(seen.SequenceEqual(["deep", "doubled"]) && doubled.Value == 8, "Source/computed order.");
Events("deep leaf edit", "deep", "doubled");
session.Edit("parent/attach", "true");
Require(session.Find("parent/extra") != null, "Direct child was not added.");
Events("add direct child", "attach", "parent");
session.Edit("parent/attach", "false");
Require(session.Find("parent/extra") == null, "Direct child was not removed.");
Events("remove direct child", "attach", "parent");
parent.IsVisible = false;
Require(!session.Find("parent/enabled")!.IsVisible, "Ancestor visibility not applied.");
Events("hide menu itself", "parent");
parent.IsVisible = false;
Events("same menu state");
parent.IsVisible = true;
Events("show menu itself", "parent");

string path = Path.GetTempFileName();
try
{
    session.Save(path);
    session.Edit("parent/enabled", "true");
    Events("enable before load", "enabled", "level");
    session.Edit("parent/level", "91");
    Events("edit before load", "level");
    session.Load(path);
    Require(level.Value == 7 && !session.Find("parent/level")!.IsVisible, "Load must restore hidden value and visibility.");
    Events("load saved disabled and level", "enabled", "level");
    session.Load(path);
    Events("repeat identical load");
    File.WriteAllText(path, """{"formatVersion":1,"selections":{"parent/enabled":"true","parent/level":"oops"}}""");
    try { session.Load(path); throw new Exception("Bad load accepted."); } catch (FormatException) { }
    Events("rejected load");
    Require(level.Value == 7 && !enabled.Value, "Failed load changed state.");
    session.Edit("parent/enabled", "true");
    Events("show restored value", "enabled", "level");
    Require(level.IsVisible && level.Value == 7, "Showing restored value failed.");
}
finally { File.Delete(path); }
Console.WriteLine($"PASS {expected} event batches.");
