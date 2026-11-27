using CSConfig.Config;

namespace CSConfig.NuttX;

public sealed class NuttXSymbolFormat : ISymbolFormat
{
    public static NuttXSymbolFormat Instance { get; } = new();

    public string Prefix => "CONFIG_";
    public string? IdentitySymbol => "BASE_DEFCONFIG";
    public string SymbolDisplayLabel => "Kconfig 符号";

    public string FormatSymbol(string rawName) =>
        rawName.StartsWith("CONFIG_", StringComparison.Ordinal) ? rawName : "CONFIG_" + rawName;

    public string StripPrefix(string name) =>
        name.StartsWith("CONFIG_", StringComparison.Ordinal) ? name[7..] : name;

    public bool HasPrefix(string name) =>
        name.StartsWith("CONFIG_", StringComparison.Ordinal) && name.Length > 7;
}
