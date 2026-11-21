using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.S698pm.S698pmDkit;

internal sealed class S698pmDkitMenu : Menu
{
    public Config<bool> S698pmDkitWdg { get; private set; } = null!;
    public Config<int> S698pmDkitWdgTimeout { get; private set; } = null!;
    public Config<bool> S698pmDkitWdgThread { get; private set; } = null!;
    public Config<string> S698pmDkitWdgThreadName { get; private set; } = null!;
    public Config<int> S698pmDkitWdgThreadInterval { get; private set; } = null!;
    public Config<int> S698pmDkitWdgThreadPriority { get; private set; } = null!;
    public Config<int> S698pmDkitWdgThreadStacksize { get; private set; } = null!;

    internal S698pmDkitMenu()
    {
        if (Symbols.ArchBoardCustom.Value)
        {
            if (Symbols.S698pmWdg.Value)
            {
                if (Symbols.Watchdog.Value)
                {
                    S698pmDkitWdg = this.Config<bool>("S698PM_DKIT_WDG")
                        .Prompt("s698pm-dkit wdg kicker support");
                }
            }

            if (S698pmDkitWdg.Value)
            {
                S698pmDkitWdgTimeout = this.Config<int>("S698PM_DKIT_WDG_TIMEOUT")
                    .Prompt("s698pm-dkit wdg Timeout (ms)")
                    .Default(1000)
                    .Help("Watchdog timeout value in milliseconds.");
            }

            if (S698pmDkitWdg.Value)
            {
                S698pmDkitWdgThread = this.Config<bool>("S698PM_DKIT_WDG_THREAD")
                    .Prompt("Watchdog Daemon Thread");

                if (S698pmDkitWdgThread.Value)
                {
                    S698pmDkitWdgThreadName = this.Config<string>("S698PM_DKIT_WDG_THREAD_NAME")
                        .Prompt("Watchdog Thread Name")
                        .Default("wdog");

                    S698pmDkitWdgThreadInterval = this.Config<int>("S698PM_DKIT_WDG_THREAD_INTERVAL")
                        .Prompt("Watchdog Thread Interval (ms)")
                        .Default(500);

                    S698pmDkitWdgThreadPriority = this.Config<int>("S698PM_DKIT_WDG_THREAD_PRIORITY")
                        .Prompt("Watchdog Thread Priority")
                        .Default(200);

                    S698pmDkitWdgThreadStacksize = this.Config<int>("S698PM_DKIT_WDG_THREAD_STACKSIZE")
                        .Prompt("Watchdog Thread Stacksize")
                        .Default(2048);
                }
            }
        }
    }
}
