using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    readonly Dictionary<string, string> external = new(StringComparer.Ordinal), externalRaw = new(StringComparer.Ordinal);
    string identity = "csconfig/converted";
    readonly Dictionary<string, string> baseline = new(StringComparer.Ordinal);
    public IReadOnlyList<ConfigNode> UnreachableDeclarations { get; private set; } = [];

    public static Dictionary<string, string> ReadSelections(string path)
    {
        using var document = JsonDocument.Parse(File.ReadAllBytes(path));
        var entries = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var property in document.RootElement.EnumerateObject())
        {
            if (property.Value.ValueKind != JsonValueKind.String || !entries.TryAdd(property.Name, property.Value.GetString()!))
                throw new FormatException($"Expected one string value per setting: {property.Name}");
        }
        return entries;
    }

    void ReadUnreachable()
    {
        var catalog = new List<ConfigNode>();
        foreach (string path in UnreachableSources)
        {
            ConfigNode? current = null;
            var groups = new Stack<ConfigNode?>();
            foreach (var s in ReadDeclarations(path))
            {
                if (s.Keyword == "choice")
                {
                    current = s.ChoiceKey == null ? null : new ConfigNode("choice", s.Text, "", path, s.Line, null)
                        { ChoiceKey = s.ChoiceKey, Reason = "Not sourced by this profile", CsLine = s.CsLine };
                    groups.Push(current);
                    if (current != null) catalog.Add(current);
                }
                else if (s.Keyword == "endchoice") { groups.Pop(); current = null; }
                else if (s.Keyword == "candidate" && groups.TryPeek(out var group) && group != null)
                {
                    current = new ConfigNode("candidate", s.Text, "", path, s.Line, group)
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

    static string DecodeValue(string raw) => raw.Length >= 2 && raw[0] == '"' && raw[^1] == '"'
        ? Regex.Replace(raw[1..^1], @"\\(.)", "$1") : raw;

    void ApplyBaseline(IReadOnlyDictionary<string, string> baselineSettings,
        IReadOnlyDictionary<string, string>? baselineRawSettings)
    {
        foreach (var (name, raw) in baselineRawSettings ?? baselineSettings)
            baseline[name] = raw;

        foreach (var (name, val) in baselineSettings)
        {
            string raw = baselineRawSettings != null && baselineRawSettings.TryGetValue(name, out var r) ? r : val;
            string value = baselineRawSettings != null ? val : DecodeValue(raw);
            if (SymbolFormat.IdentitySymbol != null && name == SymbolFormat.IdentitySymbol && value.Length != 0)
                identity = value;
            if (!symbols.TryGetValue(name, out var defs))
            {
                external[name] = value;
                externalRaw[name] = raw;
                continue;
            }
            requested[name] = value;
            if (value == "y")
                foreach (var n in defs)
                    if (n.Choice != null) picked[n.Choice] = name;
        }
        if (profileIdentity != null && SymbolFormat.IdentitySymbol != null)
            requested[SymbolFormat.IdentitySymbol] = profileIdentity;
        if (external.Count > 0)
            diagnostics.Add($"{external.Count} external baseline symbols are carried through without C# declarations.");
    }

    Dictionary<string, string> Settings()
    {
        var settings = new Dictionary<string, string>(externalRaw, StringComparer.Ordinal);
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
        var expectedKeys = profileIdentity == null ? baseline.Keys.Union(actual.Keys) : baseline.Keys;
        string? idSym = SymbolFormat.IdentitySymbol;
        var differences = expectedKeys
            .Where(n => (idSym == null || n != idSym)
                && !(HardwareFacts != null && symbols.ContainsKey(n) && EffectiveSymbol(n).Origin is "computed" or "rule" or "inactive")
                && !Equivalent(n, actual.GetValueOrDefault(n, "n"), baseline.GetValueOrDefault(n, "n")))
            .ToArray();
        if (differences.Length == 0) return;
        var examples = differences.Take(5)
            .Select(n => $"{SymbolFormat.FormatSymbol(n)}: {baseline.GetValueOrDefault(n, "n")} -> {actual.GetValueOrDefault(n, "n")}");
        throw new InvalidDataException($"Current C# profile cannot reproduce this baseline ({differences.Length} differences). " + string.Join(", ", examples));
    }

    bool Equivalent(string name, string a, string b) => a == b ||
        symbols.TryGetValue(name, out var defs) && defs.Any(n => n.Type is "hex" or "int")
        && RuleContext.Numeric(a, out var av) && RuleContext.Numeric(b, out var bv) && av == bv;

    Dictionary<string, string> ResolvedSettings(Dictionary<string, string> settings)
    {
        if (SymbolFormat.IdentitySymbol is not { } idSym)
            return settings;

        bool changed = baseline.Count > 0 && settings.Keys.Union(baseline.Keys).Any(n =>
            n != idSym && !Equivalent(n, settings.GetValueOrDefault(n, "n"), baseline.GetValueOrDefault(n, "n")));
        string board = profileIdentity ?? (symbols.ContainsKey(idSym) ? ReadSymbol(idSym) : identity);
        if (board.Length == 0) board = identity;
        if (changed && !board.EndsWith("-dirty", StringComparison.Ordinal)) board += "-dirty";
        settings[idSym] = "\"" + Escape(board) + "\"";
        return settings;
    }

    public void ExportHeader(string path)
    {
        var settings = ResolvedSettings(Settings());
        var sb = new StringBuilder(settings.Count * 36 + 128);
        sb.Append("/* Auto-generated configuration header. Do not edit. */\n\n");
        sb.Append("#ifndef CSCONFIG_EXPORTED_H\n");
        sb.Append("#define CSCONFIG_EXPORTED_H\n\n");
        foreach (var (key, val) in settings.OrderBy(p => p.Key, StringComparer.Ordinal))
        {
            if (val.Length == 0) continue;
            string macro = SymbolFormat.FormatSymbol(key);
            if (val == "y")
                sb.Append("#define ").Append(macro).Append(" 1\n");
            else if (val == "m")
                sb.Append("#define ").Append(macro).Append(" 2\n");
            else if (val == "n")
                sb.Append("#undef ").Append(macro).Append('\n');
            else
                sb.Append("#define ").Append(macro).Append(' ').Append(val).Append('\n');
        }
        sb.Append("\n#endif /* CSCONFIG_EXPORTED_H */\n");
        WriteIfChangedAtomically(path, sb.ToString());
    }

    public IReadOnlyDictionary<string, string> EvaluateSettings() => ResolvedSettings(Settings());

    public bool AreValuesEquivalent(string symbolName, string a, string b) => Equivalent(symbolName, a, b);

    public string ReadSymbolValue(string name) => ReadSymbol(name);

    public bool TryGetSymbolState(string name, out string value, out bool emitted, out string origin)
    {
        if (!symbols.ContainsKey(name))
        {
            value = "";
            emitted = false;
            origin = "";
            return false;
        }
        var state = EffectiveSymbol(name);
        value = state.Value;
        emitted = state.Emitted;
        origin = state.Origin;
        return true;
    }

    public bool HasSymbol(string name) => symbols.ContainsKey(name);

    public bool HasBaseline => baseline.Count > 0;

    public IReadOnlyDictionary<string, string> BaselineValues => baseline;

    public string DefaultIdentity => identity;

    public void CaptureDefaultsAsBaseline()
    {
        baseline.Clear();
        foreach (var pair in Settings())
            baseline.Add(pair.Key, pair.Value);
    }

    static string Escape(string text) => text.Replace("\\", "\\\\").Replace("\"", "\\\"");
}
