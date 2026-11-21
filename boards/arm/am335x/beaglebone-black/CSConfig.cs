using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Am335x.BeagleboneBlack;

internal sealed class BeagleboneBlackMenu : Menu
{
    public Config<string> BeagleboneVideomode { get; private set; } = null!;

    internal BeagleboneBlackMenu()
    {
        if (Symbols.ArchBoardBeagleboneBlack.Value)
        {
            if (!Symbols.LcdTda19988.Value || !Symbols.Am335xI2c2.Value)
            {
                BeagleboneVideomode = this.Config<string>("BEAGLEBONE_VIDEOMODE")
                    .Prompt("LCD Video Mode")
                    .Default("640x480x60")
                    .Help("If we are not using HDMI (via the TDA19988) then we must select a\nfixed LCD resolution.  The default, \"640x480x60\" is standard VGA\nwhich should be supported by all LCDs.");
            }
        }
    }
}
