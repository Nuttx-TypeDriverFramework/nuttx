using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace CSConfig.Runtime;

public static partial class SidecarIndex
{
    private sealed class MapEntry
    {
        [JsonPropertyName("originalSource")] public required string OriginalSource { get; init; }
        [JsonPropertyName("csSha256")] public required string CsDigest { get; init; }
        [JsonPropertyName("sourceSha256")] public required string OriginalDigest { get; init; }
        [JsonPropertyName("lines")] public required int[] Lines { get; init; }
        internal Dictionary<int, int> ByCsLine { get; } = [];
    }

    private static readonly Lazy<Dictionary<string, MapEntry>> Maps = new(() =>
    {
        using var stream = typeof(SidecarIndex).Assembly.GetManifestResourceStream("CSConfig.SidecarSourceMap.json");
        var maps = stream == null ? [] : JsonSerializer.Deserialize<Dictionary<string, MapEntry>>(stream)!;
        foreach (var entry in maps.Values)
            for (int i = 0; i < entry.Lines.Length; i += 2)
                entry.ByCsLine.TryAdd(entry.Lines[i + 1], entry.Lines[i]);
        return maps;
    });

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
