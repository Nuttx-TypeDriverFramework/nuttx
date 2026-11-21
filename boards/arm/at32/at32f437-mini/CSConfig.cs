using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.At32.At32f437Mini;

internal sealed class At32f437MiniMenu : Menu
{
    public Config<bool> HaveLeds { get; private set; } = null!;

    internal At32f437MiniMenu()
    {
        if (Symbols.ArchBoardAt32f437Mini.Value)
        {
            HaveLeds = this.Config<bool>("HAVE_LEDS")
                .Prompt("Have user leds")
                .Default(true);
            if (Symbols.HaveLeds.Value)
            {
                Symbols.ArchHaveLeds.Value = true;
            }
        }
    }
}
