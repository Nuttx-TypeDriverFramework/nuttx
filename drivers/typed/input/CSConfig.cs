using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Input;

internal sealed class InputMenu : Menu
{
    public Config<bool> OsInput { get; private set; } = null!;

    internal InputMenu()
    {
        OsInput = this.Config<bool>("OS_INPUT")
            .Default(false);
    }
}
