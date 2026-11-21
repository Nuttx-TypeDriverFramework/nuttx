using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Avr.Avrdx.Breadxavr;

internal sealed class BreadxavrMenu : Menu
{
    public Config<bool> BreadxavrButtonsDriver { get; private set; } = null!;

    internal BreadxavrMenu()
    {
        if (Symbols.ArchBoardAvrdxBreadxavr.Value)
        {
            if (Symbols.InputButtons.Value && Symbols.InputButtonsLower.Value && Symbols.BoardEarlyInitialize.Value && Symbols.AvrAvrdxGpioIsrMux.Value)
            {
                BreadxavrButtonsDriver = this.Config<bool>("BREADXAVR_BUTTONS_DRIVER")
                    .Prompt("Enable button input driver for GPIO pins")
                    .Default(false)
                    .Help("If set, button driver registered as /dev/buttons\nfor PORT A and PORT C (pins 2 and 3 for both ports.)");
            }
        }
    }
}
