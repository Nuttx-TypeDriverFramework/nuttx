using System.Reflection;
using CSConfig.Hardware;

namespace CSConfig.NuttX.Families;

public interface IDmaTransportNode
{
    bool UsesDmaTransport { get; }
}

public interface IExtraConfigNode
{
    IReadOnlyList<string> ExtraConfigSymbols { get; }
}

public static class NuttXFamilyRegistry
{
    public static IReadOnlyList<IFamilyPackage> All { get; } = DiscoverPackages();

    private static readonly Dictionary<string, IFamilyPackage> PackageByKey =
        All.ToDictionary(p => p.Family.Name, StringComparer.OrdinalIgnoreCase);

    private static readonly Dictionary<string, int> OrderByKey = BuildOrderMap();

    private static IReadOnlyList<IFamilyPackage> DiscoverPackages()
    {
        var pkgs = new List<IFamilyPackage>();
        foreach (Type type in typeof(NuttXFamilyRegistry).Assembly.GetTypes())
        {
            if (!type.IsClass || type.IsAbstract || !typeof(IFamilyPackage).IsAssignableFrom(type))
                continue;

            var pkgProp = type.GetProperty("Package", BindingFlags.Public | BindingFlags.Static);
            if (pkgProp?.GetValue(null) is IFamilyPackage pkg)
                pkgs.Add(pkg);
        }

        pkgs.Sort(static (a, b) =>
        {
            int cmp = a.TeardownOrder.CompareTo(b.TeardownOrder);
            return cmp != 0 ? cmp : StringComparer.Ordinal.Compare(a.Family.Name, b.Family.Name);
        });

        return pkgs;
    }

    private static Dictionary<string, int> BuildOrderMap()
    {
        var map = new Dictionary<string, int>(StringComparer.OrdinalIgnoreCase)
        {
            [NoneFamily.Ref.Name] = 0
        };
        for (int i = 0; i < All.Count; i++)
            map[All[i].Family.Name] = i + 1;
        return map;
    }

    public static bool TryGetPackage(FamilyRef? family, out IFamilyPackage package)
    {
        if (family is not null && TryGetPackage(family.Name, out package))
            return true;

        package = null!;
        return false;
    }

    public static bool TryGetPackage(string? familyName, out IFamilyPackage package)
    {
        if (!string.IsNullOrWhiteSpace(familyName) &&
            PackageByKey.TryGetValue(familyName, out var pkg))
        {
            package = pkg;
            return true;
        }

        package = null!;
        return false;
    }

    public static bool IsSupported(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) &&
        (string.Equals(familyName, NoneFamily.Ref.Name, StringComparison.OrdinalIgnoreCase) ||
         PackageByKey.ContainsKey(familyName));

    public static string MapCFamilyEnumMacro(string? familyName)
    {
        if (string.Equals(familyName, NoneFamily.Ref.Name, StringComparison.OrdinalIgnoreCase))
            return "OS_FAMILY_NONE";
        if (TryGetPackage(familyName, out var pkg))
            return pkg.CFamilyEnumMacro;

        throw new InvalidDataException($"OSCFG_TOPOLOGY: Unsupported family '{familyName}' in TypedFirmwareEmitter.");
    }

    public static int GetInitOrder(string? familyName) =>
        !string.IsNullOrWhiteSpace(familyName) && OrderByKey.TryGetValue(familyName, out int order)
            ? order
            : int.MaxValue;

    public static bool IsSessionParked(string? familyName) =>
        TryGetPackage(familyName, out var pkg) && pkg.IsSessionParked;

    public static bool SupportsConsole(string? familyName) =>
        TryGetPackage(familyName, out var pkg) && pkg.SupportsConsole;

    public static string MapConsoleOps(string? familyName) =>
        TryGetPackage(familyName, out var pkg) &&
        pkg.SupportsConsole &&
        !string.IsNullOrWhiteSpace(pkg.ConsoleOpsSymbol)
            ? $"&{pkg.ConsoleOpsSymbol}"
            : "NULL";

    public static string MapResetFunction(string? familyName) =>
        TryGetPackage(familyName, out var pkg) && !string.IsNullOrWhiteSpace(pkg.ResetFunction)
            ? pkg.ResetFunction
            : "NULL";

    public static string MapPostBootFunction(string? familyName) =>
        TryGetPackage(familyName, out var pkg) && !string.IsNullOrWhiteSpace(pkg.PostBootFunction)
            ? pkg.PostBootFunction
            : "NULL";

    public static string MapPosixBridgePathFunction(string? familyName) =>
        TryGetPackage(familyName, out var pkg) && !string.IsNullOrWhiteSpace(pkg.PosixBridgePathFunction)
            ? pkg.PosixBridgePathFunction
            : "NULL";

    public static string DescribeDevice(IDeviceNode node)
    {
        ArgumentNullException.ThrowIfNull(node);
        if (TryGetPackage(node.Family, out var pkg) && pkg.DescribeDevice(node) is { Length: > 0 } summary)
            return summary;

        return node.Driver.Compatible;
    }
}
