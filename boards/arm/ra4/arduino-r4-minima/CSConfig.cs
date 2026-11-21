using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Ra4.ArduinoR4Minima;

internal sealed class ArduinoR4MinimaMenu : Menu
{
    public Config<int> ArduinoR4MinimaPwmChannel { get; private set; } = null!;

    internal ArduinoR4MinimaMenu()
    {
        if (Symbols.ArchBoardArduinoR4Minima.Value)
        {
            if (Symbols.Pwm.Value && Symbols.RaPwm.Value)
            {
                ArduinoR4MinimaPwmChannel = this.Config<int>("ARDUINO_R4_MINIMA_PWM_CHANNEL")
                    .Prompt("PWM channel number")
                    .Default(0, when: static () => Symbols.RaGpt0Pwm.Value)
                    .Default(1, when: static () => Symbols.RaGpt1Pwm.Value)
                    .Default(2, when: static () => Symbols.RaGpt2Pwm.Value)
                    .Default(3, when: static () => Symbols.RaGpt3Pwm.Value)
                    .Default(4, when: static () => Symbols.RaGpt4Pwm.Value)
                    .Default(5, when: static () => Symbols.RaGpt5Pwm.Value)
                    .Default(6, when: static () => Symbols.RaGpt6Pwm.Value)
                    .Default(7, when: static () => Symbols.RaGpt7Pwm.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Help("Selects the PWM channel number that will be used to perform the PWM\ntest.  See apps/examples/pwm.");
            }
        }
    }
}
