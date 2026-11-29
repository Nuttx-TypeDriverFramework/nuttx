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
            promptlessDrivers ?? NuttXSidecarProvider.DiscoverPromptlessDriverSymbols(NuttXSidecarProvider.DefaultRepoRoot));
    }

    public void Validate() => Profile.Validate();
}

public sealed class NuttXHardwareLoader : IHardwareLoader
{
    public static NuttXHardwareLoader Instance { get; } = new();

    public ILoadedHardware Load(HardwareLoadRequest request)
    {
        ArgumentNullException.ThrowIfNull(request);
        SelectedProject? selectedProject = null;
        if (request.Project is { } proj)
        {
            var packages = proj.Modules
                .Append(proj.Kernel)
                .Append(proj.Apps)
                .Select(p => new PackageVersion(p.Id, p.Version))
                .OrderBy(p => p.Id, StringComparer.Ordinal)
                .ToArray();
            selectedProject = new SelectedProject(proj.Board.Module, $"{proj.Board.Name}:{request.ConfigName}", packages);
        }

        var profile = BoardTreeLoader.Load(
            request.BoardManifestPath,
            request.SocManifestPath,
            selectedProject,
            request.ExtraModuleManifestPaths);
        return new NuttXLoadedHardware(profile, request.ConfigName);
    }

    public ILoadedHardware? LoadFromWorkspace(IWorkspaceSession session)
    {
        ArgumentNullException.ThrowIfNull(session);
        if (session is not ConfigWorkspace ws)
            throw new ArgumentException("Expected a NuttX ConfigWorkspace session.", nameof(session));
        var profile = ws.LoadBoardProfileInProcess();
        return profile == null ? null : new NuttXLoadedHardware(profile, ws.Profile);
    }

    internal static HardwareFactsModel CreateFacts(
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
            string summary = node switch
            {
                UartNodeBase uart when !uart.IsRxEnabled =>
                    $"{uart.Line.Baudrate} bps, TX:{uart.TxTransport}, RX:Disabled",
                UartNodeBase uart when uart.TxTransport == uart.RxTransport =>
                    $"{uart.Line.Baudrate} bps, {uart.RxMode.Kind}, {uart.TxTransport}",
                UartNodeBase uart =>
                    $"{uart.Line.Baudrate} bps, {uart.RxMode.Kind}, TX:{uart.TxTransport}/RX:{uart.RxTransport}",
                SpiBusNodeBase spi =>
                    $"{spi.MaxHz / 1_000_000.0:0.##} MHz, {spi.Transport}",
                _ => node.Driver.Compatible
            };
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
            var list = new List<HardwareAliasSummary>();
            foreach (var (alias, target) in p.Aliases.OrderBy(kv => kv.Key, StringComparer.Ordinal))
            {
                string family = deviceMap.TryGetValue(target, out var dev) ? dev.Family.Name : "";
                list.Add(new HardwareAliasSummary(alias, family, target, IsOptional: false));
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
