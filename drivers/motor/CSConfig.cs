using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Motor;

internal sealed class MotorMenu : Menu
{
    public Config<bool> Motor { get; private set; } = null!;
    public Config<bool> MotorUpper { get; private set; } = null!;
    public Config<bool> MotorUpperHavePosition { get; private set; } = null!;
    public Config<bool> MotorUpperHaveDirection { get; private set; } = null!;
    public Config<bool> MotorUpperHaveSpeed { get; private set; } = null!;
    public Config<bool> MotorUpperHaveTorque { get; private set; } = null!;
    public Config<bool> MotorUpperHaveForce { get; private set; } = null!;
    public Config<bool> MotorUpperHaveAcceleration { get; private set; } = null!;
    public Config<bool> MotorUpperHaveDeceleration { get; private set; } = null!;
    public Config<bool> MotorUpperHaveInputVoltage { get; private set; } = null!;
    public Config<bool> MotorUpperHaveInputCurrent { get; private set; } = null!;
    public Config<bool> MotorUpperHaveInputPower { get; private set; } = null!;
    public Config<bool> Stepper { get; private set; } = null!;
    public Config<bool> StepperUpper { get; private set; } = null!;
    public Config<bool> StepperA4988 { get; private set; } = null!;
    public Config<bool> StepperDrv8825 { get; private set; } = null!;

    internal MotorMenu()
    {
        Motor = this.Config<bool>("MOTOR", isMenu: true)
            .Prompt("Motor control drivers")
            .Default(false);

        if (Motor.Value)
        {
            MotorUpper = this.Config<bool>("MOTOR_UPPER")
                .Prompt("Motor generic upper-half driver")
                .Default(false)
                .Help("Enables building of a motor generic upper half driver.");

            if (MotorUpper.Value)
            {
                MotorUpperHavePosition = this.Config<bool>("MOTOR_UPPER_HAVE_POSITION")
                    .Prompt("Have position control")
                    .Default(false);

                MotorUpperHaveDirection = this.Config<bool>("MOTOR_UPPER_HAVE_DIRECTION")
                    .Prompt("Have direction control")
                    .Default(false);

                MotorUpperHaveSpeed = this.Config<bool>("MOTOR_UPPER_HAVE_SPEED")
                    .Prompt("Have speed control")
                    .Default(false);

                MotorUpperHaveTorque = this.Config<bool>("MOTOR_UPPER_HAVE_TORQUE")
                    .Prompt("Have torque control (rotary motors)")
                    .Default(false);

                MotorUpperHaveForce = this.Config<bool>("MOTOR_UPPER_HAVE_FORCE")
                    .Prompt("Have force control (linear motors)")
                    .Default(false);

                MotorUpperHaveAcceleration = this.Config<bool>("MOTOR_UPPER_HAVE_ACCELERATION")
                    .Prompt("Have acceleration control")
                    .Default(false);

                MotorUpperHaveDeceleration = this.Config<bool>("MOTOR_UPPER_HAVE_DECELERATION")
                    .Prompt("Have deceleration control")
                    .Default(false);

                MotorUpperHaveInputVoltage = this.Config<bool>("MOTOR_UPPER_HAVE_INPUT_VOLTAGE")
                    .Prompt("Have input voltage protection")
                    .Default(false);

                MotorUpperHaveInputCurrent = this.Config<bool>("MOTOR_UPPER_HAVE_INPUT_CURRENT")
                    .Prompt("Have input current protection")
                    .Default(false);

                MotorUpperHaveInputPower = this.Config<bool>("MOTOR_UPPER_HAVE_INPUT_POWER")
                    .Prompt("Have input power protection")
                    .Default(false);
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Motor.Foc.FocMenu>();
        }

        Stepper = this.Config<bool>("STEPPER", isMenu: true)
            .Prompt("Stepper control drivers")
            .Default(false);

        if (Stepper.Value)
        {
            StepperUpper = this.Config<bool>("STEPPER_UPPER")
                .Prompt("Stepper Motor Generic upper-half driver")
                .Default(false)
                .Help("Enables building of a stepper generic upper half driver.");

            StepperA4988 = this.Config<bool>("STEPPER_A4988")
                .Prompt("A4988 Stepper Motor Driver")
                .Default(false)
                .Help("Enables A4988 stepper driver.");

            StepperDrv8825 = this.Config<bool>("STEPPER_DRV8825")
                .Prompt("DRV8825 Stepper Motor Driver")
                .Default(false)
                .Help("Enables DRV8825 stepper driver.");
        }
    }
}
