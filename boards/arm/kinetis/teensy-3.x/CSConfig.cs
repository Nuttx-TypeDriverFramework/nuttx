using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.Teensy3X;

internal sealed class Teensy3XMenu : Menu
{
    public Config<bool> Teensy3xOverclock { get; private set; } = null!;

    internal Teensy3XMenu()
    {
        if (Symbols.ArchBoardTeensy3X.Value)
        {
            Teensy3xOverclock = this.Config<bool>("TEENSY_3X_OVERCLOCK")
                .Prompt("Overclock")
                .Default(false);
        }
    }
}
