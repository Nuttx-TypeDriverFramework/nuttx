using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Cxd56xx.Drivers.Audio;

internal sealed class AudioMenu : Menu
{
    public Config<bool> Cxd56Audio { get; private set; } = null!;

    internal AudioMenu()
    {
        this.Comment("Audio Options");

        Cxd56Audio = this.Config<bool>("CXD56_AUDIO")
            .Prompt("CXD56 SDK Audio Driver")
            .Default(false);
    }
}
