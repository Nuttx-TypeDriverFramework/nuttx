using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Odrive36;

internal sealed class Odrive36Menu : Menu
{
    public enum ODriveVoltageVersion { Value56, Value24 }
    public Choice<ODriveVoltageVersion> SelectedODriveVoltageVersion { get; private set; } = null!;
    public Config<bool> OdriveFocFoc0 { get; private set; } = null!;
    public Config<bool> OdriveFocFoc1 { get; private set; } = null!;
    public Config<bool> OdriveFocVbus { get; private set; } = null!;
    public Config<bool> OdriveFocTemp { get; private set; } = null!;

    internal Odrive36Menu()
    {
        if (Symbols.ArchBoardOdrive36.Value)
        {
            SelectedODriveVoltageVersion = this.Choice<ODriveVoltageVersion>(choice =>
            {
                choice.Prompt("ODrive voltage version");
                choice.Default(ODriveVoltageVersion.Value56);

                choice.Option(ODriveVoltageVersion.Value56, "ODRIVE_HW_VOLTAGE_56", "ODrive 56V version");

                choice.Option(ODriveVoltageVersion.Value24, "ODRIVE_HW_VOLTAGE_24", "ODrive 24V version");
            });

            if (Symbols.MotorFoc.Value)
            {
                OdriveFocFoc0 = this.Config<bool>("ODRIVE_FOC_FOC0")
                    .Prompt("ODrive enable support for FOC device 0")
                    .Default(true);

                if (OdriveFocFoc0.Value)
                {
                }

                OdriveFocFoc1 = this.Config<bool>("ODRIVE_FOC_FOC1")
                    .Prompt("ODrive enable support for FOC device 1")
                    .Default(true);

                if (OdriveFocFoc1.Value)
                {
                }

                OdriveFocVbus = this.Config<bool>("ODRIVE_FOC_VBUS")
                    .Prompt("ODrive VBUS ADC support")
                    .Default(false);

                OdriveFocTemp = this.Config<bool>("ODRIVE_FOC_TEMP")
                    .Prompt("ODrive Temperature ADC support")
                    .Default(false);
            }
        }
    }
}
