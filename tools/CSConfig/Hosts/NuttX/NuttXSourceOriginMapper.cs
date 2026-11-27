using CSConfig.Hosting;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public sealed class NuttXSourceOriginMapper : ISourceOriginMapper
{
    public static NuttXSourceOriginMapper Instance { get; } = new();

    private static readonly Lazy<IReadOnlyDictionary<string, string>> CachedMenuTitles = new(() =>
    {
        var dict = new Dictionary<string, string>(StringComparer.Ordinal);
        SidecarIndex.RegisterMenus((dir, title) => dict[dir] = title);
        return dict;
    });

    public string? DirectoryMenuSource => "nuttx/tools/CSConfig/Convert/ApplicationMenus.cs";

    public bool MatchesSource(string logicalSource, string sourceRoot) =>
        SidecarIndex.MatchesSource(logicalSource, sourceRoot);

    public bool MatchesSource(string logicalSource, Func<string, string?> resolvePath) =>
        SidecarIndex.MatchesSource(logicalSource, resolvePath);

    public string? OriginalSource(string logicalSource) =>
        SidecarIndex.OriginalSource(logicalSource);

    public int OriginalLine(string logicalSource, int generatedLine) =>
        SidecarIndex.OriginalLine(logicalSource, generatedLine);

    public string? FindDefaultSourceRoot(string startDirectory)
    {
        for (var dir = new DirectoryInfo(Path.GetFullPath(startDirectory)); dir != null; dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, "nuttx", "CSConfig.cs")))
                return dir.FullName;
        }
        return null;
    }

    public IReadOnlyDictionary<string, string> GetDirectoryMenuTitles() => CachedMenuTitles.Value;
}
