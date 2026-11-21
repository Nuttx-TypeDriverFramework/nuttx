using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF411re;

internal sealed class NucleoF411reMenu : Menu
{
    public Config<int> NucleoF411reQetimer { get; private set; } = null!;
    public Config<bool> NucleoF411reAjoyMinbuttons { get; private set; } = null!;

    internal NucleoF411reMenu()
    {
        if (Symbols.ArchBoardNucleoF411re.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                NucleoF411reQetimer = this.Config<int>("NUCLEO_F411RE_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);
            }

            if (Symbols.InputAjoystick.Value)
            {
                NucleoF411reAjoyMinbuttons = this.Config<bool>("NUCLEO_F411RE_AJOY_MINBUTTONS")
                    .Prompt("Minimal Joystick Buttons")
                    .Default(static () => Symbols.Stm32Usart1.Value)
                    .Help("The Itead Joystick shield supports analog X/Y position and up to 5\nbuttons.  Some of these buttons may conflict with other resources\n(Button F, for example, conflicts with the default USART1 pin usage).\nSelecting this option will return the number of buttons to the\nminimal set:  SELECT (joystick down), FIRE (BUTTON B), and JUMP\n(BUTTON A).");
            }
        }
    }
}
