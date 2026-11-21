using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Video.Videomode;

internal sealed class VideomodeMenu : Menu
{
    public Config<bool> VideoEdid { get; private set; } = null!;

    internal VideomodeMenu()
    {
        VideoEdid = this.Config<bool>("VIDEO_EDID")
            .Prompt("EDID / Videomode Support")
            .Default(false)
            .Help("Enable support for managing EDID data EDID (Extended Display\nIdentification Data).");
    }
}
