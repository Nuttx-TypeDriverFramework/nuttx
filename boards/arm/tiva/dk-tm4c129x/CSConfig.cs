using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.DkTm4c129x;

internal sealed class DkTm4c129xMenu : Menu
{
    public enum TimerDriverSelection { TimerNone, Timer0, Timer1, Timer2, Timer3, Timer4, Timer5, Timer6, Timer7 }
    public Config<bool> DkTm4c129xTimer { get; private set; } = null!;
    public Choice<TimerDriverSelection> SelectedTimerDriverSelection { get; private set; } = null!;
    public Config<string> DkTm4c129xTimerDevname { get; private set; } = null!;
    public Config<bool> DkTm4c129xTimerAltclk { get; private set; } = null!;

    internal DkTm4c129xMenu()
    {
        if (Symbols.ArchBoardDkTm4c129x.Value)
        {
            if (Symbols.Timer.Value && Symbols.TivaTimer32Periodic.Value)
            {
                DkTm4c129xTimer = this.Config<bool>("DK_TM4C129X_TIMER")
                    .Default(false);

                SelectedTimerDriverSelection = this.Choice<TimerDriverSelection>(choice =>
                {
                    choice.Prompt("Timer driver selection");
                    choice.Default(TimerDriverSelection.TimerNone);

                    choice.Option(TimerDriverSelection.TimerNone, "DK_TM4C129X_TIMER_NONE", "None");

                    if (Symbols.TivaTimer0.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer0, "DK_TM4C129X_TIMER0", "Timer 0");
                        if (choice.Is(TimerDriverSelection.Timer0))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer1.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer1, "DK_TM4C129X_TIMER1", "Timer 1");
                        if (choice.Is(TimerDriverSelection.Timer1))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer2.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer2, "DK_TM4C129X_TIMER2", "Timer 2");
                        if (choice.Is(TimerDriverSelection.Timer2))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer3.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer3, "DK_TM4C129X_TIMER3", "Timer 3");
                        if (choice.Is(TimerDriverSelection.Timer3))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer4.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer4, "DK_TM4C129X_TIMER4", "Timer 4");
                        if (choice.Is(TimerDriverSelection.Timer4))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer5.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer5, "DK_TM4C129X_TIMER5", "Timer 5");
                        if (choice.Is(TimerDriverSelection.Timer5))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer6.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer6, "DK_TM4C129X_TIMER6", "Timer 6");
                        if (choice.Is(TimerDriverSelection.Timer6))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer7.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer7, "DK_TM4C129X_TIMER7", "Timer 7");
                        if (choice.Is(TimerDriverSelection.Timer7))
                        {
                            Symbols.DkTm4c129xTimer.Value = true;
                        }
                    }
                });

                if (DkTm4c129xTimer.Value)
                {
                    DkTm4c129xTimerDevname = this.Config<string>("DK_TM4C129X_TIMER_DEVNAME")
                        .Prompt("Timer device name")
                        .Default("/dev/timer0");

                    if (Symbols.Experimental.Value)
                    {
                        DkTm4c129xTimerAltclk = this.Config<bool>("DK_TM4C129X_TIMER_ALTCLK")
                            .Prompt("Use alternate clock source")
                            .Default(false);
                    }
                }
            }
        }
    }
}
