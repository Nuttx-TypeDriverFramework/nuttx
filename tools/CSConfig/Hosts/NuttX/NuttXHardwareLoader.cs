using CSConfig.Config;
using CSConfig.Hardware;
using CSConfig.Hosting;
using CSConfig.NuttX.Families;

namespace CSConfig.NuttX;

public sealed class NuttXLoadedHardware : ILoadedHardware
{
    public HardwareProfile Profile { get; }
    public string ProfileName { get; }
    public string Fingerprint => Profile.Fingerprint();
    public IHardwareFacts Facts { get; }

    internal NuttXLoadedHardware(
        HardwareProfile profile,
        string profileName,
        IReadOnlyList<(string Symbol, string LogicalSource)>? promptlessDrivers = null)
    {
        Profile = profile;
        ProfileName = profileName;
        Facts = NuttXHardwareLoader.CreateFacts(
            profile,
            promptlessDrivers ?? NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(
                null,
                NuttXHardwareLoader.BuildDefaultSelectedModuleRoots(profile)));
    }

    public void Validate() => Profile.Validate();
}

public sealed class NuttXHardwareLoader : IHardwareLoader
{
    public static NuttXHardwareLoader Instance { get; } = new();

    public ILoadedHardware Load(HardwareLoadRequest request)
    {
        ArgumentNullException.ThrowIfNull(request);
        var selectedProject = SelectedProject.From(request.Project);

        var profile = BoardTreeLoader.Load(
            request.BoardManifestPath,
            request.SocManifestPath,
            selectedProject,
            request.ExtraModuleManifestPaths);
        var selectedModuleRoots = BuildSelectedModuleRoots(request, profile);
        var promptless = NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(null, selectedModuleRoots);
        return new NuttXLoadedHardware(profile, request.ConfigName, promptless);
    }

    public ILoadedHardware? LoadFromWorkspace(IWorkspaceSession session)
    {
        ArgumentNullException.ThrowIfNull(session);
        if (session is not ConfigWorkspace ws)
            throw new ArgumentException("Expected a NuttX ConfigWorkspace session.", nameof(session));
        var profile = ws.LoadBoardProfileInProcess();
        return profile == null
            ? null
            : new NuttXLoadedHardware(
                profile,
                ws.Profile,
                NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(null, ws.GetModuleSidecarRoots()));
    }

    private static string? TryResolveTypedDriversDir(IEnumerable<string?> hintPaths)
    {
        foreach (string? hint in hintPaths)
        {
            if (string.IsNullOrWhiteSpace(hint))
                continue;
            string full = Path.GetFullPath(hint);
            string? start = File.Exists(full) ? Path.GetDirectoryName(full) : full;
            for (string? cur = start; !string.IsNullOrWhiteSpace(cur); cur = Path.GetDirectoryName(cur))
            {
                string viaNuttx = Path.Combine(cur, "nuttx", "drivers", "typed");
                if (Directory.Exists(viaNuttx) && File.Exists(Path.Combine(cur, "nuttx", "CSConfig.cs")))
                    return Path.GetFullPath(viaNuttx);

                string direct = Path.Combine(cur, "drivers", "typed");
                if (Directory.Exists(direct) && File.Exists(Path.Combine(cur, "CSConfig.cs")))
                    return Path.GetFullPath(direct);
            }
        }

        if (NuttXSidecarProvider.TryResolveDefaultRepoRoot() is { } repoRoot)
        {
            string fallback = Path.Combine(repoRoot, "nuttx", "drivers", "typed");
            if (Directory.Exists(fallback))
                return Path.GetFullPath(fallback);
        }

        return null;
    }

    internal static IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> BuildDefaultSelectedModuleRoots(
        HardwareProfile profile)
    {
        var roots = new List<(string LogicalPrefix, string DirectoryPath)>();
        var seenDirs = new HashSet<string>(
            OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);

        void AddRoot(string prefix, string dir)
        {
            if (string.IsNullOrWhiteSpace(dir) || !Directory.Exists(dir))
                return;
            string fullDir = Path.GetFullPath(dir);
            if (seenDirs.Add(fullDir))
                roots.Add((prefix, fullDir));
        }

        if (TryResolveTypedDriversDir(profile.SelectedModuleRoots.Select(r => (string?)r.DirectoryPath)) is { } typedDir)
            AddRoot("nuttx/drivers/typed", typedDir);

        foreach (var (prefix, dir) in profile.SelectedModuleRoots)
            AddRoot(prefix, dir);
        return roots;
    }

    private static IReadOnlyList<(string LogicalPrefix, string DirectoryPath)> BuildSelectedModuleRoots(
        HardwareLoadRequest request,
        HardwareProfile profile)
    {
        var roots = new List<(string LogicalPrefix, string DirectoryPath)>();
        var seenDirs = new HashSet<string>(
            OperatingSystem.IsWindows() ? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal);

        void AddRoot(string prefix, string dir)
        {
            if (string.IsNullOrWhiteSpace(dir) || !Directory.Exists(dir))
                return;
            string fullDir = Path.GetFullPath(dir);
            if (seenDirs.Add(fullDir))
                roots.Add((prefix, fullDir));
        }

        IEnumerable<string?> hintPaths = new string?[] { request.SocManifestPath, request.BoardManifestPath }
            .Concat(request.ExtraModuleManifestPaths ?? [])
            .Concat(profile.SelectedModuleRoots.Select(r => (string?)r.DirectoryPath));
        if (TryResolveTypedDriversDir(hintPaths) is { } typedDir)
            AddRoot("nuttx/drivers/typed", typedDir);

        void AddManifest(string? manifestPath)
        {
            if (string.IsNullOrWhiteSpace(manifestPath))
                return;
            string full = Path.GetFullPath(manifestPath);
            string? dir = Path.GetDirectoryName(full);
            if (string.IsNullOrWhiteSpace(dir) || !Directory.Exists(dir))
                return;
            string prefix = "modules/" + Path.GetFileName(dir);
            if (File.Exists(full))
            {
                try
                {
                    using var doc = System.Text.Json.JsonDocument.Parse(File.ReadAllBytes(full));
                    if (doc.RootElement.TryGetProperty("id", out var idProp) &&
                        idProp.ValueKind == System.Text.Json.JsonValueKind.String &&
                        idProp.GetString() is { Length: > 0 } modId)
                    {
                        prefix = "modules/" + modId;
                    }
                }
                catch
                {
                }
            }
            AddRoot(prefix, dir);
        }

        AddManifest(request.SocManifestPath);
        AddManifest(request.BoardManifestPath);
        if (request.ExtraModuleManifestPaths != null)
        {
            foreach (string extra in request.ExtraModuleManifestPaths)
                AddManifest(extra);
        }
        foreach (var (prefix, dir) in profile.SelectedModuleRoots)
            AddRoot(prefix, dir);
        return roots;
    }

    public static HardwareFactsModel CreateFacts(
        HardwareProfile profile,
        IReadOnlyList<(string Symbol, string LogicalSource)>? promptlessDriverSymbols = null)
    {
        var platform = profile.MainPlatform;
        var symbols = new Dictionary<string, HardwareSymbolFact>(StringComparer.Ordinal);
        foreach (var s in profile.ConfigSymbols.Values)
        {
            ConfigValueType type = s.Type switch
            {
                NuttXSymbolType.Bool => ConfigValueType.Bool,
                NuttXSymbolType.Tristate => ConfigValueType.Tristate,
                NuttXSymbolType.Int => ConfigValueType.Int,
                NuttXSymbolType.Hex => ConfigValueType.Hex,
                _ => ConfigValueType.String
            };
            string src = s.Source is { Length: > 0 } ? s.Source : "board.cs";
            symbols[s.Name] = new HardwareSymbolFact(s.Name, type, s.Value, src);
        }

        var requirements = new Dictionary<string, HardwareRequirementFact>(StringComparer.Ordinal);
        foreach (var r in profile.ConfigRequirements)
            requirements[r.Symbol] = new HardwareRequirementFact(r.Symbol, r.DefaultValue, r.Required, r.Sources);

        if (promptlessDriverSymbols != null)
        {
            foreach (var (sym, _) in promptlessDriverSymbols)
            {
                if (!symbols.ContainsKey(sym) && !requirements.ContainsKey(sym))
                {
                    symbols[sym] = new HardwareSymbolFact(
                        sym,
                        ConfigValueType.Bool,
                        "n",
                        "board.cs: not in Devices or Firmware.AlsoSupport");
                }
            }
        }

        string arch = platform.Chip.Architecture;
        string archFamily = profile.ArchFamily;
        bool ModuleFilter(string source)
        {
            if (source.StartsWith("nuttx/arch/", StringComparison.Ordinal) &&
                source != "nuttx/arch/CSConfig.cs" &&
                source != $"nuttx/arch/{arch}/CSConfig.cs" &&
                !source.StartsWith($"nuttx/arch/{arch}/src/common/", StringComparison.Ordinal) &&
                (archFamily.Length == 0 ||
                 !source.StartsWith($"nuttx/arch/{arch}/src/{archFamily}/", StringComparison.Ordinal)))
                return false;
            if (source.StartsWith("nuttx/boards/", StringComparison.Ordinal) &&
                source != "nuttx/boards/CSConfig.cs")
                return false;
            return true;
        }

        static HardwareDeviceSummary ToDeviceSummary(IDeviceNode node)
        {
            string summary = NuttXFamilyRegistry.DescribeDevice(node);
            return new HardwareDeviceSummary(
                Name: node.Name,
                Compatible: node.Driver.Compatible,
                Family: node.Family.Name,
                Summary: summary,
                Source: $"{node.Source.File}: {node.Source.Member}");
        }

        static HardwareAliasSummary[] ToAliasSummaries(IPlatform p, IReadOnlyList<(string Alias, FamilyRef Family)>? optionalAliases)
        {
            var deviceMap = p.Devices.ToDictionary(d => d.Name, StringComparer.Ordinal);
            var optionalSet = optionalAliases is null
                ? null
                : new HashSet<string>(optionalAliases.Select(static o => o.Alias), StringComparer.Ordinal);
            var list = new List<HardwareAliasSummary>();
            foreach (var (alias, target) in p.Aliases.Pairs.OrderBy(kv => kv.Key, StringComparer.Ordinal))
            {
                string family = deviceMap.TryGetValue(target, out var dev) ? dev.Family.Name : "";
                bool isOptional = p.Aliases.IsOptional(alias) || (optionalSet is not null && optionalSet.Contains(alias));
                list.Add(new HardwareAliasSummary(alias, family, target, IsOptional: isOptional));
            }
            if (optionalAliases != null)
            {
                foreach (var (optAlias, optFamily) in optionalAliases)
                {
                    if (p.Aliases.ContainsKey(optAlias))
                        continue;
                    list.Add(new HardwareAliasSummary(optAlias, optFamily.Name, TargetDevice: null, IsOptional: true));
                }
            }
            return list.ToArray();
        }

        var viewDevices = platform.Devices.Select(ToDeviceSummary).ToArray();
        var viewAliases = ToAliasSummaries(platform, profile.MainBoard.Firmware.OptionalAliases);
        var viewDerived = profile.DerivedBoards
            .Select(d => new HardwareDerivedBoardSummary(
                Name: d.Platform.BoardName,
                Source: d.SourceFile,
                Devices: d.Platform.Devices.Select(ToDeviceSummary).ToArray(),
                Aliases: ToAliasSummaries(d.Platform, null),
                ConsoleDevice: string.IsNullOrWhiteSpace(d.Platform.Chosen.Console) ? null : d.Platform.Chosen.Console))
            .ToArray();
        var alsoSupported = profile.MainBoard.Firmware.AlsoSupport
            .Select(s => $"{s.Driver.ConfigSymbol} ({s.Driver.Compatible}, max={s.MaxDevices})")
            .ToArray();

        var viewSummary = new HardwareViewSummary(
            MainBoardName: platform.BoardName,
            ChipName: profile.Part,
            Architecture: string.IsNullOrEmpty(archFamily) ? arch : $"{arch} ({archFamily})",
            ConsoleDevice: string.IsNullOrWhiteSpace(platform.Chosen.Console) ? null : platform.Chosen.Console,
            Devices: viewDevices,
            Aliases: viewAliases,
            DerivedBoards: viewDerived,
            AlsoSupportedDrivers: alsoSupported);

        return new HardwareFactsModel
        {
            Identity = profile.BoardId,
            Fingerprint = profile.Fingerprint(),
            SourceLabel = "board.cs",
            Symbols = symbols,
            Requirements = requirements,
            SupersededChoicePrefixes = ["ARCH_CHIP_", "ARCH_BOARD_"],
            ViewSummary = viewSummary,
            ModuleFilter = ModuleFilter
        };
    }
}
