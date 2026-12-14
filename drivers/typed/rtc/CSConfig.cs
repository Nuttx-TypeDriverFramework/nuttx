using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Rtc;

internal sealed class RtcMenu : Menu
{
    private static readonly Symbol<bool> UpstreamRtc = new("RTC");

    public Config<bool> OsRtc { get; private set; } = null!;

    internal RtcMenu()
    {
        if (!UpstreamRtc.Value)
        {
            OsRtc = this.Config<bool>("OS_RTC")
                .Default(false);
        }
    }
}
