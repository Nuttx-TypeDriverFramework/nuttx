using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using CSConfig.Codegen;
using CSConfig.Config;
using CSConfig.Hosting;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed class NuttXConfigExporter : IConfigExporter
{
    public static NuttXConfigExporter Instance { get; } = new();

    private static readonly Regex IncludePattern =
        new(@"^#include\s+(?:""([^""]+)""|<([^>]+)>)\s*$", RegexOptions.Compiled);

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

    public static IReadOnlySet<string> HostOsSymbols { get; } = new HashSet<string>(StringComparer.Ordinal)
    {
        "HOST_LINUX",
        "HOST_MACOS",
        "HOST_WINDOWS",
        "HOST_OTHER",
        "TOOLCHAIN_WINDOWS",
        "WINDOWS_NATIVE",
        "WINDOWS_CYGWIN",
        "WINDOWS_MSYS",
        "WINDOWS_OTHER",
        "WINDOWS_MKLINK"
    };

    public ISymbolFormat SymbolFormat => NuttXSymbolFormat.Instance;
    public IReadOnlySet<string> BaselineExcludedSymbols => HostOsSymbols;

    public LoadedBaseline ReadBaseline(string baselinePath) =>
        ReadBaseline(baselinePath, normalizeHostBaseline: false);

    internal LoadedBaseline ReadBaseline(string baselinePath, bool normalizeHostBaseline)
    {
        if (string.Equals(Path.GetExtension(baselinePath), ".csconfig", StringComparison.OrdinalIgnoreCase))
        {
            var file = ConvertedConfig.ReadBaselineFile(baselinePath, SymbolFormat);
            var jsonValues = new Dictionary<string, JsonElement>(StringComparer.Ordinal);
            foreach (var (key, val) in file.Values)
                jsonValues.Add(SymbolFormat.StripPrefix(key), val);
            if (normalizeHostBaseline)
                NormalizeHostBaselineJson(jsonValues);
            return new LoadedBaseline(
                Values: null,
                RawSettings: null,
                Choices: file.Choices,
                JsonValues: jsonValues,
                ValuesAreDecoded: true,
                EnforceHardwareLocks: true);
        }

        string rootFile = Path.GetFullPath(baselinePath);
        string rootDir = Path.GetDirectoryName(rootFile)!;
        var active = new HashSet<string>(OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal) { rootFile };
        var rawMap = new Dictionary<string, string>(StringComparer.Ordinal);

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
                rawMap[name] = raw;
            }
        }

        ReadRecursive(rootFile);
        if (normalizeHostBaseline)
            NormalizeHostBaseline(rawMap);

        var decoded = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var (name, raw) in rawMap)
            decoded[name] = DecodeValue(raw);

        if (!decoded.ContainsKey("BASE_DEFCONFIG"))
        {
            string header = Path.Combine(rootDir, "include", "nuttx", "config.h");
            const string prefix = "#define CONFIG_BASE_DEFCONFIG ";
            if (File.Exists(header))
            {
                string? literal = File.ReadLines(header).FirstOrDefault(x => x.StartsWith(prefix, StringComparison.Ordinal))?[prefix.Length..];
                if (literal is { Length: > 2 } && literal[0] == '"' && literal[^1] == '"')
                {
                    rawMap["BASE_DEFCONFIG"] = literal;
                    decoded["BASE_DEFCONFIG"] = DecodeValue(literal);
                }
            }
        }

        return new LoadedBaseline(
            Values: decoded,
            RawSettings: rawMap,
            Choices: null,
            JsonValues: null,
            ValuesAreDecoded: false,
            EnforceHardwareLocks: false);
    }

    public void Export(ConvertedConfig model, ConfigExportOptions options)
    {
        ArgumentNullException.ThrowIfNull(model);
        ArgumentNullException.ThrowIfNull(options);

        var settings = new Dictionary<string, string>(model.EvaluateSettings(), StringComparer.Ordinal);
        if (!settings.TryGetValue("BASE_DEFCONFIG", out var quotedBaseDefconfig) || string.IsNullOrEmpty(quotedBaseDefconfig))
        {
            quotedBaseDefconfig = "\"" + Escape(model.DefaultIdentity) + "\"";
            settings["BASE_DEFCONFIG"] = quotedBaseDefconfig;
        }

        var configLines = settings
            .Where(pair => pair.Value.Length != 0 && pair.Key != "BASE_DEFCONFIG")
            .OrderBy(pair => pair.Key, StringComparer.Ordinal)
            .Select(pair => pair.Value == "n" ? $"# CONFIG_{pair.Key} is not set" : $"CONFIG_{pair.Key}={pair.Value}")
            .Append("CONFIG_BASE_DEFCONFIG=" + quotedBaseDefconfig)
            .ToArray();

        WriteHeaderAndConfig(configLines, options.HeaderPath, quotedBaseDefconfig, options.ResolvedConfigPath);
    }

    private static void WriteHeaderAndConfig(
        string[] configLines,
        string headerDestination,
        string quotedBaseDefconfig,
        string? resolvedConfig)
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

        ArtifactStaging.WriteIfChanged(headerDestination, sb.ToString());
        if (resolvedConfig != null)
            ArtifactStaging.WriteIfChanged(resolvedConfig, string.Join("\n", configLines) + "\n");
    }

    private static bool TryReadSetting(string line, out string name, out string raw)
    {
        if (line.StartsWith("# CONFIG_", StringComparison.Ordinal) && line.EndsWith(" is not set", StringComparison.Ordinal))
        {
            name = line[9..^11];
            raw = "n";
            return name.Length > 0;
        }
        if (line.StartsWith("CONFIG_", StringComparison.Ordinal) && line.IndexOf('=') is int eq && eq > 7)
        {
            name = line[7..eq];
            raw = line[(eq + 1)..];
            return true;
        }
        name = raw = "";
        return false;
    }

    private static readonly JsonElement JsonTrue = JsonDocument.Parse("true").RootElement.Clone();
    private static readonly JsonElement JsonFalse = JsonDocument.Parse("false").RootElement.Clone();

    internal static void NormalizeHostBaselineJson(Dictionary<string, JsonElement> baseline)
    {
        foreach (string key in HostOsSymbols)
            baseline.Remove(key);

        if (OperatingSystem.IsWindows())
        {
            baseline["HOST_LINUX"] = JsonFalse;
            baseline["HOST_MACOS"] = JsonFalse;
            baseline["HOST_WINDOWS"] = JsonTrue;
            baseline["HOST_OTHER"] = JsonFalse;
            baseline["TOOLCHAIN_WINDOWS"] = JsonTrue;
            baseline["WINDOWS_NATIVE"] = JsonTrue;
            baseline["WINDOWS_CYGWIN"] = JsonFalse;
            baseline["WINDOWS_MSYS"] = JsonFalse;
            baseline["WINDOWS_OTHER"] = JsonFalse;
            baseline["WINDOWS_MKLINK"] = JsonFalse;
        }
        else if (OperatingSystem.IsMacOS())
        {
            baseline["HOST_LINUX"] = JsonFalse;
            baseline["HOST_MACOS"] = JsonTrue;
            baseline["HOST_WINDOWS"] = JsonFalse;
            baseline["HOST_OTHER"] = JsonFalse;
        }
        else
        {
            baseline["HOST_LINUX"] = JsonTrue;
            baseline["HOST_MACOS"] = JsonFalse;
            baseline["HOST_WINDOWS"] = JsonFalse;
            baseline["HOST_OTHER"] = JsonFalse;
        }
    }

    internal static void NormalizeHostBaseline(Dictionary<string, string> baseline)
    {
        foreach (string key in HostOsSymbols)
            baseline.Remove(key);

        if (OperatingSystem.IsWindows())
        {
            baseline["HOST_LINUX"] = "n";
            baseline["HOST_MACOS"] = "n";
            baseline["HOST_WINDOWS"] = "y";
            baseline["HOST_OTHER"] = "n";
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

    private static string DecodeValue(string raw) =>
        raw.Length >= 2 && raw[0] == '"' && raw[^1] == '"'
            ? Regex.Replace(raw[1..^1], @"\\(.)", "$1")
            : raw;

    private static string Escape(string text) => text.Replace("\\", "\\\\").Replace("\"", "\\\"");
}
