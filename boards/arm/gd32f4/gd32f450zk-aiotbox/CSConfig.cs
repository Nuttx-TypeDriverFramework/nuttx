using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Gd32f4.Gd32f450zkAiotbox;

internal sealed class Gd32f450zkAiotboxMenu : Menu
{
    public enum SelectConsoleWiring { Board, Virtual, None }
    public enum Gd32f4McuCrystalSelected { HxtalAiotbox, Irc16Aiotbox }
    public enum Gd32f4McuSystemFrequency { Value200mhzAiotbox, Value168mhzAiotbox, Value120mhzAiotbox }
    public Choice<SelectConsoleWiring> SelectedSelectConsoleWiring { get; private set; } = null!;
    public Choice<Gd32f4McuCrystalSelected> SelectedGd32f4McuCrystalSelected { get; private set; } = null!;
    public Config<int> Gd32f4BoardHxtalValue { get; private set; } = null!;
    public Choice<Gd32f4McuSystemFrequency> SelectedGd32f4McuSystemFrequency { get; private set; } = null!;

    internal Gd32f450zkAiotboxMenu()
    {
        if (Symbols.ArchBoardGd32f450zkAiotbox.Value)
        {
            SelectedSelectConsoleWiring = this.Choice<SelectConsoleWiring>(choice =>
            {
                choice.Prompt("Select Console wiring.");
                choice.Default(SelectConsoleWiring.Board);
                choice.Help("Select where you will connect the console.\n\nVirtual COM Port:\n\nAdvantage: Use the ST-Link as a console. No Extra wiring\nneeded.\n\nDisadvantage: Not the best choice for initial bring up.\n\nBOARD USART Connector:\n\nAdvantage: You have a shield so it is easy.\n\nDisadvantage: You loose the use of the\nother functions on PA9, PA10\n\n                GD32F450ZK_AIOTBOX\n        USART0 GPIO\n        -- ----- --------- ----\n        RX    USART0_RX PB7\n        TX    USART0_TX PB6\n        -- ----- --------- ---");

                choice.Option(SelectConsoleWiring.Board, "GD32F450ZK_AIOTBOX_CONSOLE_BOARD", "Aiotbox Com Connector");
                if (choice.Is(SelectConsoleWiring.Board))
                {
                    Symbols.Gd32Usart0.Raw = "y";
                    Symbols.Usart0Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.Virtual, "GD32F450ZK_AIOTBOX_CONSOLE_VIRTUAL", "Aiotbox Virtual ComPort");
                if (choice.Is(SelectConsoleWiring.Virtual))
                {
                    Symbols.Gd32Usart3.Raw = "y";
                    Symbols.Usart3Serialdriver.Value = true;
                }

                choice.Option(SelectConsoleWiring.None, "GD32F450ZK_AIOTBOX_CONSOLE_NONE", "No Serial Console");
            });

            SelectedGd32f4McuCrystalSelected = this.Choice<Gd32f4McuCrystalSelected>(choice =>
            {
                choice.Prompt("GD32F4 MCU Crystal Selected");
                choice.Default(Gd32f4McuCrystalSelected.HxtalAiotbox);

                choice.Option(Gd32f4McuCrystalSelected.HxtalAiotbox, "GD32F4_BOARD_USE_HXTAL_AIOTBOX", "Aiotbox Use Hxtal as clock source");

                choice.Option(Gd32f4McuCrystalSelected.Irc16Aiotbox, "GD32F4_BOARD_USE_IRC16_AIOTBOX", "Aiotbox Use IRC16M as clock source");
            });

            if (SelectedGd32f4McuCrystalSelected.Is(Gd32f4McuCrystalSelected.HxtalAiotbox))
            {
                Gd32f4BoardHxtalValue = this.Config<int>("GD32F4_BOARD_HXTAL_VALUE")
                    .Prompt("GD32F450Z Aiotbox Board Hxtal Value")
                    .Default(25000000)
                    .Help("GD32F450Z Aiotbox Board Hxtal Value, default is 25MHz.");
            }

            SelectedGd32f4McuSystemFrequency = this.Choice<Gd32f4McuSystemFrequency>(choice =>
            {
                choice.Prompt("GD32F4 MCU System Frequency");
                choice.Default(Gd32f4McuSystemFrequency.Value200mhzAiotbox);

                choice.Option(Gd32f4McuSystemFrequency.Value200mhzAiotbox, "GD32F4_200MHZ_AIOTBOX", "200 MHz");

                choice.Option(Gd32f4McuSystemFrequency.Value168mhzAiotbox, "GD32F4_168MHZ_AIOTBOX", "168 MHz");

                choice.Option(Gd32f4McuSystemFrequency.Value120mhzAiotbox, "GD32F4_120MHZ_AIOTBOX", "120 MHz");
            });
        }
    }
}
