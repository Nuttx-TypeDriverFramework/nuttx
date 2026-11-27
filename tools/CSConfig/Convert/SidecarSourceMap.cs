using System.Collections.Concurrent;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace CSConfig.Runtime;

public static partial class SidecarIndex
{
    private sealed record MapEntry(string OriginalSource, string CsDigest, string OriginalDigest, Dictionary<int, int> ByCsLine);

    private static readonly Lazy<string?> RepoRoot = new(() =>
    {
        foreach (var attr in typeof(SidecarIndex).Assembly.GetCustomAttributes<AssemblyMetadataAttribute>())
        {
            if (attr.Key == "CSConfig.RepoRoot" && !string.IsNullOrWhiteSpace(attr.Value) &&
                Directory.Exists(Path.Combine(attr.Value, "nuttx")))
            {
                return Path.GetFullPath(attr.Value);
            }
        }

        for (string? cur = Directory.GetCurrentDirectory(); cur != null; cur = Path.GetDirectoryName(cur))
        {
            if (File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")))
                return Path.GetFullPath(cur);
        }

        return null;
    });

    private static readonly Lazy<Dictionary<string, MapEntry>> Maps = new(() =>
    {
        if (RepoRoot.Value is not { } repoRoot) return [];
        string mapFile = Path.Combine(repoRoot, "nuttx", "tools", "CSConfig", "Convert", "SidecarSourceMap.json");
        if (!File.Exists(mapFile)) return [];
        using var doc = JsonDocument.Parse(File.ReadAllBytes(mapFile));
        var maps = new Dictionary<string, MapEntry>(StringComparer.Ordinal);
        foreach (var prop in doc.RootElement.EnumerateObject())
        {
            var obj = prop.Value;
            string orig = obj.GetProperty("originalSource").GetString()!;
            string csSha = obj.GetProperty("csSha256").GetString()!;
            string srcSha = obj.GetProperty("sourceSha256").GetString()!;
            var byCsLine = new Dictionary<int, int>();
            var linesArr = obj.GetProperty("lines");
            int len = linesArr.GetArrayLength();
            for (int i = 0; i + 1 < len; i += 2)
                byCsLine.TryAdd(linesArr[i + 1].GetInt32(), linesArr[i].GetInt32());
            maps[prop.Name] = new MapEntry(orig, csSha, srcSha, byCsLine);
        }
        return maps;
    });

    private static readonly ConcurrentDictionary<string, bool> DefaultBuildMappings = new(StringComparer.Ordinal);

    internal static bool HasBuildMapping(string key) =>
        DefaultBuildMappings.GetOrAdd(key, static k =>
            RepoRoot.Value is { } repoRoot &&
            Maps.Value.TryGetValue(k, out var entry) &&
            Matches(Path.Combine(repoRoot, k), entry.CsDigest));

    static partial void RegisterDefault(Action<string, Action<IMenu>> add);

    public static void Register(Action<string, Action<IMenu>> add) =>
        RegisterDefault(add);

    public static string PhysicalSource(string key) => key;

    public static string? OriginalSource(string key) =>
        HasBuildMapping(key) && Maps.Value.TryGetValue(key, out var entry) ? entry.OriginalSource : null;

    public static int OriginalLine(string key, int csLine) =>
        HasBuildMapping(key) && Maps.Value.TryGetValue(key, out var entry)
            ? entry.ByCsLine.GetValueOrDefault(csLine) : 0;

    public static bool MatchesSource(string key, string customerRoot) =>
        MatchesSource(key, path => Path.Combine(customerRoot, path));

    public static bool MatchesSource(string key, Func<string, string?> resolve)
    {
        if (!HasBuildMapping(key) || !Maps.Value.TryGetValue(key, out var entry)) return false;
        try
        {
            return Matches(resolve(key), entry.CsDigest) && Matches(resolve(entry.OriginalSource), entry.OriginalDigest);
        }
        catch (IOException) { return false; }
        catch (UnauthorizedAccessException) { return false; }
    }

    private static bool Matches(string? path, string digest)
    {
        if (!File.Exists(path)) return false;
        var content = File.ReadAllText(path).Replace("\r\n", "\n").Replace('\r', '\n');
        return Convert.ToHexStringLower(SHA256.HashData(Encoding.UTF8.GetBytes(content))) == digest;
    }
}
