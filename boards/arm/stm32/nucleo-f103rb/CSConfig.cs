using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF103rb;

internal sealed class NucleoF103rbMenu : Menu
{
    public Config<int> NucleoF103rbQetimer { get; private set; } = null!;

    internal NucleoF103rbMenu()
    {
        if (Symbols.ArchBoardNucleoF103rb.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                NucleoF103rbQetimer = this.Config<int>("NUCLEO_F103RB_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(2);
            }
        }
    }
}
