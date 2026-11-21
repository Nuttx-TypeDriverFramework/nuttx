using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm3210eEval;

internal sealed class Stm3210eEvalMenu : Menu
{
    public Config<bool> Stm3210eLcd { get; private set; } = null!;
    public Config<bool> Stm3210eLcdBacklight { get; private set; } = null!;
    public Config<bool> Stm3210eLcdPwm { get; private set; } = null!;
    public Config<int> Stm3210eLcdRdshift { get; private set; } = null!;
    public Config<bool> Stm3210eAm240320Disable { get; private set; } = null!;
    public Config<bool> Stm3210eSpfd5408bDisable { get; private set; } = null!;
    public Config<bool> Stm3210eR61580Disable { get; private set; } = null!;
    public Config<bool> PmButtons { get; private set; } = null!;
    public Config<int> PmButtonsMin { get; private set; } = null!;
    public Config<int> PmButtonsMax { get; private set; } = null!;
    public Config<int> PmIrqbuttonsMin { get; private set; } = null!;
    public Config<int> PmIrqbuttonsMax { get; private set; } = null!;
    public Config<int> PmButtonActivity { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<bool> PmSleepWakeup { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;

    internal Stm3210eEvalMenu()
    {
        if (Symbols.ArchBoardStm3210eEval.Value)
        {
            this.Comment("STM3210E-EVAL LCD Hardware Configuration");

            if (Symbols.Stm32Fsmc.Value)
            {
                Stm3210eLcd = this.Config<bool>("STM3210E_LCD")
                    .Prompt("Select support for the STM3210E-EVAL LCD")
                    .Default(false)
                    .Help("Enable support for the LCD on the STM3210E-EVAL board.  See additional,\nLCD-common settings in the drivers/lcd/CSConfig.cs.");
                if (Symbols.Stm3210eLcd.Value)
                {
                    Symbols.Lcd.Value = true;
                }
            }

            if (Stm3210eLcd.Value)
            {
                Stm3210eLcdBacklight = this.Config<bool>("STM3210E_LCD_BACKLIGHT")
                    .Prompt("LCD backlight support")
                    .Default(false)
                    .Help("Define to support a backlight.");
            }

            if (Stm3210eLcdBacklight.Value && Symbols.Stm32Tim1.Value)
            {
                Stm3210eLcdPwm = this.Config<bool>("STM3210E_LCD_PWM")
                    .Prompt("LCD backlight PWM control")
                    .Default(false)
                    .Help("If STM32_TIM1 is also defined, then an adjustable backlight will be\nprovided using timer 1 to generate various pulse widths.  The\ngranularity of the settings is determined by LCD_MAXPOWER.  If STM3210E_LCD_PWM\n(or STM32_TIM1) is not defined, then a simple on/off backlight is\nprovided.");
            }

            if (Stm3210eLcd.Value)
            {
                Stm3210eLcdRdshift = this.Config<int>("STM3210E_LCD_RDSHIFT")
                    .Prompt("LCD data shift")
                    .Default(5)
                    .Help("When reading 16-bit gram data, there appears to be a shift in the returned\ndata.  This value fixes the offset.  Default 5.");
            }

            if (Stm3210eLcd.Value)
            {
                Stm3210eAm240320Disable = this.Config<bool>("STM3210E_AM240320_DISABLE")
                    .Prompt("Disable AM240320 support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option");
            }

            if (Stm3210eLcd.Value)
            {
                Stm3210eSpfd5408bDisable = this.Config<bool>("STM3210E_SPFD5408B_DISABLE")
                    .Prompt("Disable SPFD5408B support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option");
            }

            if (Stm3210eLcd.Value)
            {
                Stm3210eR61580Disable = this.Config<bool>("STM3210E_R61580_DISABLE")
                    .Prompt("Disable R61580 support")
                    .Default(false)
                    .Help("The LCD driver dynamically selects the LCD based on the reported LCD\nID value.  However, code size can be reduced by suppressing support for\nindividual LCDs using this option");
            }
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
            PmButtonsMin = this.Config<int>("PM_BUTTONS_MIN")
                .Prompt("Minimum button number")
                .Default(0)
                .Help("The lowest button code to use for PM testing (see board.h)");
        }

        if (PmButtons.Value)
        {
            PmButtonsMax = this.Config<int>("PM_BUTTONS_MAX")
                .Prompt("Maximum button number")
                .Default(7)
                .Help("The highest button code to use for PM testing (see board.h)");
        }

        if (PmButtons.Value)
        {
            PmIrqbuttonsMin = this.Config<int>("PM_IRQBUTTONS_MIN")
                .Prompt("Minimum interrupting button number")
                .Default(0)
                .Help("The lowest interrupting button code to use for PM testing (see board.h)");
        }

        if (PmButtons.Value)
        {
            PmIrqbuttonsMax = this.Config<int>("PM_IRQBUTTONS_MAX")
                .Prompt("Maximum interrupting button number")
                .Default(7)
                .Help("The highest interrupting button code to use for PM testing (see board.h)");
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
