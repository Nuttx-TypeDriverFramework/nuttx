using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Console;

internal sealed class ConsoleMenu : Menu
{
    public Config<bool> OsConsole { get; private set; } = null!;
    public Config<int> OsConsoleMaxPollwaiters { get; private set; } = null!;

    internal ConsoleMenu()
    {
        if (Symbols.TypedDriverFramework.Value && Symbols.DevConsole.Value)
        {
            OsConsole = this.Config<bool>("OS_CONSOLE")
                .Prompt("Typed /dev/console transport adapter")
                .Default(true)
                .Help("Bind /dev/console to the chosen console-capable typed device (e.g. UART or USB CDC-ACM).");

            if (OsConsole.Value)
            {
                OsConsoleMaxPollwaiters = this.Config<int>("OS_CONSOLE_MAX_POLLWAITERS")
                    .Prompt("Maximum concurrent /dev/console poll waiters")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                    .Help("Maximum number of tasks that may concurrently poll() on /dev/console.");
            }
        }
    }
}
