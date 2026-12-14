using CSConfig.Config;
using CSConfig.Runtime;

namespace CSConfig.NuttX;

public static class BoardProfiles
{
    private const string BoardSummarySource = "nuttx/tools/CSConfig/Hosts/NuttX/BoardProfiles.cs";

    public static IReadOnlyList<(string Symbol, string LogicalSource)> DiscoverPromptlessDriverSymbols(
        string? repoRoot,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? selectedModuleRoots = null) =>
        NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(repoRoot, selectedModuleRoots);

    public static ConvertedConfig LoadBoard(
        string sourceRoot,
        string boardConfig,
        HardwareProfile? hardware = null,
        ConfigModule[]? selected = null,
        string? baseline = null) =>
        LoadBoard(sourceRoot, boardConfig, selected, baseline, hardware, extraModuleRoots: null);

    internal static ConvertedConfig LoadBoard(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        string? baselinePath,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots = null)
    {
        if (profile != null)
        {
            LoadedBaseline? loadedBaseline = null;
            if (baselinePath != null)
            {
                ConvertedConfig.ValidateUserFilePath(baselinePath);
                loadedBaseline = NuttXConfigExporter.Instance.ReadBaseline(baselinePath, normalizeHostBaseline: true);
            }
            return LoadBoardCore(sourceRoot, boardConfig, selected, profile, extraModuleRoots, loadedBaseline);
        }

        // sim configs share the same compiled architecture and board declarations.
        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Select a board with a device-tree author or sim:<config>.");
        string path = baselinePath ?? Path.Combine(sourceRoot, "boards", "sim", "sim", "sim", "configs", parts[1], "defconfig");
        if (!File.Exists(path)) throw new FileNotFoundException($"No defconfig for {boardConfig}: {path}");

        var simBaseline = NuttXConfigExporter.Instance.ReadBaseline(path, normalizeHostBaseline: false);
        return LoadBoardCore(sourceRoot, boardConfig, selected, profile: null, extraModuleRoots, simBaseline);
    }

    internal static ConvertedConfig LoadBoardWithInMemoryBaseline(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots,
        IReadOnlyDictionary<string, System.Text.Json.JsonElement>? baselineValues,
        IReadOnlyDictionary<string, string>? baselineChoices)
    {
        var values = new Dictionary<string, System.Text.Json.JsonElement>(StringComparer.Ordinal);
        if (baselineValues != null)
        {
            foreach (var (k, v) in baselineValues)
                values[k] = v;
        }
        if (profile != null)
            NuttXConfigExporter.NormalizeHostBaselineJson(values);

        var loaded = new LoadedBaseline(
            Values: null,
            RawSettings: null,
            Choices: baselineChoices,
            JsonValues: values,
            ValuesAreDecoded: true,
            EnforceHardwareLocks: profile != null);
        return LoadBoardCore(sourceRoot, boardConfig, selected, profile, extraModuleRoots, loaded);
    }

    private static readonly IReadOnlyDictionary<ConfigMount, string> DefaultMountPrefixes =
        new Dictionary<ConfigMount, string>
        {
            [ConfigMount.Applications] = "apps/"
        };

    private static readonly IReadOnlyDictionary<ConfigMount, string> DefaultMountFallbackSources =
        new Dictionary<ConfigMount, string>
        {
            [ConfigMount.ExternalKernel] = "nuttx/dummy/CSConfig.cs",
            [ConfigMount.ExternalApplications] = "nuttx/dummy/CSConfig.cs"
        };

    private static readonly string[] DefaultAdditionalRootPrefixes = ["modules/"];

    internal static SidecarLoadOptions CreateLoadOptions(
        string? repoRoot,
        ConfigModule[]? precompiledModules,
        LoadedBaseline? loadedBaseline,
        string? profileIdentity = null,
        bool captureDefaultsAsBaselineIfEmpty = false,
        bool enforceHardwareLocks = false,
        IHardwareFacts? hardwareFacts = null,
        string? sourceRootForOriginMapping = null,
        IReadOnlyList<ConfigModule>? additionalModules = null,
        IReadOnlyList<string>? additionalRootSources = null,
        string? hardwareSummarySource = null,
        Action<Func<string, string>>? validateInvariants = null)
    {
        return new SidecarLoadOptions
        {
            EntrySource = "nuttx/CSConfig.cs",
            PrecompiledModules = precompiledModules,
            Roots = precompiledModules == null
                ? NuttXSidecarProvider.CreateRepoRoots(repoRoot)
                : [],
            ExternalSymbolsPath = precompiledModules == null
                ? NuttXSidecarProvider.GetExternalSymbolsPath(repoRoot)
                : null,
            BaselineSettings = loadedBaseline?.Values,
            BaselineRawSettings = loadedBaseline?.RawSettings,
            BaselineJsonValues = loadedBaseline?.JsonValues,
            BaselineChoices = loadedBaseline?.Choices,
            BaselineValuesAreDecoded = loadedBaseline?.ValuesAreDecoded ?? false,
            EnforceHardwareLocksOnBaseline = enforceHardwareLocks,
            ProfileIdentity = profileIdentity,
            CaptureDefaultsAsBaselineIfEmpty = captureDefaultsAsBaselineIfEmpty,
            HardwareFacts = hardwareFacts,
            SymbolFormat = NuttXSymbolFormat.Instance,
            OriginResolver = NuttXSourceOriginMapper.Instance,
            SourceRootForOriginMapping = sourceRootForOriginMapping,
            MountPrefixes = DefaultMountPrefixes,
            MountFallbackSources = DefaultMountFallbackSources,
            DirectoryMenuTitles = NuttXSourceOriginMapper.Instance.GetDirectoryMenuTitles(),
            DirectoryMenuSource = NuttXSourceOriginMapper.Instance.DirectoryMenuSource,
            AdditionalModules = additionalModules,
            AdditionalRootSources = additionalRootSources,
            AdditionalRootPrefixes = DefaultAdditionalRootPrefixes,
            HardwareSummarySource = hardwareSummarySource ?? "@hardware/summary",
            ValidateInvariants = validateInvariants
        };
    }

    private static ConvertedConfig LoadBoardCore(
        string sourceRoot,
        string boardConfig,
        ConfigModule[]? selected,
        HardwareProfile? profile,
        IEnumerable<(string LogicalPrefix, string DirectoryPath)>? extraModuleRoots,
        LoadedBaseline? loadedBaseline)
    {
        string repoRoot = Path.GetFullPath(Path.Combine(sourceRoot, ".."));

        if (profile != null)
        {
            if (!boardConfig.StartsWith(profile.BoardId + ":", StringComparison.Ordinal))
                throw new InvalidDataException($"Board {profile.BoardId} does not match configuration {boardConfig}.");

            string boardIdentity = boardConfig.Replace(':', '/');
            var boardModule = CreateHardwareModule(profile);
            string? scanRepoRoot = Directory.Exists(Path.Combine(repoRoot, "nuttx")) ? repoRoot : sourceRoot;
            IEnumerable<(string LogicalPrefix, string DirectoryPath)>? scopedRoots =
                extraModuleRoots ??
                (profile.SelectedModuleRoots.Count > 0
                    ? profile.SelectedModuleRoots
                    : selected != null ? [] : null);
            var promptlessDrivers = NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(scanRepoRoot, scopedRoots);
            var facts = NuttXHardwareLoader.CreateFacts(profile, promptlessDrivers);

            return ConvertedConfig.Load(CreateLoadOptions(
                repoRoot: selected == null ? repoRoot : null,
                precompiledModules: selected,
                loadedBaseline: loadedBaseline,
                profileIdentity: boardIdentity,
                captureDefaultsAsBaselineIfEmpty: loadedBaseline == null,
                enforceHardwareLocks: loadedBaseline?.EnforceHardwareLocks ?? false,
                hardwareFacts: facts,
                additionalModules: [boardModule],
                additionalRootSources: [BoardSummarySource],
                hardwareSummarySource: BoardSummarySource));
        }

        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Select a board with a device-tree author or sim:<config>.");

        string simIdentity = "sim/" + parts[1];
        void ValidateSimInvariants(Func<string, string> readSymbol)
        {
            if (readSymbol("ARCH") != "sim" || readSymbol("ARCH_CHIP") != "sim" ||
                readSymbol("ARCH_BOARD") != "sim" || readSymbol("BASE_DEFCONFIG") != simIdentity)
                throw new ArgumentException($"This workspace is configured for {simIdentity}.");
        }

        return ConvertedConfig.Load(CreateLoadOptions(
            repoRoot: selected == null ? repoRoot : null,
            precompiledModules: selected,
            loadedBaseline: loadedBaseline,
            profileIdentity: simIdentity,
            validateInvariants: ValidateSimInvariants));
    }

    internal static ConfigModule CreateHardwareModule(HardwareProfile profile)
    {
        return new ConfigModule(BoardSummarySource, menu =>
        {
            menu.Menu($"{profile.BoardId} hardware and boot configuration", section =>
            {
                foreach (var node in profile.MainPlatform.Devices)
                    section.Comment($"{node.Name} ({node.Driver.Compatible}) — {node.Family.Name}");

                foreach (var req in profile.ConfigRequirements)
                {
                    if (!req.Required)
                        continue;
                    string sym = req.Symbol;
                    AuthorBranches.Run(section, () => new Symbol<bool>(sym).Value = true);
                }
            });
        });
    }
}
