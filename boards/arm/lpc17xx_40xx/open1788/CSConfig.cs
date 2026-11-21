using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Open1788;

internal sealed class Open1788Menu : Menu
{
    public Config<bool> Open1788Djoystick { get; private set; } = null!;
    public Config<string> Open1788Djoydev { get; private set; } = null!;

    internal Open1788Menu()
    {
        if (Symbols.ArchBoardOpen1788.Value)
        {
            if (!Symbols.ArchButtons.Value && Symbols.InputDjoystick.Value)
            {
                Open1788Djoystick = this.Config<bool>("OPEN1788_DJOYSTICK")
                    .Prompt("Discrete Joystick Support")
                    .Default(false);
            }

            if (Open1788Djoystick.Value)
            {
                Open1788Djoydev = this.Config<string>("OPEN1788_DJOYDEV")
                    .Prompt("Joystick Device")
                    .Default("/dev/djoy0");
            }
        }
    }
}
