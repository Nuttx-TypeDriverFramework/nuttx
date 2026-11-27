using CSConfig.Runtime;

namespace CSConfig.Config;

public sealed record SidecarRootSpec(
    string Prefix,
    string RootDir,
    bool StopAtMarkerFile = false,
    string? MarkerFileName = null,
    IReadOnlyList<string>? ExcludedRelativeSubpaths = null);

public interface ISourceOriginResolver
{
    bool MatchesSource(string logicalSource, string sourceRoot);
    string? OriginalSource(string logicalSource);
    int OriginalLine(string logicalSource, int generatedLine);
}

public sealed record SidecarLoadOptions
{
    public required string EntrySource { get; init; }
    public IReadOnlyList<SidecarRootSpec> Roots { get; init; } = [];
    public IReadOnlyList<ConfigModule>? PrecompiledModules { get; init; }
    public string? ExternalSymbolsPath { get; init; }

    public IReadOnlyDictionary<string, string>? BaselineSettings { get; init; }
    public IReadOnlyDictionary<string, string>? BaselineRawSettings { get; init; }
    public string? ProfileIdentity { get; init; }
    public string? UserProfileName { get; init; }
    public bool CaptureDefaultsAsBaselineIfEmpty { get; init; }

    public IHardwareFacts? HardwareFacts { get; init; }
    public ISymbolFormat SymbolFormat { get; init; } = DefaultSymbolFormat.Instance;
    public ISourceOriginResolver? OriginResolver { get; init; }
    public string? SourceRootForOriginMapping { get; init; }

    public IReadOnlyDictionary<ConfigMount, string>? MountPrefixes { get; init; }
    public IReadOnlyDictionary<ConfigMount, string>? MountFallbackSources { get; init; }
    public IReadOnlyDictionary<string, string>? DirectoryMenuTitles { get; init; }
    public string? DirectoryMenuSource { get; init; }

    public IReadOnlyDictionary<ConfigMount, ConfigModule>? Mounts { get; init; }
    public IReadOnlyList<ConfigModule>? AdditionalModules { get; init; }
    public IReadOnlyList<string>? AdditionalRootSources { get; init; }
    public IReadOnlyList<string>? AdditionalRootPrefixes { get; init; }

    public Func<string, bool>? ShouldIncludeModule { get; init; }
    public Action<Func<string, string>>? ValidateInvariants { get; init; }

    public string HardwareSummarySource { get; init; } = "@hardware/summary";
    public string HardwareSymbolsSource { get; init; } = "@hardware/symbols";
}
