using Nuttx.DeviceTree;

namespace CSConfig.Runtime;

public sealed class HardwareProfile
{
    public IPlatformHardware Hardware { get; }
    public IReadOnlyDictionary<string, ConfigSymbol> ConfigSymbols { get; }
    public IReadOnlyList<ConfigRequirement> ConfigRequirements { get; }
    public bool RequiresDma => ConfigRequirements.Any(r => r.Symbol == "OS_DMA" && r.Required);
    public string? ArchFamily => !string.IsNullOrEmpty(Hardware.ArchFamily)
        ? Hardware.ArchFamily
        : (ConfigSymbols.TryGetValue("ARCH_FAMILY", out var s) ? s.Value : null);

    private HardwareProfile(IPlatformHardware hardware,
        IReadOnlyDictionary<string, ConfigSymbol> configSymbols,
        IReadOnlyList<ConfigRequirement> configRequirements)
    {
        Hardware = hardware;
        ConfigSymbols = configSymbols;
        ConfigRequirements = configRequirements;
    }

    public static HardwareProfile From(IPlatformHardware hardware)
    {
        hardware.Validate();
        if (hardware.Errata.Length != 0)
            throw new InvalidDataException($"Unsupported startup errata for {hardware.NuttxPart}: {string.Join(", ", hardware.Errata)}");

        var symbols = hardware.ConfigSymbols.ToDictionary(s => s.Name, s => s, StringComparer.Ordinal);
        if (symbols.Count == 0)
            throw new InvalidDataException($"Platform hardware for {hardware.Board} has no derived ConfigSymbols.");

        var requirements = MergeRequirements(hardware);
        return new HardwareProfile(hardware, symbols, requirements);
    }

    private static List<ConfigRequirement> MergeRequirements(IPlatformHardware hardware)
    {
        var order = new List<string>();
        var merged = new Dictionary<string, (bool DefaultValue, bool Required, List<string> Sources)>(StringComparer.Ordinal);

        void Add(ConfigRequirement req)
        {
            if (!merged.TryGetValue(req.Symbol, out var entry))
            {
                order.Add(req.Symbol);
                entry = (false, false, []);
            }
            foreach (string src in req.Sources)
                if (!entry.Sources.Contains(src, StringComparer.Ordinal))
                    entry.Sources.Add(src);
            merged[req.Symbol] = (entry.DefaultValue || req.DefaultValue, entry.Required || req.Required, entry.Sources);
        }

        foreach (var node in hardware.EnabledNodes)
            foreach (var req in node.GetConfigRequirements(hardware))
                Add(req);
        if (hardware.Nodes.Count == 0)
            foreach (var req in hardware.ConfigRequirements)
                Add(req);
        else
            foreach (var req in hardware.ConfigRequirements.Where(r => !merged.ContainsKey(r.Symbol)))
                Add(req);

        return order.Select(symbol =>
        {
            var (defaultValue, required, sources) = merged[symbol];
            return new ConfigRequirement(symbol, defaultValue, required, sources.ToArray());
        }).ToList();
    }

    public string[] RequirementSources(string key) =>
        ConfigRequirements.FirstOrDefault(r => r.Symbol == key)?.Sources ?? [];
}

public sealed partial class ConvertedConfig
{
    string? boardIdentity;
    internal HardwareProfile? HardwareProfile { get; private set; }
    enum BootSource { BuiltIn, ExternalDtb }

    public static ConvertedConfig LoadBoard(string sourceRoot, string boardConfig, IPlatformHardware? hardware = null,
        ConfigModule[]? selected = null, string? defconfig = null) =>
        LoadBoard(sourceRoot, boardConfig, selected, defconfig, hardware == null ? null : HardwareProfile.From(hardware));

    internal static ConvertedConfig LoadBoard(string sourceRoot, string boardConfig,
        ConfigModule[]? selected, string? defconfig, HardwareProfile? profile)
    {
        if (profile != null)
        {
            var hardware = profile.Hardware;
            if (!boardConfig.StartsWith(hardware.Board + ":", StringComparison.Ordinal))
                throw new InvalidDataException($"Board {hardware.Board} does not match configuration {boardConfig}.");

            var model = new ConvertedConfig
            {
                boardIdentity = boardConfig.Replace(':', '/'),
                userProfile = boardConfig,
                HardwareProfile = profile
            };

            model.Register("nuttx/tools/CSConfig/Runtime/BoardProfiles.cs", menu =>
            {
                menu.Menu($"{hardware.Board} hardware and boot configuration", section =>
                {
                    foreach (var node in hardware.EnabledNodes)
                        section.Comment(node.Summary);

                    var boot = section.Choice<BootSource>("BOOT_SOURCE", choice =>
                    {
                        choice.Prompt("Boot source");
                        choice.Option(BootSource.BuiltIn, "BOOT_SOURCE_BUILTIN", "Built-in");
                        choice.Option(BootSource.ExternalDtb, "BOOT_SOURCE_EXTERNAL", "External DTB");
                        choice.Default(BootSource.BuiltIn);
                    });
                    section.Config("EXPORT_DTB", "Also export board.dtb", false);
                    var location = section.Config("EXTERNAL_DTB_LOCATION", "Bootloader DTB handoff", "bootloader:dtb");
                    section.Require(() => !boot.Is(BootSource.ExternalDtb) || SupportedHandoff(location.Value),
                        "External DTB boot needs a bootloader:<name> handoff. This board has no early storage driver.");

                    foreach (var req in profile.ConfigRequirements)
                    {
                        var setting = section.Config(req.Symbol, req.Symbol, req.DefaultValue);
                        if (req.Required && req.Reason is { Length: > 0 } reason)
                            section.Require(() => setting.Value, $"{reason} requires CONFIG_{req.Symbol}=y.");
                    }
                });
            });

            model.ReadFile("nuttx/tools/CSConfig/Runtime/BoardProfiles.cs", null);
            if (selected != null)
            {
                model.RegisterSelected(selected);
                model.ReadFile("nuttx/CSConfig.cs", null);
                model.ReadSelectedRoots("modules/", null);
            }
            else
            {
                SidecarCatalogLoader.RegisterRepo(Path.GetFullPath(Path.Combine(sourceRoot, "..")), model.Register);
                SidecarIndex.RegisterMenus(model.appMenus.Add);
                model.ReadFile("nuttx/CSConfig.cs", null);
            }

            var missingHardwareSymbols = profile.ConfigSymbols.Values
                .Where(s => !model.symbols.ContainsKey(s.Name))
                .ToArray();
            if (missingHardwareSymbols.Length > 0)
            {
                const string hwSource = "nuttx/tools/CSConfig/Runtime/DeviceTreeSymbols.cs";
                model.Register(hwSource, menu =>
                {
                    foreach (var sym in missingHardwareSymbols)
                        DefineHardwareSymbol(menu, sym);
                });
                model.ReadFile(hwSource, null);
            }

            model.Finish(defconfig);
            if (defconfig == null) model.CaptureBoardDefaults();
            return model;
        }

        // sim configs share the same compiled architecture and board declarations.
        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Select a board with a device-tree author or sim:<config>.");
        string path = defconfig ?? Path.Combine(sourceRoot, "boards", "sim", "sim", "sim", "configs", parts[1], "defconfig");
        if (!File.Exists(path)) throw new FileNotFoundException($"No defconfig for {boardConfig}: {path}");
        var simModel = new ConvertedConfig { boardIdentity = "sim/" + parts[1], userProfile = boardConfig };
        if (selected == null)
        {
            SidecarCatalogLoader.RegisterRepo(Path.GetFullPath(Path.Combine(sourceRoot, "..")), simModel.Register);
            SidecarIndex.RegisterMenus(simModel.appMenus.Add);
        }
        else simModel.RegisterSelected(selected);
        simModel.ReadFile("nuttx/CSConfig.cs", null);
        if (selected != null) simModel.ReadSelectedRoots("modules/", null);
        simModel.Finish(path);
        return simModel;
    }

    private static void DefineHardwareSymbol(IMenu menu, ConfigSymbol sym)
    {
        switch (sym.Type)
        {
            case "bool":
                menu.Computed(sym.Name, "", () => sym.Value == "y");
                break;
            case "tristate":
                menu.Computed(sym.Name, "", () => sym.Value switch
                {
                    "y" => Tristate.Yes,
                    "m" => Tristate.Module,
                    _ => Tristate.No
                });
                break;
            case "int":
                menu.Computed(sym.Name, "", () => int.Parse(sym.Value, System.Globalization.CultureInfo.InvariantCulture));
                break;
            case "hex":
                menu.Computed(sym.Name, "", () => new Hex(ulong.Parse(
                    sym.Value.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? sym.Value.AsSpan(2) : sym.Value.AsSpan(),
                    System.Globalization.NumberStyles.HexNumber, System.Globalization.CultureInfo.InvariantCulture)));
                break;
            default:
                menu.Computed(sym.Name, "", () => sym.Value);
                break;
        }
    }

    static bool SupportedHandoff(string location)
    {
        const string prefix = "bootloader:";
        return location.StartsWith(prefix, StringComparison.Ordinal) && location.Length > prefix.Length &&
            location[prefix.Length..].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_' or '.');
    }

    bool selectedWorkspace;

    void RegisterSelected(ConfigModule[] descriptions)
    {
        selectedWorkspace = true;
        foreach (var module in descriptions)
            Register(module.Source, module.Define);
    }

    void ReadSelectedRoots(string prefix, ConfigNode? parent)
    {
        foreach (string path in files.Keys.Where(key => key.StartsWith(prefix, StringComparison.Ordinal)
            && key.EndsWith("/CSConfig.cs", StringComparison.Ordinal))
            .OrderBy(key => key.Count(c => c == '/')).ThenBy(key => key, StringComparer.Ordinal).ToArray())
            if (!reached.Contains(path)) ReadFile(path, parent);
    }

    void CaptureBoardDefaults()
    {
        baseline.Clear();
        foreach (var pair in Settings()) baseline.Add(pair.Key, pair.Value);
    }
}
