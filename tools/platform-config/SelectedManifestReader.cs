using System.Globalization;
using System.Text.RegularExpressions;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record SelectedManifest(string Path, uint SdkAbi,
    uint SchemaAbi, IReadOnlyList<string> MetadataPaths,
    IReadOnlyDictionary<string, string> Pins);

// Reads only the ModuleSdk-generated set(KEY [=[VALUE]=]) subset. It is a
// selected DAG pin, not a CMake interpreter or package discovery scan.
public static class SelectedManifestReader
{
    private static readonly Regex SetLine = new(
        @"^set\(([A-Za-z_][A-Za-z0-9_]*) \[(=*)\[(.*)\]\2\]\)$",
        RegexOptions.CultureInvariant | RegexOptions.Compiled);

    internal static SelectedManifest Read(string path)
    {
        var absolute = Path.GetFullPath(path);
        var pins = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (var raw in File.ReadLines(absolute))
        {
            var line = raw.Trim();
            if (line.Length == 0 || line.StartsWith('#')) continue;
            var match = SetLine.Match(line);
            if (!match.Success || !pins.TryAdd(match.Groups[1].Value,
                    match.Groups[3].Value))
                throw Bad("malformed or duplicate selected manifest pin");
        }
        uint Number(string name) => pins.TryGetValue(name, out var value) &&
            uint.TryParse(value, NumberStyles.None,
                CultureInfo.InvariantCulture, out var parsed) ? parsed :
            throw Bad($"selected manifest lacks {name}");
        var count = Number("NUTTX_SELECTED_COUNT");
        var sdkAbi = Number("NUTTX_SELECTED_SDK_ABI");
        var schemaAbi = Number("NUTTX_SELECTED_SCHEMA_ABI");
        if (count < 2 || count > int.MaxValue || sdkAbi != 1 || schemaAbi != 1)
            throw Bad("selected module count or ABI differs");
        var metadata = new List<string>(checked((int)count));
        for (var i = 0U; i < count; i++)
        {
            var key = $"NUTTX_SELECTED_{i}_METADATA";
            if (!pins.TryGetValue(key, out var value) ||
                !Path.IsPathFullyQualified(value) || !File.Exists(value))
                throw Bad($"selected module lacks absolute {key}");
            metadata.Add(Path.GetFullPath(value));
        }
        return new(absolute, sdkAbi, schemaAbi, metadata, pins);
    }

    public static void VerifyOpenedPlatform(string selectedManifestPath,
        string openedSourcePath)
    {
        var selected = Read(selectedManifestPath);
        if (!selected.Pins.TryGetValue("NUTTX_SELECTED_PLATFORM",
                out var platform) ||
            !Path.IsPathFullyQualified(platform) ||
            !Path.GetFullPath(platform).Equals(Path.GetFullPath(openedSourcePath),
                StringComparison.OrdinalIgnoreCase))
            throw Bad("opened board source differs from selected manifest");
        if (!selected.Pins.TryGetValue("NUTTX_SELECTED_CORE_SOURCE", out var coreRoot) ||
            !Path.IsPathFullyQualified(coreRoot))
            throw Bad("selected core source root is missing");
        var sdkPath = Path.GetFullPath(Path.Combine(coreRoot,
            "tools", "PlatformConfigSdk", "PlatformConfigSdk.csproj"));
        var selectedProjects = selected.MetadataPaths.Select(path =>
        {
            var module = PackageModuleReader.Read(path);
            return module.HostProject is null ? null : Path.GetFullPath(
                Path.Combine(Path.GetDirectoryName(path)!, module.HostProject));
        }).Where(path => path is not null).Select(path => path!)
            .ToHashSet(StringComparer.OrdinalIgnoreCase);
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var line in File.ReadLines(openedSourcePath))
        {
            if (!line.StartsWith("#:project", StringComparison.Ordinal)) continue;
            if (!line.StartsWith("#:project ", StringComparison.Ordinal) ||
                string.IsNullOrWhiteSpace(line[10..]))
                throw Bad("invalid direct file-app project reference");
            var reference = line[10..].Trim();
            var resolved = Path.GetFullPath(Path.Combine(
                Path.GetDirectoryName(openedSourcePath)!, reference));
            if (!seen.Add(resolved) ||
                !resolved.Equals(sdkPath, StringComparison.OrdinalIgnoreCase) &&
                !selectedProjects.Contains(resolved))
                throw Bad("direct file-app project differs from selected module pin");
        }
    }

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BINDING_VERSION: {detail}");
}
