#:project ../Core/CSConfig.AuthoringDemo.Core.csproj
using CSConfig.AuthoringDemo;
using System.Diagnostics;

void Expect(bool ok, string message)
{
    if (!ok) throw new InvalidOperationException(message);
}
var calls = new Dictionary<string, int>();
T Run<T>(string path, Func<T> read)
{
    calls[path] = calls.GetValueOrDefault(path) + 1;
    return read();
}
void ExpectCalls(params string[] keys)
{
    Console.WriteLine("callbacks " + string.Join(", ", calls.Select(entry => $"{entry.Key}={entry.Value}")));
    Expect(calls.Count == keys.Length && keys.All(key => calls.GetValueOrDefault(key) == 1),
        $"Expected one call each to [{string.Join(", ", keys)}].");
    calls.Clear();
}

Candidate<int>[] items = [new("first", "一", 10), new("second", "二", 20)];
int[] scaleCalls = new int[8192];
var probe = new MenuSession(menu =>
{
    for (int group = 0; group < 64; group++)
    {
        int start = group * 128;
        menu.Menu($"group{group}", $"Group {group}", scope =>
        {
            var source = scope.Config<int>("input", "Input", 0);
            for (int slot = 0; slot < 128; slot++)
            {
                int index = start + slot;
                scope.Computed($"leaf{slot}", $"Leaf {slot}", () =>
                {
                    scaleCalls[index]++;
                    return source.Value + index;
                });
            }
        });
    }
    var limit = menu.Config<int>("limit", "候选数量", 2);
    var independent = menu.Config<int>("other", "其他输入", 9);
    var choice = menu.Choice<int>("choice", "选择",
        () => Run("items", () => items.Take(limit.Value).ToArray()), "second");
    menu.Computed("readback", "两倍值",
        () => Run("readback", () => choice.HasValue ? 2 * choice.Value : 0));
    menu.Computed("conditional", "切换依赖",
        () => Run("conditional", () => limit.Value == 2 ? independent.Value : -1));
    menu.Computed("unrelated", "无关计算",
        () => Run("unrelated", () => independent.Value + 1));
});
Expect(scaleCalls.All(count => count == 1), "All 8192 independent callbacks must actually run at initialization.");
Array.Clear(scaleCalls);
string Readback() => probe.Find("readback")!.DisplayValue;
ExpectCalls("items", "readback", "conditional", "unrelated");
Expect(Readback() == "40", "Default choice readback.");
probe.Edit("choice", "first");
Expect(Readback() == "20", "Typed selected value.");
ExpectCalls("items", "readback");
probe.Edit("limit", "1");
Expect(probe.Find("choice")!.SelectedKey == "first" && Readback() == "20", "Retain overlapping selection.");
Expect(calls.GetValueOrDefault("items") == 1 && calls.GetValueOrDefault("conditional") == 1 &&
       !calls.ContainsKey("unrelated"), "Updating candidates evaluated unrelated callbacks.");
Console.WriteLine("overlap " + string.Join(", ", calls.Select(e => $"{e.Key}={e.Value}")));
calls.Clear();
probe.Edit("other", "11");
ExpectCalls("unrelated");
probe.Edit("limit", "0");
Expect(Readback() == "0" && probe.Find("choice")!.SelectedKey == null, "Empty choice.");
ExpectCalls("items", "readback", "conditional");
probe.Edit("limit", "2");
Expect(Readback() == "40", "Restore declared default.");
ExpectCalls("items", "readback", "conditional");
probe.Edit("other", "12");
ExpectCalls("conditional", "unrelated");
try
{
    probe.Edit("choice", "missing");
    throw new InvalidOperationException("Unknown choice accepted.");
}
catch (ArgumentException) { }
Expect(Readback() == "40", "Keep previous state after rejected edit.");
ExpectCalls();

Expect(scaleCalls.All(n => n == 0), "Editing dynamic choices touched an unrelated scale callback.");
probe.Edit("group37/input", "50");
for (int i = 0; i < scaleCalls.Length; i++)
    Expect(scaleCalls[i] == (i / 128 == 37 ? 1 : 0), $"Unexpected execution count {scaleCalls[i]} at {i}.");
Expect(probe.Find("group37/leaf127")!.DisplayValue == (37 * 128 + 127 + 50).ToString(), "Scale leaf value.");
Console.WriteLine("Independent callback counters: initialized 8192/8192 once; choice edits 0/8192; group37/input ran group37/leaf0..127 once each, other 8064 callbacks zero.");

var clock = Stopwatch.StartNew();
var basic = new MenuSession(RegionSettings.Define);
Expect(basic.Menus.Select(menu => menu.Key).SequenceEqual(["network", "debug", "region", "transport", "cycles"]) &&
       basic.Find("bulk0/value0") == null, "The default app must contain only the default authoring menus.");
Expect(basic.Find("transport/serial/fixed/value") != null, "Nested selected objects must expand by default.");
Console.WriteLine($"default menus={string.Join(",", basic.Menus.Select(menu => menu.Key))} fields={basic.FieldCount}");
clock.Restart();
var sample = new MenuSession(ScaleSettings.Define);
clock.Stop();
Console.WriteLine($"sample initial fields={sample.FieldCount} elapsed={clock.Elapsed.TotalMilliseconds:F3}ms");
Expect(sample.FieldCount > 8192, "Missing scale workload.");
string Value(string path) => sample.Find(path)?.DisplayValue ?? throw new Exception($"Missing {path}.");
void Edit(string path, string raw)
{
    clock.Restart();
    sample.Edit(path, raw);
    clock.Stop();
    var update = sample.LastUpdate;
    Console.WriteLine($"edit {path}={raw} elapsed={clock.Elapsed.TotalMilliseconds:F3}ms evaluated({update.Evaluated.Count})=[{string.Join(",", update.Evaluated)}] changed=[{string.Join(",", update.Changed)}]");
    if (!path.StartsWith("bulk"))
        Expect(!update.Evaluated.Any(key => key.StartsWith("bulk")), "Unrelated bulk callbacks ran.");
}
string[] ExpectedBulk(int group) => Enumerable.Range(0, 128).Select(i => $"bulk{group}/value{i}").ToArray();
for (var group = 0; group < 64; group++)
    foreach (var i in Enumerable.Range(0, 128))
        Expect(sample.Find($"bulk{group}/value{i}") != null, $"Missing real scale field {group}/{i}.");
string oldValue = Value("bulk42/value127");
Edit("bulk42/value0", "301");
Expect(sample.LastUpdate.Evaluated.Count == 128 && new HashSet<string>(sample.LastUpdate.Evaluated).SetEquals(ExpectedBulk(42)) &&
       oldValue != Value("bulk42/value127"), "Bulk edit should run the input and exactly 127 sibling calculations.");
Edit("region/city", "shanghai");
Edit("region/country", "jp");
Expect(sample.Find("region/city")!.SelectedKey == "tokyo" && Value("region/cityCode") == "Tokyo",
       "Country → city → selected city code.");
Expect(Value("transport/serial/fixed/regionalSize") == "10", "Cross-menu nested subscriber.");
Edit("transport/serial/framing", "delimited");
Expect(sample.Find("transport/serial/fixed/regionalSize") == null && Value("transport/serial/delimited/regionalSize") == "12",
       "Rebind nested branch.");
Edit("region/country", "cn");
Expect(Value("transport/serial/delimited/regionalSize") == "11" &&
       !sample.LastUpdate.Evaluated.Any(key => key.StartsWith("transport/serial/fixed/")), "Detached hidden nested subscriber.");
Edit("transport/profile", "network");
Edit("region/country", "jp");
Expect(!sample.LastUpdate.Evaluated.Any(key => key.StartsWith("transport/serial/")), "Detached hidden menu.");
Edit("transport/profile", "serial");
Expect(Value("transport/serial/delimited/regionalSize") == "12", "Recreate current nested branch.");
Console.WriteLine("PASS typed choices, dynamic subscriptions, nested branches and 8192 scale fields.");
