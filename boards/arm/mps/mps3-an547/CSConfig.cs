using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Mps.Mps3An547;

internal sealed class Mps3An547Menu : Menu
{
    public enum ChoiceProductBoard { Nsh, Ap, Bl }
    public Choice<ChoiceProductBoard> SelectedChoiceProductBoard { get; private set; } = null!;

    internal Mps3An547Menu()
    {
        if (Symbols.ArchBoardMps3An547.Value)
        {
            SelectedChoiceProductBoard = this.Choice<ChoiceProductBoard>(choice =>
            {
                choice.Prompt("choice product board");

                choice.Option(ChoiceProductBoard.Nsh, "MPS3_AN547_NSH", "mps3an547 NSH");

                choice.Option(ChoiceProductBoard.Ap, "MPS3_AN547_AP", "mps3an547 AP");

                choice.Option(ChoiceProductBoard.Bl, "MPS3_AN547_BL", "mps3an547 BL");
            });
        }
    }
}
