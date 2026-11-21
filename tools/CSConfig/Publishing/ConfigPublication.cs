using System.Diagnostics;
using System.Globalization;
using System.Text.Json;

namespace Nuttx.CSConfig;

public static class ConfigPublication
{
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

    public static void WriteSelections(string path, IReadOnlyDictionary<string, string> selections)
    {
        string temp = Path.GetFullPath(path) + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(temp, JsonSerializer.Serialize(selections, new JsonSerializerOptions { WriteIndented = true }) + "\n");
            File.Move(temp, path, true);
        }
        finally { File.Delete(temp); }
    }

    public static void Generate(IConfigDescription description, IReadOnlyDictionary<string, string> selections,
        string outputDirectory, string? baseline = null, string? nuttxDirectory = null, string? kconfigRoot = null)
    {
        if ((nuttxDirectory is null) != (kconfigRoot is null) || (kconfigRoot is not null && baseline is null))
            throw new ArgumentException("Merging requires a resolved baseline, NuttX directory and Kconfig root.");
        var values = ConfigEvaluator.Evaluate(description, selections);
        string destination = Path.TrimEndingDirectorySeparator(Path.GetFullPath(outputDirectory));
        if (Directory.Exists(destination) || File.Exists(destination))
            throw new IOException($"Choose a new output directory: {destination}");
        string parent = Path.GetDirectoryName(destination)!;
        Directory.CreateDirectory(parent);
        string stage = Path.Combine(parent, ".csconfig-" + Guid.NewGuid().ToString("N"));
        try
        {
            string headerDirectory = Path.Combine(stage, "include", "nuttx");
            Directory.CreateDirectory(headerDirectory);
            string config = Path.Combine(stage, ".config");
            string identity;
            if (baseline is null)
            {
                var declaredBase = values.FirstOrDefault(v => v.Name == "CONFIG_BASE_DEFCONFIG");
                if (declaredBase is not null && declaredBase.Kind != ConfigKind.String)
                    throw new ArgumentException("CONFIG_BASE_DEFCONFIG must be a string.");
                identity = declaredBase?.Value is string board ? EscapeString(board) : "csconfig/" + description.GetType().Name;
                File.WriteAllLines(config, values.Where(v => v != declaredBase && v.Value is not null).Select(Assignment)
                    .Append($"CONFIG_BASE_DEFCONFIG=\"{identity}\""));
            }
            else
            {
                File.Copy(baseline, config);
                var settings = ParseConfig(File.ReadLines(config));
                identity = BaselineIdentity(baseline, settings);
                if (kconfigRoot is not null)
                {
                    identity = Merge(config, settings, identity, values, nuttxDirectory!, kconfigRoot);
                    settings = ParseConfig(File.ReadLines(config));
                }
                CheckValues(values, settings);
            }

            WriteHeader(config, headerDirectory, identity);
            Directory.Move(stage, destination);
        }
        finally { if (Directory.Exists(stage)) Directory.Delete(stage, true); }
    }

    public static void ExportHeader(IEnumerable<string> assignments, string destination, string identity) =>
        ExportHeader(assignments, destination, identity, null);

    public static void ExportHeader(IEnumerable<string> assignments, string destination, string identity, string? resolvedConfig)
    {
        string target = Path.GetFullPath(destination);
        string parent = Path.GetDirectoryName(target)!;
        Directory.CreateDirectory(parent);
        string stage = Path.Combine(parent, ".csconfig-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stage);
        try
        {
            string config = Path.Combine(stage, ".config");
            File.WriteAllLines(config, assignments.Where(line => !line.StartsWith("CONFIG_BASE_DEFCONFIG=", StringComparison.Ordinal))
                .Append($"CONFIG_BASE_DEFCONFIG=\"{identity}\""));
            WriteHeader(config, stage, identity);
            File.Move(Path.Combine(stage, "config.h"), target, true);
            if (resolvedConfig != null) File.Move(config, resolvedConfig, true);
        }
        finally { Directory.Delete(stage, true); }
    }
    private static void WriteHeader(string config, string headerDirectory, string identity)
    {
        string scratch = Path.Combine(Path.GetDirectoryName(config)!, ".header");
        string scratchHeader = Path.Combine(scratch, "include", "nuttx", "config.h");
        Directory.CreateDirectory(Path.GetDirectoryName(scratchHeader)!);
        File.Copy(config, Path.Combine(scratch, ".config"));
        var start = new ProcessStartInfo("cmake") { WorkingDirectory = scratch, UseShellExecute = false };
        start.ArgumentList.Add("-P");
        start.ArgumentList.Add(Path.Combine(AppContext.BaseDirectory, "publish.cmake"));
        using var process = Process.Start(start) ?? throw new IOException("Could not start cmake.");
        process.WaitForExit();
        if (process.ExitCode != 0 || !File.Exists(scratchHeader))
            throw new IOException($"NuttX config.h generation failed (cmake exit {process.ExitCode}).");
        const string stagedBase = "\n#define CONFIG_BASE_DEFCONFIG \"csconfig/staged-dirty\"";
        string header = File.ReadAllText(scratchHeader);
        if (!header.Contains(stagedBase, StringComparison.Ordinal))
            throw new InvalidDataException("NuttX header writer did not emit the expected board identity.");
        File.WriteAllText(Path.Combine(headerDirectory, "config.h"), header
            .Replace(stagedBase, $"\n#define CONFIG_BASE_DEFCONFIG \"{identity}\""));
        Directory.Delete(scratch, true);
    }

    private static string Assignment(ConfigValue value)
    {
        if (value.Value is null) return "# " + value.Name + " is not set";
        string text = value.Value;
        if (value.Kind == ConfigKind.String)
            text = "\"" + EscapeString(text) + "\"";
        return value.Name + "=" + text;
    }

    private static string EscapeString(string value) => value.Replace("\\", "\\\\").Replace("\"", "\\\"");

    private static Dictionary<string, string> ParseConfig(IEnumerable<string> lines)
    {
        var settings = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (string line in lines)
        {
            if (line.StartsWith("# CONFIG_", StringComparison.Ordinal) && line.EndsWith(" is not set", StringComparison.Ordinal))
                settings.Add(line[2..^11], "n");
            else if (line.StartsWith("CONFIG_", StringComparison.Ordinal))
            {
                int equal = line.IndexOf('=');
                if (equal <= 7) throw new FormatException($"Invalid .config assignment: {line}");
                settings.Add(line[..equal], line[(equal + 1)..]);
            }
        }
        return settings;
    }

    private static void CheckValues(IReadOnlyList<ConfigValue> values, IDictionary<string, string> settings)
    {
        foreach (var item in values)
        {
            settings.TryGetValue(item.Name, out string? actual);
            bool flag = item.Kind is ConfigKind.Bool or ConfigKind.Tristate;
            if (item.Value is null || (flag && item.Value == "n"))
            {
                if (actual is null || (flag && actual == "n")) continue;
            }
            else
            {
                if (Assignment(item) == item.Name + "=" + actual) continue;
                if (item.Kind == ConfigKind.Hex && actual?.StartsWith("0x", StringComparison.OrdinalIgnoreCase) == true
                    && ulong.TryParse(actual.AsSpan(2), NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out var hex)
                    && item.Value == $"0x{hex:X}") continue;
            }
            throw new InvalidDataException($"Resolved baseline differs at {item.Name}: expected {item.Value ?? "(disabled)"}, found {actual ?? "(absent)"}.");
        }
    }

    private static string Merge(string config, Dictionary<string, string> baseline, string identity,
        IReadOnlyList<ConfigValue> values, string nuttxDirectory, string kconfigRoot)
    {
        string root = Path.GetFullPath(kconfigRoot);
        var start = new ProcessStartInfo("olddefconfig") {
            WorkingDirectory = Path.GetFullPath(nuttxDirectory), UseShellExecute = false
        };
        start.ArgumentList.Add(root);
        start.Environment["KCONFIG_CONFIG"] = config;

        void Resolve()
        {
            using var process = Process.Start(start) ?? throw new IOException("Could not start olddefconfig.");
            process.WaitForExit();
            if (process.ExitCode != 0) throw new IOException($"olddefconfig failed (exit {process.ExitCode}).");
        }

        Resolve();
        var replay = ParseConfig(File.ReadLines(config));
        foreach (string name in baseline.Keys.Union(replay.Keys))
        {
            if (name != "CONFIG_BASE_DEFCONFIG" && baseline.GetValueOrDefault(name, "n") != replay.GetValueOrDefault(name, "n"))
                throw new InvalidDataException($"Current Kconfig root/environment fails to reproduce baseline {name}.");
        }

        foreach (var item in values)
        {
            if (item.Value is null) replay.Remove(item.Name);
            else replay[item.Name] = Assignment(item)[(item.Name.Length + 1)..];
        }
        File.WriteAllLines(config, replay.Select(p => p.Key + "=" + p.Value));
        Resolve();
        var merged = ParseConfig(File.ReadLines(config));
        bool changed = baseline.Keys.Union(merged.Keys).Any(name => name != "CONFIG_BASE_DEFCONFIG" &&
            baseline.GetValueOrDefault(name, "n") != merged.GetValueOrDefault(name, "n"));
        if (changed && !identity.EndsWith("-dirty", StringComparison.Ordinal)) identity += "-dirty";
        var lines = File.ReadAllLines(config).Where(line => !line.StartsWith("CONFIG_BASE_DEFCONFIG=", StringComparison.Ordinal));
        File.WriteAllLines(config, lines.Append($"CONFIG_BASE_DEFCONFIG=\"{identity}\""));
        File.Delete(config + ".old");
        return identity;
    }

    private static string BaselineIdentity(string baseline, IDictionary<string, string> settings)
    {
        settings.TryGetValue("CONFIG_BASE_DEFCONFIG", out string? literal);
        if (literal == null)
        {
            string header = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(baseline))!, "include", "nuttx", "config.h");
            const string prefix = "#define CONFIG_BASE_DEFCONFIG ";
            if (File.Exists(header))
                literal = File.ReadLines(header).FirstOrDefault(x => x.StartsWith(prefix, StringComparison.Ordinal))?[prefix.Length..];
        }
        if (literal is not { Length: >= 2 } || literal[0] != '"' || literal[^1] != '"')
            throw new InvalidDataException("Baseline requires CONFIG_BASE_DEFCONFIG in .config or its matching include/nuttx/config.h.");
        return literal[1..^1];
    }
}
