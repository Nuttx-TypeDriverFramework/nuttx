using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Console;

internal sealed class ConsoleMenu : Menu
{
    public Config<bool> OsConsole { get; private set; } = null!;

    internal ConsoleMenu()
    {
        if (Symbols.OsUart.Value && Symbols.DevConsole.Value)
        {
            OsConsole = this.Config<bool>("OS_CONSOLE")
                .Prompt("Typed UART /dev/console adapter")
                .Default(true)
                .Help("Bind /dev/console to the chosen typed UART device.");
        }
    }
}
