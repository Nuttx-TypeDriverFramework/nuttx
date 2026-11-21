using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c129eLaunchpad;

internal sealed class Tm4c129eLaunchpadMenu : Menu
{
    public enum TimerDriverSelection { TimerNone, Timer0, Timer1, Timer2, Timer3, Timer4, Timer5, Timer6, Timer7 }
    public Config<bool> Tm4c129eLaunchpadTimer { get; private set; } = null!;
    public Choice<TimerDriverSelection> SelectedTimerDriverSelection { get; private set; } = null!;
    public Config<string> Tm4c129eLaunchpadTimerDevname { get; private set; } = null!;
    public Config<bool> Tm4c129eLaunchpadTimerAltclk { get; private set; } = null!;

    internal Tm4c129eLaunchpadMenu()
    {
        if (Symbols.ArchBoardTm4c129eLaunchpad.Value)
        {
            if (Symbols.Timer.Value && Symbols.TivaTimer32Periodic.Value)
            {
                Tm4c129eLaunchpadTimer = this.Config<bool>("TM4C129E_LAUNCHPAD_TIMER")
                    .Default(false);

                SelectedTimerDriverSelection = this.Choice<TimerDriverSelection>(choice =>
                {
                    choice.Prompt("Timer driver selection");
                    choice.Default(TimerDriverSelection.TimerNone);

                    choice.Option(TimerDriverSelection.TimerNone, "TM4C129E_LAUNCHPAD_TIMER_NONE", "None");

                    if (Symbols.TivaTimer0.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer0, "TM4C129E_LAUNCHPAD_TIMER0", "Timer 0");
                        if (choice.Is(TimerDriverSelection.Timer0))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer1.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer1, "TM4C129E_LAUNCHPAD_TIMER1", "Timer 1");
                        if (choice.Is(TimerDriverSelection.Timer1))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer2.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer2, "TM4C129E_LAUNCHPAD_TIMER2", "Timer 2");
                        if (choice.Is(TimerDriverSelection.Timer2))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer3.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer3, "TM4C129E_LAUNCHPAD_TIMER3", "Timer 3");
                        if (choice.Is(TimerDriverSelection.Timer3))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer4.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer4, "TM4C129E_LAUNCHPAD_TIMER4", "Timer 4");
                        if (choice.Is(TimerDriverSelection.Timer4))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer5.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer5, "TM4C129E_LAUNCHPAD_TIMER5", "Timer 5");
                        if (choice.Is(TimerDriverSelection.Timer5))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer6.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer6, "TM4C129E_LAUNCHPAD_TIMER6", "Timer 6");
                        if (choice.Is(TimerDriverSelection.Timer6))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }

                    if (Symbols.TivaTimer7.Value)
                    {
                        choice.Option(TimerDriverSelection.Timer7, "TM4C129E_LAUNCHPAD_TIMER7", "Timer 7");
                        if (choice.Is(TimerDriverSelection.Timer7))
                        {
                            Symbols.Tm4c129eLaunchpadTimer.Value = true;
                        }
                    }
                });

                if (Tm4c129eLaunchpadTimer.Value)
                {
                    Tm4c129eLaunchpadTimerDevname = this.Config<string>("TM4C129E_LAUNCHPAD_TIMER_DEVNAME")
                        .Prompt("Timer device name")
                        .Default("/dev/timer0");

                    if (Symbols.Experimental.Value)
                    {
                        Tm4c129eLaunchpadTimerAltclk = this.Config<bool>("TM4C129E_LAUNCHPAD_TIMER_ALTCLK")
                            .Prompt("Use alternate clock source")
                            .Default(false);
                    }
                }
            }
        }
    }
}
