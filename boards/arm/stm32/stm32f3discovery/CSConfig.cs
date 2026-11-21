using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f3discovery;

internal sealed class Stm32f3discoveryMenu : Menu
{
    public Config<int> Stm32f3discoQetimer { get; private set; } = null!;
    public Config<bool> PmButtons { get; private set; } = null!;
    public Config<int> PmButtonActivity { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<bool> PmSleepWakeup { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;

    internal Stm32f3discoveryMenu()
    {
        if (Symbols.ArchBoardStm32f3Discovery.Value)
        {
            if (Symbols.SensorsQencoder.Value)
            {
                Stm32f3discoQetimer = this.Config<int>("STM32F3DISCO_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);
            }

            if (Symbols.Pm.Value && Symbols.ArchIrqbuttons.Value)
            {
                PmButtons = this.Config<bool>("PM_BUTTONS")
                    .Prompt("PM Button support")
                    .Default(false)
                    .Help("Enable PM button EXTI interrupts to support PM testing");
            }

            if (PmButtons.Value)
            {
                PmButtonActivity = this.Config<int>("PM_BUTTON_ACTIVITY")
                    .Prompt("Button PM activity weight")
                    .Default(10)
                    .Help("The activity weight to report to the power management subsystem when a button is pressed.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                    .Prompt("PM_STANDBY delay (seconds)")
                    .Default(15)
                    .Help("Number of seconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                    .Prompt("PM_STANDBY delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeup = this.Config<bool>("PM_SLEEP_WAKEUP")
                    .Prompt("PM_SLEEP wake-up alarm")
                    .Default(false)
                    .Help("Wake-up of PM_SLEEP mode after a delay and resume normal operation.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupSec = this.Config<int>("PM_SLEEP_WAKEUP_SEC")
                    .Prompt("PM_SLEEP delay (seconds)")
                    .Default(10)
                    .Help("Number of seconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupNsec = this.Config<int>("PM_SLEEP_WAKEUP_NSEC")
                    .Prompt("PM_SLEEP delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }
        }
    }
}
