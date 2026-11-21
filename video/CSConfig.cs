using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Video;

internal sealed class VideoMenu : Menu
{
    public Config<bool> Video { get; private set; } = null!;

    internal VideoMenu()
    {
        this.Comment("Video subsystem");

        Video = this.Config<bool>("VIDEO")
            .Prompt("Video Support")
            .Default(false)
            .Help("Enables overall support for Video library.");

        if (Video.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Video.Videomode.VideomodeMenu>();
        }
    }
}
