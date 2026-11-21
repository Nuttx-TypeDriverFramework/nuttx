using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Csk6.Csk6011aNano;

internal sealed class Csk6011aNanoMenu : Menu
{
    public enum ConsoleMode { Uart0 }
    public Choice<ConsoleMode> SelectedConsoleMode { get; private set; } = null!;

    internal Csk6011aNanoMenu()
    {
        if (Symbols.ArchBoardCsk6011aNano.Value)
        {
            SelectedConsoleMode = this.Choice<ConsoleMode>(choice =>
            {
                choice.Prompt("Console Mode");
                choice.Default(ConsoleMode.Uart0);

                choice.Option(ConsoleMode.Uart0, "CSK6_CONSOLE_UART0", "USART0 is a console port");
                if (choice.Is(ConsoleMode.Uart0))
                {
                    Symbols.Usart0Serialdriver.Value = true;
                }
            });
        }
    }
}
