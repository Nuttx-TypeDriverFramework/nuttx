using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c1294Launchpad;

internal sealed class Tm4c1294LaunchpadMenu : Menu
{
    public enum TimerDriverSelection { TimerNone, Timer0, Timer1, Timer2, Timer3, Timer4, Timer5, Timer6, Timer7 }
    public enum Uart2RxPinSelection { A6, D4 }
    public enum Uart2TxPinSelection { A7, D5 }
    public enum SensorsSelection { None, Value1, Value2 }
    public Config<bool> Tm4c1294LaunchpadTimer { get; private set; } = null!;
    public Choice<TimerDriverSelection> SelectedTimerDriverSelection { get; private set; } = null!;
    public Config<string> Tm4c1294LaunchpadTimerDevname { get; private set; } = null!;
    public Config<bool> Tm4c1294LaunchpadTimerAltclk { get; private set; } = null!;
    public Config<bool> Tm4c1294LaunchpadJumpersCan { get; private set; } = null!;
    public Choice<Uart2RxPinSelection> SelectedUart2RxPinSelection { get; private set; } = null!;
    public Choice<Uart2TxPinSelection> SelectedUart2TxPinSelection { get; private set; } = null!;
    public Choice<SensorsSelection> SelectedSensorsSelection { get; private set; } = null!;

    internal Tm4c1294LaunchpadMenu()
    {
        if (Symbols.ArchBoardTm4c1294Launchpad.Value)
        {
            if (Symbols.Timer.Value && Symbols.TivaTimer32Periodic.Value)
            {
                Tm4c1294LaunchpadTimer = this.Config<bool>("TM4C1294_LAUNCHPAD_TIMER")
                    .Default(false);

                SelectedTimerDriverSelection = this.Choice<TimerDriverSelection>(choice =>
                {
                    choice.Prompt("Timer driver selection");
                    choice.Default(TimerDriverSelection.TimerNone);

                    choice.Option(TimerDriverSelection.TimerNone, "TM4C1294_LAUNCHPAD_TIMER_NONE", "None");

                    if (Symbols.TivaTimer0.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer0, "TM4C1294_LAUNCHPAD_TIMER0", "Timer 0");
                        if (choice.Is(TimerDriverSelection.Timer0))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer1.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer1, "TM4C1294_LAUNCHPAD_TIMER1", "Timer 1");
                        if (choice.Is(TimerDriverSelection.Timer1))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer2.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer2, "TM4C1294_LAUNCHPAD_TIMER2", "Timer 2");
                        if (choice.Is(TimerDriverSelection.Timer2))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer3.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer3, "TM4C1294_LAUNCHPAD_TIMER3", "Timer 3");
                        if (choice.Is(TimerDriverSelection.Timer3))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer4.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer4, "TM4C1294_LAUNCHPAD_TIMER4", "Timer 4");
                        if (choice.Is(TimerDriverSelection.Timer4))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer5.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer5, "TM4C1294_LAUNCHPAD_TIMER5", "Timer 5");
                        if (choice.Is(TimerDriverSelection.Timer5))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer6.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer6, "TM4C1294_LAUNCHPAD_TIMER6", "Timer 6");
                        if (choice.Is(TimerDriverSelection.Timer6))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer7.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer7, "TM4C1294_LAUNCHPAD_TIMER7", "Timer 7");
                        if (choice.Is(TimerDriverSelection.Timer7))
                        {
                            Symbols.Tm4c1294LaunchpadTimer.Value = true;
                        }
                    }
                });

                if (Tm4c1294LaunchpadTimer.Value)
                {
                    Tm4c1294LaunchpadTimerDevname = this.Config<string>("TM4C1294_LAUNCHPAD_TIMER_DEVNAME")
                        .Prompt("Timer device name")
                        .Default("/dev/timer0");

                    if (Symbols.Experimental.Value)
                    {
                        Tm4c1294LaunchpadTimerAltclk = this.Config<bool>("TM4C1294_LAUNCHPAD_TIMER_ALTCLK")
                            .Prompt("Use alternate clock source")
                            .Default(false);
                    }
                }
            }

            if (Symbols.TivaUart2.Value)
            {
                Tm4c1294LaunchpadJumpersCan = this.Config<bool>("TM4C1294_LAUNCHPAD_JUMPERS_CAN")
                    .Prompt("Use CAN jumpers configuration")
                    .Default(false)
                    .Help("If set, NuttX will assume the jumpers JP4 and JP5 are set in CAN configuration.\nThis means UART2 will be connected to the ICDI serial port.");
            }

            if (Symbols.TivaUart2.Value)
            {
                SelectedUart2RxPinSelection = this.Choice<Uart2RxPinSelection>(choice =>
                {
                    choice.Prompt("UART2 Rx pin selection");
                    choice.Default(Uart2RxPinSelection.A6);

                    if (Symbols.TivaUart2.Value && !Tm4c1294LaunchpadJumpersCan.Value)
                    {
                        choice.Option(Uart2RxPinSelection.A6, "TM4C1294_LAUNCHPAD_UART2_RX_A6", "Use A6 as UART Rx pin");
                    }

                    if (Symbols.TivaUart2.Value)
                    {
                        choice.Option(Uart2RxPinSelection.D4, "TM4C1294_LAUNCHPAD_UART2_RX_D4", "Use D4 as UART Rx pin");
                    }
                });
            }

            if (Symbols.TivaUart2.Value)
            {
                SelectedUart2TxPinSelection = this.Choice<Uart2TxPinSelection>(choice =>
                {
                    choice.Prompt("UART2 Tx pin selection");
                    choice.Default(Uart2TxPinSelection.A7);

                    if (Symbols.TivaUart2.Value && !Tm4c1294LaunchpadJumpersCan.Value)
                    {
                        choice.Option(Uart2TxPinSelection.A7, "TM4C1294_LAUNCHPAD_UART2_TX_A7", "Use A7 as UART Tx pin");
                    }

                    if (Symbols.TivaUart2.Value)
                    {
                        choice.Option(Uart2TxPinSelection.D5, "TM4C1294_LAUNCHPAD_UART2_TX_D5", "Use D5 as UART Tx pin");
                    }
                });
            }

            if (Symbols.TivaI2c.Value)
            {
                SelectedSensorsSelection = this.Choice<SensorsSelection>(choice =>
                {
                    choice.Prompt("Sensors selection");
                    choice.Default(SensorsSelection.None);

                    choice.Option(SensorsSelection.None, "BOOSTXL_SENSORS_NONE", "None");

                    if (Symbols.TivaI2c0.Value)
                    {
                        choice.Option(SensorsSelection.Value1, "BOOSTXL_SENSORS_1", "BOOSTXL-SENSORS on BOOSTERPACK1");
                    }

                    if (Symbols.TivaI2c2.Value)
                    {
                        choice.Option(SensorsSelection.Value2, "BOOSTXL_SENSORS_2", "BOOSTXL-SENSORS on BOOSTERPACK2");
                    }
                });
            }
        }
    }
}
