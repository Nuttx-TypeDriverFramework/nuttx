using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Motor.Foc;

internal sealed class FocMenu : Menu
{
    public Config<bool> MotorFoc { get; private set; } = null!;
    public Config<int> MotorFocInst { get; private set; } = null!;
    public Config<int> MotorFocPhases { get; private set; } = null!;
    public Config<int> MotorFocShunts { get; private set; } = null!;
    public Config<bool> MotorFocBemfSense { get; private set; } = null!;
    public Config<bool> MotorFocTrace { get; private set; } = null!;
    public Config<bool> MotorFocDummy { get; private set; } = null!;
    public Config<bool> MotorFocFocpwr { get; private set; } = null!;
    public Config<bool> MotorFocDrv8301 { get; private set; } = null!;

    internal FocMenu()
    {
        MotorFoc = this.Config<bool>("MOTOR_FOC", isMenu: true)
            .Prompt("FOC (Field Oriented Controller) driver support")
            .Default(false)
            .Help("Enables building of the \"upper-half\" FOC driver.");

        if (MotorFoc.Value)
        {
            MotorFocInst = this.Config<int>("MOTOR_FOC_INST")
                .Prompt("FOC instances")
                .Default(1);

            MotorFocPhases = this.Config<int>("MOTOR_FOC_PHASES")
                .Prompt("FOC phases number")
                .Default(3);

            MotorFocShunts = this.Config<int>("MOTOR_FOC_SHUNTS")
                .Prompt("FOC number of shunts")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("Number of shunts supported (or other types of current sensors).\nAny current reconstruction must be done on the lower-half side.");

            MotorFocBemfSense = this.Config<bool>("MOTOR_FOC_BEMF_SENSE")
                .Prompt("FOC support for Back-EMF sensing")
                .Default(false);

            MotorFocTrace = this.Config<bool>("MOTOR_FOC_TRACE")
                .Prompt("FOC trace support")
                .Default(false)
                .Help("Enables FOC driver trace interface.");

            MotorFocDummy = this.Config<bool>("MOTOR_FOC_DUMMY")
                .Prompt("Simulated FOC device")
                .Default(false)
                .Help("Build a simulated lower-half FOC device");

            MotorFocFocpwr = this.Config<bool>("MOTOR_FOC_FOCPWR");

            MotorFocDrv8301 = this.Config<bool>("MOTOR_FOC_DRV8301")
                .Prompt("DRV8301 Three-Phase Gate Driver")
                .Default(false)
                .Help("Enables FOC power-stage DRV8301 driver.");
            if (Symbols.MotorFocDrv8301.Value)
            {
                Symbols.MotorFocFocpwr.Value = true;
            }
        }
    }
}
