using System.Globalization;
using System.Text.RegularExpressions;

namespace Nuttx.PlatformConfig.Compiler;

internal sealed record LinkerMemoryWindow(string Name, ulong Origin,
    ulong Length, string Permissions);

internal static partial class LinkerMemoryReader
{
    [GeneratedRegex(@"/\*.*?\*/", RegexOptions.Singleline | RegexOptions.CultureInvariant)]
    private static partial Regex BlockComments();
    [GeneratedRegex(@"\bMEMORY\s*\{(?<body>[^{}]*)\}",
        RegexOptions.Singleline | RegexOptions.CultureInvariant)]
    private static partial Regex MemoryBlock();
    [GeneratedRegex(@"^\s*(?<name>[A-Za-z_][A-Za-z0-9_]*)\s*\((?<perms>[rwxai!]+)\)\s*:\s*ORIGIN\s*=\s*(?<origin>0[xX][0-9A-Fa-f]+|[0-9]+)\s*,\s*LENGTH\s*=\s*(?<length>0[xX][0-9A-Fa-f]+|[0-9]+)(?<scale>[KMG]?)\s*;?\s*$",
        RegexOptions.CultureInvariant)]
    private static partial Regex LiteralWindow();

    internal static IReadOnlyList<LinkerMemoryWindow> Read(string path)
    {
        var source = BlockComments().Replace(File.ReadAllText(path), "");
        var blocks = MemoryBlock().Matches(source);
        if (blocks.Count != 1)
            throw Bad("selected linker script lacks one literal MEMORY block");
        var rows = new List<LinkerMemoryWindow>();
        var names = new HashSet<string>(StringComparer.Ordinal);
        foreach (var raw in blocks[0].Groups["body"].Value.Split('\n'))
        {
            var line = raw.TrimEnd('\r');
            if (string.IsNullOrWhiteSpace(line)) continue;
            var match = LiteralWindow().Match(line);
            if (!match.Success || !names.Add(match.Groups["name"].Value))
                throw Bad("selected linker MEMORY row is not a unique literal interval");
            var origin = Number(match.Groups["origin"].Value);
            var length = checked(Number(match.Groups["length"].Value) *
                (match.Groups["scale"].Value switch
                {
                    "K" => 1024UL, "M" => 1024UL * 1024,
                    "G" => 1024UL * 1024 * 1024, "" => 1UL,
                    _ => throw Bad("invalid linker length unit")
                }));
            if (length == 0 || origin > ulong.MaxValue - length)
                throw Bad("selected linker MEMORY interval overflows");
            rows.Add(new(match.Groups["name"].Value, origin, length,
                match.Groups["perms"].Value));
        }
        if (rows.Count == 0) throw Bad("selected linker MEMORY has no rows");
        return rows;
    }

    private static ulong Number(string value) =>
        value.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ?
        ulong.Parse(value.AsSpan(2), NumberStyles.HexNumber,
            CultureInfo.InvariantCulture) :
        ulong.Parse(value, NumberStyles.None, CultureInfo.InvariantCulture);

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BUDGET: {detail}");
}
