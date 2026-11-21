using Nuttx.CSConfig;
using Nuttx.CSConfig.Staging;

namespace CSConfig.Runtime;

public sealed partial class ConvertedConfig
{
    const string H723UartProfile = "ics-stm32h723zg:typed-base";
    string? boardIdentity;

    public static ConvertedConfig LoadBoard(string sourceRoot, string boardConfig, string? boardOutput = null,
        ConfigModule[]? selected = null, string? defconfig = null)
    {
        if (boardConfig == H723UartProfile)
        {
            if (boardOutput == null) throw new ArgumentException("The ICS H723 UART profile requires the board author's output directory.");
            var profile = StagingProfile.Load(boardOutput);
            var schema = new ConfigSchema();
            profile.Define(schema);
            var uart = new ConvertedConfig { boardIdentity = H723UartProfile };
            uart.Register("nuttx/tools/CSConfig/ConvertedRuntime/BoardProfiles.cs", menu =>
            {
                menu.Menu("ICS H723 UART software configuration", section =>
                {
                    section.Comment($"{profile.Facts.Part} — UART RX {profile.Facts.UartRx}, TX {profile.Facts.UartTx}");
                    foreach (var item in schema.Describe())
                    {
                        string key = item.Name["CONFIG_".Length..];
                        var setting = section.Config<bool>(key, key, item.Default == "y");
                        if (item.RequiredReason is { } reason)
                            section.Require(() => setting.Value, reason);
                    }
                });
            });
            uart.ReadFile("nuttx/tools/CSConfig/ConvertedRuntime/BoardProfiles.cs", null);
            if (selected != null)
            {
                uart.RegisterSelected(selected);
                uart.ReadSelectedRoots("apps/", null);
                uart.ReadSelectedRoots("modules/", null);
            }
            uart.Finish(null);
            uart.CaptureBoardDefaults();
            return uart;
        }

        // sim configs share the same compiled architecture and board declarations.
        string[] parts = boardConfig.Split(':');
        if (parts.Length != 2 || parts[0] != "sim" || parts[1].Length == 0 ||
            !parts[1].All(c => char.IsAsciiLetterOrDigit(c) || c is '-' or '_'))
            throw new ArgumentException($"Unsupported board configuration '{boardConfig}'. Use sim:<config> or {H723UartProfile}.");
        string path = defconfig ?? Path.Combine(sourceRoot, "boards", "sim", "sim", "sim", "configs", parts[1], "defconfig");
        if (!File.Exists(path)) throw new FileNotFoundException($"No defconfig for {boardConfig}: {path}");
        var model = new ConvertedConfig { boardIdentity = "sim/" + parts[1] };
        if (selected == null)
        {
            SidecarIndex.Register(model.Register);
            SidecarIndex.RegisterMenus(model.appMenus.Add);
        }
        else model.RegisterSelected(selected);
        model.ReadFile("nuttx/CSConfig.cs", null);
        if (selected != null) model.ReadSelectedRoots("modules/", null);
        model.Finish(path);
        return model;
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
