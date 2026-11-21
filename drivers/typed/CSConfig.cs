using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed;

internal sealed class TypedMenu : Menu
{
    public Config<bool> TypedDriverFramework { get; private set; } = null!;

    internal TypedMenu()
    {
        if (Symbols.BuildFlat.Value)
        {
            TypedDriverFramework = this.Config<bool>("TYPED_DRIVER_FRAMEWORK")
                .Prompt("C typed device and driver framework")
                .Default(false)
                .Help("Build the generated-profile typed device registry, session and\nrequest runtime. A product profile must be generated before build.");
        }
    }
}
