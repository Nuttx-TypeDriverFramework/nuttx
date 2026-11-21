using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF429zi;

internal sealed class NucleoF429ziMenu : Menu
{
    public enum SelectConsoleWiring { Arduino, Virtual, None }
    public Choice<SelectConsoleWiring> SelectedSelectConsoleWiring { get; private set; } = null!;

    internal NucleoF429ziMenu()
    {
        if (Symbols.ArchBoardNucleoF429zi.Value)
        {
            SelectedSelectConsoleWiring = this.Choice<SelectConsoleWiring>(choice =>
            {
                choice.Prompt("Select Console wiring.");
                choice.Default(SelectConsoleWiring.Arduino);
                choice.Help("Select where you will connect the console.\n\nVirtual COM Port:\n\nAdvantage: Use the ST-Link as a console. No Extra wiring\nneeded.\n\nDisadvantage: Not the best choice for initial bring up.\n\nARDUINO Connector:\n\nAdvantage: You have a shield so it is easy.\n\nDisadvantage: You loose the use of the\nother functions on PC6, PC7\n\n                STM32F4\n        ARDUINO  FUNCTION  GPIO\n        -- ----- --------- ----\n        DO RX    USART6_RX PG9\n        D1 TX    USART6_TX PG14\n        -- ----- --------- ---");

                choice.Option(SelectConsoleWiring.Arduino, "NUCLEO_F429ZI_CONSOLE_ARDUINO", "Arduino Connector");
                if (choice.Is(SelectConsoleWiring.Arduino))
                {
                    Symbols.Stm32Usart6.Value = true;
                    Symbols.Usart6Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.Virtual, "NUCLEO_F429ZI_CONSOLE_VIRTUAL", "Virtual Comport");
                if (choice.Is(SelectConsoleWiring.Virtual))
                {
                    Symbols.Stm32Usart3.Value = true;
                    Symbols.Usart3Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.None, "NUCLEO_F429ZI_CONSOLE_NONE", "No Console");
            });
        }
    }
}
