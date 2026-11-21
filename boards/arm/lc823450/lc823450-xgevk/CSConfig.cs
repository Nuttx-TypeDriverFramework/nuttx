using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lc823450.Lc823450Xgevk;

internal sealed class Lc823450XgevkMenu : Menu
{
    public Config<bool> Lc823450XgevkBtpower { get; private set; } = null!;

    internal Lc823450XgevkMenu()
    {
        if (Symbols.ArchBoardLc823450Xgevk.Value)
        {
            Lc823450XgevkBtpower = this.Config<bool>("LC823450_XGEVK_BTPOWER")
                .Prompt("Enable bluetooth power control on lc823450-xgevk")
                .Default(false);
        }
    }
}
