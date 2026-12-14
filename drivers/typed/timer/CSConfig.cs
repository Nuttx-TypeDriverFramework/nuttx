using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Timer;

internal sealed class TimerMenu : Menu
{
    private static readonly Symbol<bool> UpstreamTimer = new("TIMER");
    private static readonly Symbol<bool> UpstreamTimerArch = new("TIMER_ARCH");
    private static readonly Symbol<bool> UpstreamOneshot = new("ONESHOT");
    private static readonly Symbol<bool> UpstreamCapture = new("CAPTURE");
    private static readonly Symbol<bool> UpstreamSensorsQencoder = new("SENSORS_QENCODER");

    public Config<bool> OsTimer { get; private set; } = null!;

    internal TimerMenu()
    {
        if ((!UpstreamTimer.Value || UpstreamTimerArch.Value) &&
            !UpstreamOneshot.Value &&
            !UpstreamCapture.Value &&
            !UpstreamSensorsQencoder.Value)
        {
            OsTimer = this.Config<bool>("OS_TIMER")
                .Default(false);
        }
    }
}
