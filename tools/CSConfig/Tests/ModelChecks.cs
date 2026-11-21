#:project ../Model/CSConfig.Model.csproj
using Nuttx.CSConfig;

// Run with .NET 10: dotnet run --file ModelChecks.cs
var schema = new ConfigSchema();
schema.Tristate("CONFIG_DRIVER", "y", "CONFIG_BUS");
schema.Tristate("CONFIG_BUS", "m");
schema.Bool("CONFIG_TRACE");
schema.Int("CONFIG_DEPTH", 4, "CONFIG_TRACE");
schema.Hex("CONFIG_MASK", 15);
schema.String("CONFIG_PATH", "a/b");
schema.Choice("Clock", "CONFIG_RC", ["CONFIG_RC", "CONFIG_PLL"]);
schema.Bool("CONFIG_TUNE", true, "CONFIG_PLL");

var empty = new Dictionary<string, string>();
var defaults = schema.Evaluate(empty).ToDictionary(v => v.Name, v => v.Value);
Check(defaults["CONFIG_DRIVER"] == "m" && defaults["CONFIG_DEPTH"] is null);
Check(defaults["CONFIG_RC"] == "y" && defaults["CONFIG_TUNE"] is null);
Check(defaults["CONFIG_MASK"] == "0xF" && defaults["CONFIG_PATH"] == "a/b");

var edited = schema.Evaluate(new Dictionary<string, string>
{
    ["CONFIG_TRACE"] = "y", ["CONFIG_DEPTH"] = "-09", ["CONFIG_MASK"] = "ff",
    ["CONFIG_PATH"] = "", ["Clock"] = "CONFIG_PLL"
}).ToDictionary(v => v.Name, v => v.Value);
Check(edited["CONFIG_DEPTH"] == "-9" && edited["CONFIG_MASK"] == "0xFF");
Check(edited["CONFIG_PATH"] == "" && edited["CONFIG_RC"] == "n");
Check(edited["CONFIG_PLL"] == "y" && edited["CONFIG_TUNE"] == "y");
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["CONFIG_DRIVER"] = "y" }));
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["CONFIG_DEPTH"] = "1" }));
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["CONFIG_MASK"] = "0xgg" }));
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["CONFIG_PLL"] = "y" }));
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["Clock"] = "CONFIG_UNKNOWN" }));
Reject(() => schema.Evaluate(new Dictionary<string, string> { ["CONFIG_UNKNOWN"] = "n" }));

var cycle = new ConfigSchema();
cycle.Bool("CONFIG_A", true, "CONFIG_B");
cycle.Bool("CONFIG_B", true, "CONFIG_A");
Reject(() => cycle.Evaluate(empty));

static void Check(bool condition)
{
    if (!condition) throw new InvalidOperationException("Unexpected resolved configuration.");
}

static void Reject(Action action)
{
    try { action(); }
    catch (ArgumentException) { return; }
    throw new InvalidOperationException("Expected invalid configuration to be rejected.");
}
