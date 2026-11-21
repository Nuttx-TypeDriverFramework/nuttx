using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx9.Imx93Qsb;

internal sealed class Imx93QsbMenu : Menu
{
    public enum Imx93CodeLocation { Itcm, Ddr }
    public Choice<Imx93CodeLocation> SelectedImx93CodeLocation { get; private set; } = null!;
    public Config<bool> Imx93StartNshOnRpmsg { get; private set; } = null!;

    internal Imx93QsbMenu()
    {
        SelectedImx93CodeLocation = this.Choice<Imx93CodeLocation>("IMX93_CODE_LOCATION", choice =>
        {
            choice.Prompt("Code location");

            if (Symbols.BootRunfromisram.Value)
            {
                choice.Option(Imx93CodeLocation.Itcm, "IMX93_RUN_FROM_ITCM", "Run from Tightly Coupled Memory (128kB) (ITCM)");
            }

            if (Symbols.BootRunfromsdram.Value)
            {
                choice.Option(Imx93CodeLocation.Ddr, "IMX93_RUN_FROM_DDR", "Run from SDRAM (DDR)");
            }
        });

        if (Symbols.RpmsgUartRaw.Value && Symbols.NshLibrary.Value)
        {
            Imx93StartNshOnRpmsg = this.Config<bool>("IMX93_START_NSH_ON_RPMSG")
                .Prompt("Start NSH session on /dev/tty-nsh")
                .Default(true);
        }
    }
}
