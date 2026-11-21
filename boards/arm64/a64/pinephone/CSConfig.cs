using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.A64.Pinephone;

internal sealed class PinephoneMenu : Menu
{
    public Config<bool> PinephoneLcd { get; private set; } = null!;

    internal PinephoneMenu()
    {
        if (Symbols.ArchBoardPinephone.Value)
        {
            PinephoneLcd = this.Config<bool>("PINEPHONE_LCD")
                .Prompt("LCD Display")
                .Default(false)
                .Help("Select to enable support for LCD Display.");
            if (Symbols.PinephoneLcd.Value)
            {
                Symbols.A64De.Value = true;
                Symbols.A64Rsb.Value = true;
                Symbols.DriversVideo.Value = true;
                Symbols.VideoFb.Value = true;
                Symbols.FbOverlay.Value = true;
                Symbols.FbUpdate.Value = true;
            }
        }
    }
}
