using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Imx9.MrNavq95b;

internal sealed class MrNavq95bMenu : Menu
{
    public enum Imx95CodeLocation { Itcm, Ddr, Flash }
    public Choice<Imx95CodeLocation> SelectedImx95CodeLocation { get; private set; } = null!;

    internal MrNavq95bMenu()
    {
        SelectedImx95CodeLocation = this.Choice<Imx95CodeLocation>("IMX95_CODE_LOCATION", choice =>
        {
            choice.Prompt("Code location");

            choice.Option(Imx95CodeLocation.Itcm, "IMX95_RUN_FROM_ITCM", "Run from Instruction Tightly Coupled Memory (ITCM)");

            choice.Option(Imx95CodeLocation.Ddr, "IMX95_RUN_FROM_DDR", "Run from SDRAM (DDR)");

            choice.Option(Imx95CodeLocation.Flash, "IMX95_RUN_FROM_FLASH", "Run from NOR flash");
        });
    }
}
