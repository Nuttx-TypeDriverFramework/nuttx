namespace CSConfig.Runtime;

// Project-configured hosts load the selected declarations from the build directory.
public static partial class SidecarIndex
{
    internal static bool HasBuildMapping(string key) => true;
    public static void Register(Action<string, Action<IMenu>> add) =>
        throw new InvalidOperationException("Open a configured build directory to load its declarations.");
}
