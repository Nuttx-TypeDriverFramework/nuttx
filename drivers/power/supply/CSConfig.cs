using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Supply;

internal sealed class SupplyMenu : Menu
{
    public SupplyPowerSupplySupportMenu PowerSupplySupport { get; private set; } = null!;

    internal SupplyMenu()
    {
        PowerSupplySupport = this.Add(new SupplyPowerSupplySupportMenu());
    }
}

internal sealed class SupplyPowerSupplySupportMenu : Menu
{
    public Config<bool> DriversPowerled { get; private set; } = null!;
    public Config<bool> DriversSmps { get; private set; } = null!;
    public Config<bool> SmpsHaveOutputVoltage { get; private set; } = null!;
    public Config<bool> SmpsHaveOutputCurrent { get; private set; } = null!;
    public Config<bool> SmpsHaveOutputPower { get; private set; } = null!;
    public Config<bool> SmpsHaveInputVoltage { get; private set; } = null!;
    public Config<bool> SmpsHaveInputCurrent { get; private set; } = null!;
    public Config<bool> SmpsHaveInputPower { get; private set; } = null!;
    public Config<bool> SmpsHaveEfficiency { get; private set; } = null!;
    public Config<bool> Regulator { get; private set; } = null!;
    public Config<bool> RegulatorGpio { get; private set; } = null!;
    public Config<bool> RegulatorRpmsg { get; private set; } = null!;
    public Config<bool> RegulatorAct8945a { get; private set; } = null!;
    public SupplyAct8945aRegulatorSystemFunctionsMenu Act8945aRegulatorSystemFunctions { get; private set; } = null!;
    public SupplyAct8945aDcdc1ConfigurationMenu Act8945aDcdc1Configuration { get; private set; } = null!;
    public SupplyAct8945aDcdc2ConfigurationMenu Act8945aDcdc2Configuration { get; private set; } = null!;
    public SupplyAct8945aDcdc3ConfigurationMenu Act8945aDcdc3Configuration { get; private set; } = null!;
    public SupplyAct8945aLdoOutput1ConfigurationMenu Act8945aLdoOutput1Configuration { get; private set; } = null!;
    public SupplyAct8945aLdoOutput2ConfigurationMenu Act8945aLdoOutput2Configuration { get; private set; } = null!;
    public SupplyAct8945aLdoOutput3ConfigurationMenu Act8945aLdoOutput3Configuration { get; private set; } = null!;
    public SupplyAct8945aLdoOutput4ConfigurationMenu Act8945aLdoOutput4Configuration { get; private set; } = null!;

    internal SupplyPowerSupplySupportMenu() : base("Power Supply Support")
    {
        DriversPowerled = this.Config<bool>("DRIVERS_POWERLED")
            .Prompt("High Power LED driver")
            .Default(false)
            .Help("Enables building of an powerled upper half driver.");

        DriversSmps = this.Config<bool>("DRIVERS_SMPS", isMenu: true)
            .Prompt("Switched-Mode Power Supply (SMPS)")
            .Default(false)
            .Help("Enables building of an SMPS upper half driver.");

        if (DriversSmps.Value)
        {
            SmpsHaveOutputVoltage = this.Config<bool>("SMPS_HAVE_OUTPUT_VOLTAGE")
                .Prompt("Have Output Voltage")
                .Default(false);

            SmpsHaveOutputCurrent = this.Config<bool>("SMPS_HAVE_OUTPUT_CURRENT")
                .Prompt("Have Output Current")
                .Default(false);

            SmpsHaveOutputPower = this.Config<bool>("SMPS_HAVE_OUTPUT_POWER")
                .Prompt("Have Output Power")
                .Default(false);

            SmpsHaveInputVoltage = this.Config<bool>("SMPS_HAVE_INPUT_VOLTAGE")
                .Prompt("Have Input Voltage")
                .Default(false);

            SmpsHaveInputCurrent = this.Config<bool>("SMPS_HAVE_INPUT_CURRENT")
                .Prompt("Have Input Current")
                .Default(false);

            SmpsHaveInputPower = this.Config<bool>("SMPS_HAVE_INPUT_POWER")
                .Prompt("Have Input Power")
                .Default(false);

            SmpsHaveEfficiency = this.Config<bool>("SMPS_HAVE_EFFICIENCY")
                .Prompt("Have Power Efficiency")
                .Default(false);
        }

        Regulator = this.Config<bool>("REGULATOR")
            .Prompt("Regulator core driver support")
            .Default(false)
            .Help("The regulator core driver implements the upper layer framework that the lower\nlayer driver can register with, and the common regulator APIs that are easy\nfor other drivers to call for the control of their power supply.");

        if (Regulator.Value)
        {
            RegulatorGpio = this.Config<bool>("REGULATOR_GPIO")
                .Prompt("Regulator gpio driver support")
                .Default(false)
                .Help("The regulator gpio driver implements the lower regulator ops that use gpio to\ncontrol to regulator.");

            if (Symbols.Rpmsg.Value)
            {
                RegulatorRpmsg = this.Config<bool>("REGULATOR_RPMSG")
                    .Prompt("Regulator RPMSG driver support")
                    .Default(false)
                    .Help("The RPMSG regulator driver implements the common regulator APIs, inside which\nthe regulator operations are sent from the client to the remote device via\nthe RPMSG channel. The remote device(namely server) is responsible for\nthe parse and the completion.");
            }

            RegulatorAct8945a = this.Config<bool>("REGULATOR_ACT8945A", isMenu: true)
                .Prompt("Qorvo ACT8945A regulator support - MAKE CHANGES WITH CARE")
                .Default(false)
                .Help("-----------------------------------------------------------------------\nTAKE GREAT CARE - BOARD DAMAGE MAY RESULT FROM INNAPPROPIATE CHANGES\n-----------------------------------------------------------------------\n\nThe ACT8945A regulator driver implements the lower regulator ops that\nuse I2C to control the regulator functions.");

            if (RegulatorAct8945a.Value)
            {
                Act8945aRegulatorSystemFunctions = this.Add(new SupplyAct8945aRegulatorSystemFunctionsMenu());

                Act8945aDcdc1Configuration = this.Add(new SupplyAct8945aDcdc1ConfigurationMenu());

                Act8945aDcdc2Configuration = this.Add(new SupplyAct8945aDcdc2ConfigurationMenu());

                Act8945aDcdc3Configuration = this.Add(new SupplyAct8945aDcdc3ConfigurationMenu());

                Act8945aLdoOutput1Configuration = this.Add(new SupplyAct8945aLdoOutput1ConfigurationMenu());

                Act8945aLdoOutput2Configuration = this.Add(new SupplyAct8945aLdoOutput2ConfigurationMenu());

                Act8945aLdoOutput3Configuration = this.Add(new SupplyAct8945aLdoOutput3ConfigurationMenu());

                Act8945aLdoOutput4Configuration = this.Add(new SupplyAct8945aLdoOutput4ConfigurationMenu());
            }
        }
    }
}

internal sealed class SupplyAct8945aRegulatorSystemFunctionsMenu : Menu
{
    public enum Act8945aSyslevThreshold { Value2300, Value2400, Value2500, Value2600, Value2700, Value2800, Value2900, Value3000, Value3100, Value3200, Value3300, Value3400, Value3500, Value3600, Value3700, Value3800 }
    public enum Act8945aSyslevMode { Interrupt, Shutdown }
    public enum Act8945aResetTimerSetting { Value64, Value260 }
    public Choice<Act8945aSyslevThreshold> SelectedAct8945aSyslevThreshold { get; private set; } = null!;
    public Choice<Act8945aSyslevMode> SelectedAct8945aSyslevMode { get; private set; } = null!;
    public Choice<Act8945aResetTimerSetting> SelectedAct8945aResetTimerSetting { get; private set; } = null!;

    internal SupplyAct8945aRegulatorSystemFunctionsMenu() : base("ACT8945A Regulator System Functions")
    {
        SelectedAct8945aSyslevThreshold = this.Choice<Act8945aSyslevThreshold>(choice =>
        {
            choice.Prompt("ACT8945A SYSLEV threshold");
            choice.Default(Act8945aSyslevThreshold.Value3000);
            choice.Help("The SYSLEV voltage below which the configured SYSLEV mode will be triggered.");

            choice.Option(Act8945aSyslevThreshold.Value2300, "ACT8945A_SYSLEV_2300", "2.3V");

            choice.Option(Act8945aSyslevThreshold.Value2400, "ACT8945A_SYSLEV_2400", "2.4V");

            choice.Option(Act8945aSyslevThreshold.Value2500, "ACT8945A_SYSLEV_2500", "2.5");

            choice.Option(Act8945aSyslevThreshold.Value2600, "ACT8945A_SYSLEV_2600", "2.6V");

            choice.Option(Act8945aSyslevThreshold.Value2700, "ACT8945A_SYSLEV_2700", "2.7V");

            choice.Option(Act8945aSyslevThreshold.Value2800, "ACT8945A_SYSLEV_2800", "2.8V");

            choice.Option(Act8945aSyslevThreshold.Value2900, "ACT8945A_SYSLEV_2900", "2.9V");

            choice.Option(Act8945aSyslevThreshold.Value3000, "ACT8945A_SYSLEV_3000", "3.0V");

            choice.Option(Act8945aSyslevThreshold.Value3100, "ACT8945A_SYSLEV_3100", "3.1V");

            choice.Option(Act8945aSyslevThreshold.Value3200, "ACT8945A_SYSLEV_3200", "3.2V");

            choice.Option(Act8945aSyslevThreshold.Value3300, "ACT8945A_SYSLEV_3300", "3.3V");

            choice.Option(Act8945aSyslevThreshold.Value3400, "ACT8945A_SYSLEV_3400", "3.4V");

            choice.Option(Act8945aSyslevThreshold.Value3500, "ACT8945A_SYSLEV_3500", "3.5V");

            choice.Option(Act8945aSyslevThreshold.Value3600, "ACT8945A_SYSLEV_3600", "3.6V");

            choice.Option(Act8945aSyslevThreshold.Value3700, "ACT8945A_SYSLEV_3700", "3.7V");

            choice.Option(Act8945aSyslevThreshold.Value3800, "ACT8945A_SYSLEV_3800", "3.8V");
        });

        SelectedAct8945aSyslevMode = this.Choice<Act8945aSyslevMode>(choice =>
        {
            choice.Prompt("ACT8945A SYSLEV mode");
            choice.Default(Act8945aSyslevMode.Interrupt);
            choice.Help("Determines the response to the SYSLEV voltage detector\n- Generate an interrupt when Vsys < SYSLEV threshold, or\n- Automatic shutdown    when Vsys < SYSLEV threshold");

            choice.Option(Act8945aSyslevMode.Interrupt, "ACT8945A_SYSLEV_MODE_INTERRUPT", "Interrupt")
                .Help("Generates an interrupt when Vsys < SYSLEV threshold.\nSelecting this will unmask the SYSLEV interrupt as well.");

            choice.Option(Act8945aSyslevMode.Shutdown, "ACT8945A_SYSLEV_MODE_SHUTDOWN", "Shutdown")
                .Help("Automatic shutdown when Vsys < SYSLEV threshold");
        });

        SelectedAct8945aResetTimerSetting = this.Choice<Act8945aResetTimerSetting>(choice =>
        {
            choice.Prompt("ACT8945A Reset Timer Setting");
            choice.Default(Act8945aResetTimerSetting.Value64);
            choice.Help("Defines the reset timeout threshold.");

            choice.Option(Act8945aResetTimerSetting.Value64, "ACT8945A_TRST_64", "64ms");

            choice.Option(Act8945aResetTimerSetting.Value260, "ACT8945A_TRST_260", "260ms");
        });
    }
}

internal sealed class SupplyAct8945aDcdc1ConfigurationMenu : Menu
{
    public Config<string> Act8945aDcdc1Name { get; private set; } = null!;
    public Config<bool> Act8945aDcdc1BootOn { get; private set; } = null!;
    public Config<bool> Act8945aDcdc1ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc1MinUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc1MaxUv { get; private set; } = null!;

    internal SupplyAct8945aDcdc1ConfigurationMenu() : base("ACT8945A DCDC1 Configuration")
    {
        Act8945aDcdc1Name = this.Config<string>("ACT8945A_DCDC1_NAME")
            .Prompt("DCDC1 name")
            .Default("ACT8945A_DCDC1")
            .Help("This is the name used for the ACT8945A DCDC converter output 1.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aDcdc1BootOn = this.Config<bool>("ACT8945A_DCDC1_BOOT_ON")
            .Prompt("Enable DCDC1")
            .Default(true);

        Act8945aDcdc1ApplyUv = this.Config<bool>("ACT8945A_DCDC1_APPLY_UV")
            .Prompt("Apply DCDC1 new voltage at initialisation")
            .Default(false)
            .Help("If set, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf not set, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.\n\nDO NOT CHANGE THIS UNLESS YOU KNOW WHAT YOU ARE DOING! It is usually\na critical processor voltage rail.");

        Act8945aDcdc1MinUv = this.Config<int>("ACT8945A_DCDC1_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aDcdc1MaxUv = this.Config<int>("ACT8945A_DCDC1_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");
    }
}

internal sealed class SupplyAct8945aDcdc2ConfigurationMenu : Menu
{
    public Config<string> Act8945aDcdc2Name { get; private set; } = null!;
    public Config<bool> Act8945aDcdc2BootOn { get; private set; } = null!;
    public Config<bool> Act8945aDcdc2ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc2MinUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc2MaxUv { get; private set; } = null!;

    internal SupplyAct8945aDcdc2ConfigurationMenu() : base("ACT8945A DCDC2 Configuration")
    {
        Act8945aDcdc2Name = this.Config<string>("ACT8945A_DCDC2_NAME")
            .Prompt("DCDC2 name")
            .Default("ACT8945A_DCDC2")
            .Help("This is the name used for the ACT8945A DCDC converter output 2.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aDcdc2BootOn = this.Config<bool>("ACT8945A_DCDC2_BOOT_ON")
            .Prompt("Enable DCDC2")
            .Default(true);

        Act8945aDcdc2ApplyUv = this.Config<bool>("ACT8945A_DCDC2_APPLY_UV")
            .Prompt("Apply DCDC2 new voltage at initialisation")
            .Default(false)
            .Help("If set, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf not set, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=Y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.\n\nDO NOT CHANGE THIS UNLESS YOU KNOW WHAT YOU ARE DOING! It is usually\na critical processor voltage rail.");

        Act8945aDcdc2MinUv = this.Config<int>("ACT8945A_DCDC2_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aDcdc2MaxUv = this.Config<int>("ACT8945A_DCDC2_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");
    }
}

internal sealed class SupplyAct8945aDcdc3ConfigurationMenu : Menu
{
    public Config<string> Act8945aDcdc3Name { get; private set; } = null!;
    public Config<bool> Act8945aDcdc3BootOn { get; private set; } = null!;
    public Config<bool> Act8945aDcdc3ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc3MinUv { get; private set; } = null!;
    public Config<int> Act8945aDcdc3MaxUv { get; private set; } = null!;

    internal SupplyAct8945aDcdc3ConfigurationMenu() : base("ACT8945A DCDC3 Configuration")
    {
        Act8945aDcdc3Name = this.Config<string>("ACT8945A_DCDC3_NAME")
            .Prompt("DCDC3 name")
            .Default("ACT8945A_DCDC3")
            .Help("This is the name used for the ACT8945A DCDC converter output 3.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aDcdc3BootOn = this.Config<bool>("ACT8945A_DCDC3_BOOT_ON")
            .Prompt("Enable DCDC3")
            .Default(true);

        Act8945aDcdc3ApplyUv = this.Config<bool>("ACT8945A_DCDC3_APPLY_UV")
            .Prompt("Apply DCDC3 new voltage at initialisation")
            .Default(false)
            .Help("If set to 1, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf set to 0, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.\n\nDO NOT CHANGE THIS UNLESS YOU KNOW WHAT YOU ARE DOING! It is usually\na critical processor voltage rail.");

        Act8945aDcdc3MinUv = this.Config<int>("ACT8945A_DCDC3_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(3300)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aDcdc3MaxUv = this.Config<int>("ACT8945A_DCDC3_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(3300)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");
    }
}

internal sealed class SupplyAct8945aLdoOutput1ConfigurationMenu : Menu
{
    public Config<string> Act8945aLdo1Name { get; private set; } = null!;
    public Config<bool> Act8945aLdo1BootOn { get; private set; } = null!;
    public Config<bool> Act8945aLdo1ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aLdo1MinUv { get; private set; } = null!;
    public Config<int> Act8945aLdo1MaxUv { get; private set; } = null!;
    public Config<bool> Act8945aLdo1Pulldown { get; private set; } = null!;

    internal SupplyAct8945aLdoOutput1ConfigurationMenu() : base("ACT8945A LDO Output 1 Configuration")
    {
        Act8945aLdo1Name = this.Config<string>("ACT8945A_LDO1_NAME")
            .Prompt("LDO1 name")
            .Default("ACT8945A_LDO1")
            .Help("This is the name used for the ACT8945A LDO converter output 1.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aLdo1BootOn = this.Config<bool>("ACT8945A_LDO1_BOOT_ON")
            .Prompt("Enable LDO1")
            .Default(true);

        Act8945aLdo1ApplyUv = this.Config<bool>("ACT8945A_LDO1_APPLY_UV")
            .Prompt("Apply LDO1 new voltage at initialisation")
            .Default(false)
            .Help("If set to 1, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf set to 0, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.");

        Act8945aLdo1MinUv = this.Config<int>("ACT8945A_LDO1_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(2500)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aLdo1MaxUv = this.Config<int>("ACT8945A_LDO1_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(2500)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");

        Act8945aLdo1Pulldown = this.Config<bool>("ACT8945A_LDO1_PULLDOWN")
            .Prompt("Enable LDO1 pulldown when disabled")
            .Default(true)
            .Help("If enabled, the LDO output is discharged through a 1k5 resistor\nwhen the LDO is in shutdown");
    }
}

internal sealed class SupplyAct8945aLdoOutput2ConfigurationMenu : Menu
{
    public Config<string> Act8945aLdo2Name { get; private set; } = null!;
    public Config<bool> Act8945aLdo2BootOn { get; private set; } = null!;
    public Config<bool> Act8945aLdo2ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aLdo2MinUv { get; private set; } = null!;
    public Config<int> Act8945aLdo2MaxUv { get; private set; } = null!;
    public Config<bool> Act8945aLdo2Pulldown { get; private set; } = null!;

    internal SupplyAct8945aLdoOutput2ConfigurationMenu() : base("ACT8945A LDO Output 2 Configuration")
    {
        Act8945aLdo2Name = this.Config<string>("ACT8945A_LDO2_NAME")
            .Prompt("LDO2 name")
            .Default("ACT8945A_LDO2")
            .Help("This is the name used for the ACT8945A LDO converter output 2.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aLdo2BootOn = this.Config<bool>("ACT8945A_LDO2_BOOT_ON")
            .Prompt("Enable LDO2")
            .Default(true);

        Act8945aLdo2ApplyUv = this.Config<bool>("ACT8945A_LDO2_APPLY_UV")
            .Prompt("Apply LDO2 new voltage at initialisation")
            .Default(false)
            .Help("If set to 1, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf set to 0, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.");

        Act8945aLdo2MinUv = this.Config<int>("ACT8945A_LDO2_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(3300)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aLdo2MaxUv = this.Config<int>("ACT8945A_LDO2_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(3300)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");

        Act8945aLdo2Pulldown = this.Config<bool>("ACT8945A_LDO2_PULLDOWN")
            .Prompt("Enable LDO2 pulldown when disabled")
            .Default(true)
            .Help("If enabled, the LDO output is discharged through a 1k5 resistor\nwhen the LDO is in shutdown");
    }
}

internal sealed class SupplyAct8945aLdoOutput3ConfigurationMenu : Menu
{
    public Config<string> Act8945aLdo3Name { get; private set; } = null!;
    public Config<bool> Act8945aLdo3BootOn { get; private set; } = null!;
    public Config<bool> Act8945aLdo3ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aLdo3MinUv { get; private set; } = null!;
    public Config<int> Act8945aLdo3MaxUv { get; private set; } = null!;
    public Config<bool> Act8945aLdo3Pulldown { get; private set; } = null!;

    internal SupplyAct8945aLdoOutput3ConfigurationMenu() : base("ACT8945A LDO Output 3 Configuration")
    {
        Act8945aLdo3Name = this.Config<string>("ACT8945A_LDO3_NAME")
            .Prompt("LDO3 name")
            .Default("ACT8945A_LDO3")
            .Help("This is the name used for the ACT8945A LDO converter output 2.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aLdo3BootOn = this.Config<bool>("ACT8945A_LDO3_BOOT_ON")
            .Prompt("Enable LDO3")
            .Default(false);

        Act8945aLdo3ApplyUv = this.Config<bool>("ACT8945A_LDO3_APPLY_UV")
            .Prompt("Apply LDO3 new voltage at initialisation")
            .Default(false)
            .Help("If set to 1, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf set to 0, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.");

        Act8945aLdo3MinUv = this.Config<int>("ACT8945A_LDO3_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aLdo3MaxUv = this.Config<int>("ACT8945A_LDO3_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");

        Act8945aLdo3Pulldown = this.Config<bool>("ACT8945A_LDO3_PULLDOWN")
            .Prompt("Enable LDO3 pulldown when disabled")
            .Default(true)
            .Help("If enabled, the LDO output is discharged through a 1k5 resistor\nwhen the LDO is in shutdown");
    }
}

internal sealed class SupplyAct8945aLdoOutput4ConfigurationMenu : Menu
{
    public Config<string> Act8945aLdo4Name { get; private set; } = null!;
    public Config<bool> Act8945aLdo4BootOn { get; private set; } = null!;
    public Config<bool> Act8945aLdo4ApplyUv { get; private set; } = null!;
    public Config<int> Act8945aLdo4MinUv { get; private set; } = null!;
    public Config<int> Act8945aLdo4MaxUv { get; private set; } = null!;
    public Config<bool> Act8945aLdo4Pulldown { get; private set; } = null!;

    internal SupplyAct8945aLdoOutput4ConfigurationMenu() : base("ACT8945A LDO Output 4 Configuration")
    {
        Act8945aLdo4Name = this.Config<string>("ACT8945A_LDO4_NAME")
            .Prompt("LDO4 name")
            .Default("ACT8945A_LDO4")
            .Help("This is the name used for the ACT8945A LDO converter output 2.\nIt is used as the consumer name when you get or put a regulator.");

        Act8945aLdo4BootOn = this.Config<bool>("ACT8945A_LDO4_BOOT_ON")
            .Prompt("Enable LDO4")
            .Default(false);

        Act8945aLdo4ApplyUv = this.Config<bool>("ACT8945A_LDO4_APPLY_UV")
            .Prompt("Apply LDO4 new voltage at initialisation")
            .Default(false)
            .Help("If set, the driver will attempt to set the voltage nearest to MIN_UV,\nthat is also lower than MAX_UV, during initialisation.\n\nIf not, MIN_UV and MAX_UV values will be ignored\nduring initialisation.\n\nIf the regulator is enabled here, and APPLY_UV=y, the board\nvoltage will actually change during initialisation.\n\nIf the regulator is not enabled here, and APPLY_UV=y, the\nregulator voltage will be applied to the device in readiness for\nthe regulator being enabled later.");

        Act8945aLdo4MinUv = this.Config<int>("ACT8945A_LDO4_MIN_UV")
            .Prompt("The minimum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If =1, the voltage nearest to this, and less than\nMAX_UV will be applied during initialisation.");

        Act8945aLdo4MaxUv = this.Config<int>("ACT8945A_LDO4_MAX_UV")
            .Prompt("The maximum acceptable output voltage (600-3900mV)")
            .Default(600)
            .Range(static () => RuleValue.From("600"), static () => RuleValue.From("3900"))
            .Help("If APPLY_UV=Y, this is the maximum voltage that will be\napplied during initialisation.");

        Act8945aLdo4Pulldown = this.Config<bool>("ACT8945A_LDO4_PULLDOWN")
            .Prompt("Enable LDO4 pulldown when disabled")
            .Default(true)
            .Help("If enabled, the LDO output is discharged through a 1k5 resistor\nwhen the LDO is in shutdown");
    }
}
