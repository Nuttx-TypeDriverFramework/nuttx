using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.NucleoF722ze;

internal sealed class NucleoF722zeMenu : Menu
{
    public enum SelectConsoleWiring { Arduino, Virtual, Morpho, MorphoUart4, None }
    public enum Can1PinsSelection { D14d15, Pd0pd1 }
    public Choice<SelectConsoleWiring> SelectedSelectConsoleWiring { get; private set; } = null!;
    public Choice<Can1PinsSelection> SelectedCan1PinsSelection { get; private set; } = null!;

    internal NucleoF722zeMenu()
    {
        if (Symbols.ArchBoardNucleoF722ze.Value)
        {
            SelectedSelectConsoleWiring = this.Choice<SelectConsoleWiring>(choice =>
            {
                choice.Prompt("Select Console wiring.");
                choice.Default(SelectConsoleWiring.Arduino);
                choice.Help("Select where you will connect the console.\n\nVirtual COM Port:\n\nAdvantage: Use the ST-Link as a console. No Extra wiring\nneeded.\n\nDisadvantage: Not the best choice for initial bring up.\n\nARDUINO Connector:\n\nAdvantage: You have a shield so it is easy.\n\nDisadvantage: You loose the use of the\nother functions on PC6, PC7\n\n                STM32F7\n        ARDUINO  FUNCTION  GPIO\n        -- ----- --------- ----\n        DO RX    USART6_RX PG9\n        D1 TX    USART6_TX PG14\n        -- ----- --------- ---\n\n                        OR\n\nMorpho Connector:\n\n                STM32F7\n        MORPHO   FUNCTION  GPIO\n        -------- --------- -----\n        CN12-64  UART8_RX  PE0\n        CN11-61  UART8_TX  PE1\n        -------- --------- -----\n\n                        OR\n\nMorpho Connector UART4:\n\n                STM32F7\n        MORPHO   FUNCTION  GPIO\n        -------- --------- -----\n        CN11-30  UART4_RX  PA0\n        CN11-28  UART4_TX  PA1\n        -------- --------- -----\n        Note: SB13 must be removed to disable Ethernet.");

                choice.Option(SelectConsoleWiring.Arduino, "NUCLEO_F722ZE_CONSOLE_ARDUINO", "Arduino Connector");
                if (choice.Is(SelectConsoleWiring.Arduino))
                {
                    Symbols.Stm32Usart6.Value = true;
                    Symbols.Usart6Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.Virtual, "NUCLEO_F722ZE_CONSOLE_VIRTUAL", "Virtual Comport");
                if (choice.Is(SelectConsoleWiring.Virtual))
                {
                    Symbols.Stm32Usart3.Value = true;
                    Symbols.Usart3Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.Morpho, "NUCLEO_F722ZE_CONSOLE_MORPHO", "Morpho Connector");
                if (choice.Is(SelectConsoleWiring.Morpho))
                {
                    Symbols.Stm32Uart8.Value = true;
                    Symbols.Uart8Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.MorphoUart4, "NUCLEO_F722ZE_CONSOLE_MORPHO_UART4", "Morpho Connector UART4");
                if (choice.Is(SelectConsoleWiring.MorphoUart4))
                {
                    Symbols.Stm32Uart4.Value = true;
                    Symbols.Uart4Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.None, "NUCLEO_F722ZE_CONSOLE_NONE", "No Console");
            });

            if (Symbols.Stm32Can1.Value)
            {
                SelectedCan1PinsSelection = this.Choice<Can1PinsSelection>(choice =>
                {
                    choice.Prompt("CAN1 pins selection");
                    choice.Default(Can1PinsSelection.Pd0pd1);

                    choice.Option(Can1PinsSelection.D14d15, "NUCLEO_F722ZE_CAN1_MAP_D14D15", "CAN1_TX=D14 CAN1_RX=D15");

                    choice.Option(Can1PinsSelection.Pd0pd1, "NUCLEO_F722ZE_CAN1_MAP_PD0PD1", "CAN1_RX=PD0 CAN1_TX=PD1");
                });
            }
        }
    }
}
