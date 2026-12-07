using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Rtc;

internal sealed class RtcMenu : Menu
{
    public Config<bool> OsRtc { get; private set; } = null!;

    internal RtcMenu()
    {
        OsRtc = this.Config<bool>("OS_RTC")
            .Default(false);
    }
}
