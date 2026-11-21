using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF401re;

internal sealed class NucleoF401reMenu : Menu
{
    public Config<int> NucleoF401reQetimer { get; private set; } = null!;
    public Config<bool> NucleoF401reAjoyMinbuttons { get; private set; } = null!;

    internal NucleoF401reMenu()
    {
        if (Symbols.ArchBoardNucleoF401re.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                NucleoF401reQetimer = this.Config<int>("NUCLEO_F401RE_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);
            }

            if (Symbols.InputAjoystick.Value)
            {
                NucleoF401reAjoyMinbuttons = this.Config<bool>("NUCLEO_F401RE_AJOY_MINBUTTONS")
                    .Prompt("Minimal Joystick Buttons")
                    .Default(static () => Symbols.Stm32Usart1.Value)
                    .Help("The Itead Joystick shield supports analog X/Y position and up to 5\nbuttons.  Some of these buttons may conflict with other resources\n(Button F, for example, conflicts with the default USART1 pin usage).\nSelecting this option will return the number of buttons to the\nminimal set:  SELECT (joystick down), FIRE (BUTTON B), and JUMP\n(BUTTON A).");
            }
        }
    }
}
