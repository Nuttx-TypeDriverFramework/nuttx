using Nuttx.CSConfig;
using System.Text.RegularExpressions;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    readonly Dictionary<string,string> external = new(StringComparer.Ordinal), externalRaw = new(StringComparer.Ordinal);
    string identity = "csconfig/converted";
    readonly Dictionary<string,string> baseline = new(StringComparer.Ordinal);
    public IReadOnlyList<ConfigNode> UnreachableDeclarations { get; private set; } = [];

    void ReadUnreachable()
    {
        var catalog = new List<ConfigNode>();
        foreach (string path in UnreachableSources)
        {
            ConfigNode? current = null;
            var groups = new Stack<ConfigNode?>();
            foreach (var s in ReadDeclarations(path))
            {
                if (s.Keyword == "live")
                {
                    var session = new global::CSConfig.AuthoringDemo.MenuSession(s.Content!.Define);
                    foreach (var field in session.Fields)
                    {
                        var item = session.NodeFor(field.Key);
                        catalog.Add(new ConfigNode("config", field.Key[(field.Key.LastIndexOf('/') + 1)..], field.Label, item.SourceFile, item.SourceLine, null)
                        {
                            Type = NativeType(field, item.State.Value), Help = item.Item!.Help,
                            Reason = "Not sourced by this profile", CsLine = item.SourceLine
                        });
                    }
                    current = null;
                }
                else if (s.Keyword == "choice")
                {
                    current = s.ChoiceKey == null ? null : new ConfigNode("choice",s.Text,"",path,s.Line,null)
                        { ChoiceKey = s.ChoiceKey, Reason = "Not sourced by this profile", CsLine = s.CsLine };
                    groups.Push(current);
                    if (current != null) catalog.Add(current);
                }
                else if (s.Keyword == "endchoice") { groups.Pop(); current = null; }
                else if (s.Keyword == "candidate" && groups.TryPeek(out var group) && group != null)
                {
                    current = new ConfigNode("candidate",s.Text,"",path,s.Line,group)
                        { Choice = group, Reason = group.Reason, CsLine = s.CsLine };
                    group.Candidates.Add(current);
                }
                else if (s.Keyword is "config" or "menuconfig")
                {
                    current = new ConfigNode(s.Keyword, s.Text, "", path, s.Line, null) { Reason = "Not sourced by this profile", CsLine = s.CsLine };
                    catalog.Add(current);
                }
                else if (s.Keyword is "if" or "menu" or "choice" or "comment" or "include" or "mount" or "endif" or "endmenu" or "endchoice")
                    current = null;
                else if (current != null)
                {
                    if (s.Keyword is "bool" or "boolean" or "tristate" or "int" or "hex" or "string" or "prompt")
                    {
                        if (s.Keyword != "prompt") current.Type = s.Keyword;
                        if (s.Text != null) current.Prompt = s.Text;
                    }
                    else if (s.Keyword == "help") current.Help = s.Text!;
                }
            }
        }
        UnreachableDeclarations = catalog;
    }

    void ReadBaseline(string path)
    {
        foreach (string line in File.ReadLines(path))
        {
            if (boardIdentity != null && line.TrimStart().StartsWith("#include", StringComparison.Ordinal))
                throw new InvalidDataException($"This defconfig uses #include and needs preprocessing: {path}");
            string name, raw;
            if (line.StartsWith("# CONFIG_") && line.EndsWith(" is not set")) { name = line[9..^11]; raw = "n"; }
            else if (line.StartsWith("CONFIG_") && line.IndexOf('=') is int eq && eq > 7) { name = line[7..eq]; raw = line[(eq+1)..]; }
            else continue;
            if (!baseline.TryAdd(name,raw)) throw new InvalidDataException($"Duplicate baseline setting {name}");
            string value = raw.Length >= 2 && raw[0] == '"' && raw[^1] == '"' ?
                Regex.Replace(raw[1..^1], @"\\(.)", "$1") : raw;
            if (name == "BASE_DEFCONFIG" && value.Length != 0) identity = value;
            if (!symbols.TryGetValue(name,out var defs))
            {
                external.Add(name,value);
                externalRaw.Add(name,raw);
                continue;
            }
            requested[name] = value;
            if (value == "y")
                foreach (var n in defs)
                    if (n.Choice != null) picked[n.Choice] = name;
        }
        if (boardIdentity != null) requested["BASE_DEFCONFIG"] = boardIdentity;
        if (boardIdentity == null && string.IsNullOrEmpty(requested.GetValueOrDefault("BASE_DEFCONFIG")))
        {
            string header = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(path))!, "include", "nuttx", "config.h");
            const string prefix = "#define CONFIG_BASE_DEFCONFIG ";
            if (File.Exists(header))
            {
                string? literal = File.ReadLines(header).FirstOrDefault(x => x.StartsWith(prefix))?[prefix.Length..];
                if (literal is { Length: > 2 } && literal[0] == '"' && literal[^1] == '"')
                    identity = Regex.Replace(literal[1..^1], @"\\(.)", "$1");
            }
        }
        if (external.Count > 0) diagnostics.Add($"{external.Count} external baseline symbols are carried through without C# declarations.");
    }

    Dictionary<string,string> Settings()
    {
        var settings = new Dictionary<string,string>(externalRaw,StringComparer.Ordinal);
        foreach (var name in symbols.Keys)
        {
            var result = EffectiveSymbol(name);
            if (!result.Emitted) continue;
            string value = result.Value;
            if (symbols[name].Any(n => n.Type is "string" or "choice")) value = "\"" + Escape(value) + "\"";
            settings[name] = value;
        }
        return settings;
    }

    void CheckBaseline()
    {
        var actual = Settings();
        // A defconfig supplies overrides. A resolved .config specifies the entire result.
        var expectedKeys = boardIdentity == null ? baseline.Keys.Union(actual.Keys) : baseline.Keys;
        var differences = expectedKeys
            .Where(n => n != "BASE_DEFCONFIG" && !Equivalent(n, actual.GetValueOrDefault(n,"n"), baseline.GetValueOrDefault(n,"n")))
            .ToArray();
        if (differences.Length == 0) return;
        var examples = differences.OrderByDescending(n => n is "ARCH_CHIP" or "ARCH_BOARD").Take(5)
            .Select(n => $"CONFIG_{n}: {baseline.GetValueOrDefault(n,"n")} -> {actual.GetValueOrDefault(n,"n")}");
        throw new InvalidDataException($"Current C# profile cannot reproduce this baseline ({differences.Length} differences). " + string.Join(", ", examples));
    }

    bool Equivalent(string name, string a, string b) => a == b ||
        symbols.TryGetValue(name, out var defs) && defs.Any(n => n.Type is "hex" or "int")
        && RuleContext.Numeric(a, out var av) && RuleContext.Numeric(b, out var bv) && av == bv;

    public void ExportHeader(string path) => ExportHeader(path, null);

    public void ExportHeader(string path, string? resolvedConfig)
    {
        var settings = Settings();
        if (boardIdentity == H723UartProfile)
        {
            const string guard = "ICS_H723_UART_CONFIG_H";
            var lines = new List<string> { $"#ifndef {guard}", $"#define {guard}" };
            foreach (string name in new[] { "OS_DMA", "OS_UART" })
                if (settings.GetValueOrDefault(name) == "y") lines.Add($"#define CONFIG_{name} 1");
            lines.Add("#endif");
            Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path))!);
            WriteAtomically(path, string.Join("\n", lines) + "\n");
            return;
        }
        bool changed = baseline.Count > 0 && settings.Keys.Union(baseline.Keys).Any(n =>
            n != "BASE_DEFCONFIG" && !Equivalent(n, settings.GetValueOrDefault(n,"n"), baseline.GetValueOrDefault(n,"n")));
        string board = boardIdentity ?? (symbols.ContainsKey("BASE_DEFCONFIG") ? ReadSymbol("BASE_DEFCONFIG") : identity);
        if (board.Length == 0) board = identity;
        if (changed && !board.EndsWith("-dirty")) board += "-dirty";
        ConfigPublication.ExportHeader(settings.Where(p => p.Value != "n" && p.Value.Length != 0)
            .Select(p => $"CONFIG_{p.Key}={p.Value}"), path, Escape(board), resolvedConfig);
    }
    static string Escape(string text) => text.Replace("\\","\\\\").Replace("\"","\\\"");
}
