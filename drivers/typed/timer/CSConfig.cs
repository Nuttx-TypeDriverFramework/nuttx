using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Timer;

internal sealed class TimerMenu : Menu
{
    public Config<bool> OsTimer { get; private set; } = null!;

    internal TimerMenu()
    {
        OsTimer = this.Config<bool>("OS_TIMER")
            .Default(false);
    }
}
