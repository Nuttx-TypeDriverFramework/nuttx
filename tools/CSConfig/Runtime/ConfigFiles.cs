using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    private static readonly Regex IncludePattern = new(@"^#include\s+(?:""([^""]+)""|<([^>]+)>)\s*$", RegexOptions.Compiled);

    private static readonly HashSet<string> DequoteList = new(StringComparer.Ordinal)
    {
        "CONFIG_DEBUG_OPTLEVEL",
        "CONFIG_EXECFUNCS_NSYMBOLS_VAR",
        "CONFIG_EXECFUNCS_SYMTAB_ARRAY",
        "CONFIG_INIT_ARGS",
        "CONFIG_INIT_SYMTAB",
        "CONFIG_INIT_NEXPORTS",
        "CONFIG_INIT_ENTRYPOINT",
        "CONFIG_LIBC_ELF_SYMTAB_ARRAY",
        "CONFIG_LIBC_ELF_NSYMBOLS_VAR",
        "CONFIG_PASS1_BUILDIR",
        "CONFIG_PASS1_TARGET",
        "CONFIG_PASS1_OBJECT",
        "CONFIG_TTY_LAUNCH_ENTRYPOINT",
        "CONFIG_TTY_LAUNCH_ARGS",
        "CONFIG_BOARD_MEMORY_RANGE",
        "CONFIG_FAKE_AUDIO_DEVICE_PARAMS",
        "CONFIG_NXWM_BACKGROUND_IMAGE",
        "CONFIG_NXWM_CALIBRATION_ICON",
        "CONFIG_NXWM_HEXCALCULATOR_ICON",
        "CONFIG_NXWM_MINIMIZE_BITMAP",
        "CONFIG_NXWM_NXTERM_ICON",
        "CONFIG_NXWM_STARTWINDOW_ICON",
        "CONFIG_NXWM_STOP_BITMAP",
        "CONFIG_NSH_SYMTAB_ARRAYNAME",
        "CONFIG_NSH_SYMTAB_COUNTNAME"
    };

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

    static bool TryReadSetting(string line, out string name, out string raw)
    {
        if (line.StartsWith("# CONFIG_", StringComparison.Ordinal) && line.EndsWith(" is not set", StringComparison.Ordinal))
        {
            name = line[9..^11]; raw = "n"; return name.Length > 0;
        }
        if (line.StartsWith("CONFIG_", StringComparison.Ordinal) && line.IndexOf('=') is int eq && eq > 7)
        {
            name = line[7..eq]; raw = line[(eq + 1)..]; return true;
        }
        name = raw = "";
        return false;
    }

    static string DecodeValue(string raw) => raw.Length >= 2 && raw[0] == '"' && raw[^1] == '"'
        ? Regex.Replace(raw[1..^1], @"\\(.)", "$1") : raw;

    void ReadBaseline(string path)
    {
        string rootFile = Path.GetFullPath(path);
        string rootDir = Path.GetDirectoryName(rootFile)!;
        var active = new HashSet<string>(OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal) { rootFile };

        void ReadRecursive(string currentFile)
        {
            string currentDir = Path.GetDirectoryName(currentFile)!;
            var localSeen = new HashSet<string>(StringComparer.Ordinal);
            foreach (string line in File.ReadLines(currentFile))
            {
                string trimmed = line.Trim();
                if (trimmed.StartsWith("#include", StringComparison.Ordinal))
                {
                    var match = IncludePattern.Match(trimmed);
                    if (!match.Success)
                        throw new InvalidDataException($"Invalid #include directive in {currentFile}: {line}");
                    string target = match.Groups[1].Success ? match.Groups[1].Value : match.Groups[2].Value;
                    string? resolved = new[]
                    {
                        Path.Combine(currentDir, target),
                        Path.Combine(rootDir, "..", "..", "common", "configs", target),
                        Path.Combine(rootDir, "..", "common", target),
                        Path.Combine(rootDir, target)
                    }.Select(Path.GetFullPath).FirstOrDefault(File.Exists)
                        ?? throw new FileNotFoundException($"Included defconfig '{target}' not found from {currentFile}.", target);
                    if (!active.Add(resolved))
                        throw new InvalidDataException($"Cyclic #include in defconfig: {resolved}");
                    ReadRecursive(resolved);
                    active.Remove(resolved);
                    continue;
                }
                if (!TryReadSetting(line, out var name, out var raw)) continue;
                if (!localSeen.Add(name))
                    throw new InvalidDataException($"Duplicate baseline setting {name}");
                baseline[name] = raw;
            }
        }

        ReadRecursive(rootFile);
        if (HardwareProfile != null) NormalizeHostBaseline();

        foreach (var (name, raw) in baseline)
        {
            string value = DecodeValue(raw);
            if (name == "BASE_DEFCONFIG" && value.Length != 0) identity = value;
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
        if (boardIdentity != null) requested["BASE_DEFCONFIG"] = boardIdentity;
        if (boardIdentity == null && string.IsNullOrEmpty(requested.GetValueOrDefault("BASE_DEFCONFIG")))
        {
            string header = Path.Combine(rootDir, "include", "nuttx", "config.h");
            const string prefix = "#define CONFIG_BASE_DEFCONFIG ";
            if (File.Exists(header))
            {
                string? literal = File.ReadLines(header).FirstOrDefault(x => x.StartsWith(prefix, StringComparison.Ordinal))?[prefix.Length..];
                if (literal is { Length: > 2 } && literal[0] == '"' && literal[^1] == '"')
                    identity = Regex.Replace(literal[1..^1], @"\\(.)", "$1");
            }
        }
        if (external.Count > 0) diagnostics.Add($"{external.Count} external baseline symbols are carried through without C# declarations.");
    }

    void NormalizeHostBaseline()
    {
        foreach (string key in new[]
        {
            "HOST_LINUX", "HOST_MACOS", "HOST_WINDOWS", "HOST_OTHER",
            "TOOLCHAIN_WINDOWS", "WINDOWS_NATIVE", "WINDOWS_CYGWIN", "WINDOWS_MSYS", "WINDOWS_OTHER", "WINDOWS_MKLINK"
        })
            baseline.Remove(key);

        if (OperatingSystem.IsWindows())
        {
            baseline["HOST_LINUX"] = "n";
            baseline["HOST_MACOS"] = "n";
            baseline["HOST_WINDOWS"] = "y";
            baseline["HOST_OTHER"] = "n";
            baseline["EXPERIMENTAL"] = "y";
            baseline["TOOLCHAIN_WINDOWS"] = "y";
            baseline["WINDOWS_NATIVE"] = "y";
            baseline["WINDOWS_CYGWIN"] = "n";
            baseline["WINDOWS_MSYS"] = "n";
            baseline["WINDOWS_OTHER"] = "n";
            baseline["WINDOWS_MKLINK"] = "n";
        }
        else if (OperatingSystem.IsMacOS())
        {
            baseline["HOST_LINUX"] = "n";
            baseline["HOST_MACOS"] = "y";
            baseline["HOST_WINDOWS"] = "n";
            baseline["HOST_OTHER"] = "n";
        }
        else
        {
            baseline["HOST_LINUX"] = "y";
            baseline["HOST_MACOS"] = "n";
            baseline["HOST_WINDOWS"] = "n";
            baseline["HOST_OTHER"] = "n";
        }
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
        // A defconfig supplies overrides. A resolved .config specifies the entire result.
        var expectedKeys = boardIdentity == null ? baseline.Keys.Union(actual.Keys) : baseline.Keys;
        var differences = expectedKeys
            .Where(n => n != "BASE_DEFCONFIG"
                && !(HardwareProfile != null && symbols.ContainsKey(n) && EffectiveSymbol(n).Origin is "computed" or "rule" or "inactive")
                && !Equivalent(n, actual.GetValueOrDefault(n, "n"), baseline.GetValueOrDefault(n, "n")))
            .ToArray();
        if (differences.Length == 0) return;
        var examples = differences.OrderByDescending(n => n is "ARCH_CHIP" or "ARCH_BOARD").Take(5)
            .Select(n => $"CONFIG_{n}: {baseline.GetValueOrDefault(n, "n")} -> {actual.GetValueOrDefault(n, "n")}");
        throw new InvalidDataException($"Current C# profile cannot reproduce this baseline ({differences.Length} differences). " + string.Join(", ", examples));
    }

    bool Equivalent(string name, string a, string b) => a == b ||
        symbols.TryGetValue(name, out var defs) && defs.Any(n => n.Type is "hex" or "int")
        && RuleContext.Numeric(a, out var av) && RuleContext.Numeric(b, out var bv) && av == bv;

    public void ExportHeader(string path) => ExportHeader(path, null);

    public void ExportHeader(string path, string? resolvedConfig)
    {
        var settings = Settings();
        var config = ResolvedSettings(settings);
        var lines = ConfigLines(config).ToArray();
        WriteHeaderAndConfig(lines, path, config["BASE_DEFCONFIG"], resolvedConfig);
    }

    private static void WriteHeaderAndConfig(string[] configLines, string headerDestination, string quotedBaseDefconfig, string? resolvedConfig)
    {
        var sb = new StringBuilder(configLines.Length * 40 + 512);
        sb.Append("/* config.h -- Autogenerated! Do not edit. */\n\n");
        sb.Append("#ifndef __INCLUDE_NUTTX_CONFIG_H\n");
        sb.Append("#define __INCLUDE_NUTTX_CONFIG_H\n\n");
        sb.Append("/* Used to represent the values of tristate options */\n\n");
        sb.Append("#define CONFIG_y 1\n");
        sb.Append("#define CONFIG_m 2\n\n");
        sb.Append("/* General Definitions ***********************************/\n");
        sb.Append("#define CONFIG_BASE_DEFCONFIG ").Append(quotedBaseDefconfig).Append('\n');

        foreach (string rawLine in configLines)
        {
            string line = rawLine.TrimStart(' ');
            if (!line.StartsWith("CONFIG_", StringComparison.Ordinal)) continue;
            int eq = line.IndexOf('=');
            if (eq <= 7) continue;
            string name = line[..eq];
            if (name == "CONFIG_BASE_DEFCONFIG") continue;
            string val = line[(eq + 1)..];
            if (val.Length == 0) continue;
            if (val == "y")
                sb.Append("#define ").Append(name).Append(" 1\n");
            else if (val == "m")
                sb.Append("#define ").Append(name).Append(" 2\n");
            else if (val == "n")
                sb.Append("#undef ").Append(name).Append('\n');
            else if (DequoteList.Contains(name))
            {
                if (val == "\"\"")
                    sb.Append("#undef ").Append(name).Append('\n');
                else
                {
                    if (val.Length >= 2 && val[0] == '"' && val[^1] == '"')
                        val = val[1..^1];
                    val = val.Replace("\\\"", "\"");
                    if (val.Length != 0)
                        sb.Append("#define ").Append(name).Append(' ').Append(val).Append('\n');
                }
            }
            else
                sb.Append("#define ").Append(name).Append(' ').Append(val).Append('\n');
        }

        sb.Append("\n/* Sanity Checks *****************************************/\n\n");
        sb.Append("/* If the end of RAM is not specified then it is assumed to be\n");
        sb.Append(" * the beginning of RAM plus the RAM size.\n");
        sb.Append(" */\n\n");
        sb.Append("#ifndef CONFIG_RAM_END\n");
        sb.Append("#  define CONFIG_RAM_END (CONFIG_RAM_START+CONFIG_RAM_SIZE)\n");
        sb.Append("#endif\n\n");
        sb.Append("#ifndef CONFIG_RAM_VEND\n");
        sb.Append("#  define CONFIG_RAM_VEND (CONFIG_RAM_VSTART+CONFIG_RAM_SIZE)\n");
        sb.Append("#endif\n\n");
        sb.Append("/* If the end of FLASH is not specified then it is assumed to be\n");
        sb.Append(" * the beginning of FLASH plus the FLASH size.\n");
        sb.Append(" */\n\n");
        sb.Append("#ifndef CONFIG_FLASH_END\n");
        sb.Append("#  define CONFIG_FLASH_END (CONFIG_FLASH_START+CONFIG_FLASH_SIZE)\n");
        sb.Append("#endif\n\n");
        sb.Append("#endif /* __INCLUDE_NUTTX_CONFIG_H */\n");

        WriteIfChangedAtomically(headerDestination, sb.ToString());
        if (resolvedConfig != null)
            WriteIfChangedAtomically(resolvedConfig, string.Join("\n", configLines) + "\n");
    }

    Dictionary<string, string> ResolvedSettings(Dictionary<string, string> settings)
    {
        bool changed = baseline.Count > 0 && settings.Keys.Union(baseline.Keys).Any(n =>
            n != "BASE_DEFCONFIG" && !Equivalent(n, settings.GetValueOrDefault(n, "n"), baseline.GetValueOrDefault(n, "n")));
        string board = boardIdentity ?? (symbols.ContainsKey("BASE_DEFCONFIG") ? ReadSymbol("BASE_DEFCONFIG") : identity);
        if (board.Length == 0) board = identity;
        if (changed && !board.EndsWith("-dirty", StringComparison.Ordinal)) board += "-dirty";
        settings["BASE_DEFCONFIG"] = "\"" + Escape(board) + "\"";
        return settings;
    }

    static IEnumerable<string> ConfigLines(Dictionary<string, string> settings) => settings
        .Where(pair => pair.Value.Length != 0 && pair.Key != "BASE_DEFCONFIG")
        .OrderBy(pair => pair.Key, StringComparer.Ordinal)
        .Select(pair => pair.Value == "n" ? $"# CONFIG_{pair.Key} is not set" : $"CONFIG_{pair.Key}={pair.Value}")
        .Append("CONFIG_BASE_DEFCONFIG=" + settings["BASE_DEFCONFIG"]);

    static string Escape(string text) => text.Replace("\\", "\\\\").Replace("\"", "\\\"");
}
