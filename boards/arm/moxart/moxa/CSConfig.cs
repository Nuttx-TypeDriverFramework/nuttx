using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Moxart.Moxa;

internal sealed class MoxaMenu : Menu
{
    public Config<bool> MoxaNp51x0 { get; private set; } = null!;

    internal MoxaMenu()
    {
        if (Symbols.ArchBoardMoxa.Value)
        {
            MoxaNp51x0 = this.Config<bool>("MOXA_NP51X0")
                .Prompt("NP51x0")
                .Default(true)
                .Help("Moxa NP51x0 series.");
        }
    }
}
