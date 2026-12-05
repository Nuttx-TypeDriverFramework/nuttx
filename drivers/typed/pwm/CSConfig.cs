using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Pwm;

internal sealed class PwmMenu : Menu
{
    public Config<bool> OsPwm { get; private set; } = null!;

    internal PwmMenu()
    {
        OsPwm = this.Config<bool>("OS_PWM")
            .Default(false);
    }
}
