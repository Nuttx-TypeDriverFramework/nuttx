using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Lpc4088Devkit;

internal sealed class Lpc4088DevkitMenu : Menu
{
    public Config<bool> Lpc4088DevkitDjoystick { get; private set; } = null!;
    public Config<string> Lpc4088DevkitDjoydev { get; private set; } = null!;

    internal Lpc4088DevkitMenu()
    {
        if (Symbols.ArchBoardLpc4088Devkit.Value)
        {
            if (!Symbols.ArchButtons.Value && Symbols.InputDjoystick.Value)
            {
                Lpc4088DevkitDjoystick = this.Config<bool>("LPC4088_DEVKIT_DJOYSTICK")
                    .Prompt("Discrete Joystick Support")
                    .Default(false);
            }

            if (Lpc4088DevkitDjoystick.Value)
            {
                Lpc4088DevkitDjoydev = this.Config<string>("LPC4088_DEVKIT_DJOYDEV")
                    .Prompt("Joystick Device")
                    .Default("/dev/djoy0");
            }
        }
    }
}
