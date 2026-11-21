using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k1xx.RddroneBms772;

internal sealed class RddroneBms772Menu : Menu
{
    public Config<bool> S32k1xxNrstcheckProcfs { get; private set; } = null!;
    public Config<bool> SmbusSbd { get; private set; } = null!;
    public RddroneBms772PmConfigurationMenu PmConfiguration { get; private set; } = null!;

    internal RddroneBms772Menu()
    {
        if (Symbols.ArchBoardRddroneBms772.Value)
        {
            if (Symbols.FsProcfs.Value)
            {
                S32k1xxNrstcheckProcfs = this.Config<bool>("S32K1XX_NRSTCHECK_PROCFS")
                    .Prompt("RDDRONE-BMS772 nRST Check PROCFS entry")
                    .Default(false)
                    .Help("Self-test to check that the MCU reset pin is connected to an\nexternal pull-up resistor (or an IC that pulls the pin high).\nThe input logic level is registered as a PROCFS entry.");
                if (Symbols.S32k1xxNrstcheckProcfs.Value)
                {
                    Symbols.FsProcfsRegister.Value = true;
                }
            }

            if (Symbols.I2cSlave.Value)
            {
                SmbusSbd = this.Config<bool>("SMBUS_SBD")
                    .Prompt("SMBus Smart Battery Data slave")
                    .Default(false)
                    .Help("Simple SMBus/I2C slave providing battery management data,\nspecifically implementing a subset of the Smart Battery Data\nSpecification, Revision 1.1");
            }

            if (Symbols.Pm.Value)
            {
                PmConfiguration = this.Add(new RddroneBms772PmConfigurationMenu());
            }
        }
    }
}

internal sealed class RddroneBms772PmConfigurationMenu : Menu
{
    public RddroneBms772PmConfigurationForPmStandbyModeMenu PmConfigurationForPmStandbyMode { get; private set; } = null!;
    public RddroneBms772PmConfigurationForPmSleepModeMenu PmConfigurationForPmSleepMode { get; private set; } = null!;

    internal RddroneBms772PmConfigurationMenu() : base("RDDRONE-BMS772 PM configuration")
    {
        PmConfigurationForPmStandbyMode = this.Add(new RddroneBms772PmConfigurationForPmStandbyModeMenu());

        PmConfigurationForPmSleepMode = this.Add(new RddroneBms772PmConfigurationForPmSleepModeMenu());
    }
}

internal sealed class RddroneBms772PmConfigurationForPmStandbyModeMenu : Menu
{
    public enum McuPowerModeDuringPmStandby { RunStandby, VlprStandby }
    public Choice<McuPowerModeDuringPmStandby> SelectedMcuPowerModeDuringPmStandby { get; private set; } = null!;
    public Config<bool> PmSpiStandby { get; private set; } = null!;
    public Config<bool> PmSpi0Standby { get; private set; } = null!;
    public Config<bool> PmSpi1Standby { get; private set; } = null!;
    public Config<bool> PmSerialStandby { get; private set; } = null!;
    public Config<bool> PmConsoleStandby { get; private set; } = null!;
    public Config<bool> PmSerial0Standby { get; private set; } = null!;
    public Config<bool> PmSerial1Standby { get; private set; } = null!;
    public Config<bool> PmSerial2Standby { get; private set; } = null!;

    internal RddroneBms772PmConfigurationForPmStandbyModeMenu() : base("PM configuration for PM_STANDBY mode")
    {
        SelectedMcuPowerModeDuringPmStandby = this.Choice<McuPowerModeDuringPmStandby>(choice =>
        {
            choice.Prompt("MCU power mode during PM_STANDBY");
            choice.Default(McuPowerModeDuringPmStandby.VlprStandby);

            choice.Option(McuPowerModeDuringPmStandby.RunStandby, "RUN_STANDBY", "MCU in RUN mode during PM_STANDBY")
                .Help("The MCU should remain in RUN mode during PM_STANDBY");

            choice.Option(McuPowerModeDuringPmStandby.VlprStandby, "VLPR_STANDBY", "MCU in VLPR mode during PM_STANDBY")
                .Help("The MCU should enter VLPR (very low power run) mode during PM_STANDBY");
        });

        if (Symbols.Spi.Value)
        {
            PmSpiStandby = this.Config<bool>("PM_SPI_STANDBY", isMenu: true)
                .Prompt("Enable SPI in PM_STANDBY mode")
                .Default(false)
                .Help("Enable PM configuration for SPI");
        }

        if (PmSpiStandby.Value)
        {
            if (Symbols.S32k1xxLpspi0.Value)
            {
                PmSpi0Standby = this.Config<bool>("PM_SPI0_STANDBY")
                    .Prompt("Enable LPSPI0 in PM_STANDBY mode")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpspi1.Value)
            {
                PmSpi1Standby = this.Config<bool>("PM_SPI1_STANDBY")
                    .Prompt("Enable LPSPI1 in PM_STANDBY mode")
                    .Default(false);
            }
        }

        if (Symbols.Serial.Value)
        {
            PmSerialStandby = this.Config<bool>("PM_SERIAL_STANDBY", isMenu: true)
                .Prompt("Enable serial in PM_STANDBY mode")
                .Default(false)
                .Help("Enable PM configuration for SERIAL");
        }

        if (PmSerialStandby.Value)
        {
            if (Symbols.SerialConsole.Value)
            {
                PmConsoleStandby = this.Config<bool>("PM_CONSOLE_STANDBY")
                    .Prompt("Enable serial console in PM_STANDBY")
                    .Default(false);
                if (Symbols.PmConsoleStandby.Value)
                {
                    if (Symbols.Lpuart0SerialConsole.Value)
                    {
                        Symbols.PmSerial0Standby.Value = true;
                    }
                    if (Symbols.Lpuart1SerialConsole.Value)
                    {
                        Symbols.PmSerial1Standby.Value = true;
                    }
                    if (Symbols.Lpuart2SerialConsole.Value)
                    {
                        Symbols.PmSerial2Standby.Value = true;
                    }
                }
            }

            if (Symbols.S32k1xxLpuart0.Value)
            {
                PmSerial0Standby = this.Config<bool>("PM_SERIAL0_STANDBY")
                    .Prompt("Enable LPUART0 in PM_STANDBY mode")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpuart1.Value)
            {
                PmSerial1Standby = this.Config<bool>("PM_SERIAL1_STANDBY")
                    .Prompt("Enable LPUART1 in PM_STANDBY mode")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpuart2.Value)
            {
                PmSerial2Standby = this.Config<bool>("PM_SERIAL2_STANDBY")
                    .Prompt("Enable LPUART2 in PM_STANDBY mode")
                    .Default(false);
            }
        }
    }
}

internal sealed class RddroneBms772PmConfigurationForPmSleepModeMenu : Menu
{
    public enum McuPowerModeDuringPmSleep { RunSleep, VlprSleep }
    public Choice<McuPowerModeDuringPmSleep> SelectedMcuPowerModeDuringPmSleep { get; private set; } = null!;
    public Config<bool> PmSpiSleep { get; private set; } = null!;
    public Config<bool> PmSpi0Sleep { get; private set; } = null!;
    public Config<bool> PmSpi1Sleep { get; private set; } = null!;
    public Config<bool> PmSerialSleep { get; private set; } = null!;
    public Config<bool> PmConsoleSleep { get; private set; } = null!;
    public Config<bool> PmSerial0Sleep { get; private set; } = null!;
    public Config<bool> PmSerial1Sleep { get; private set; } = null!;
    public Config<bool> PmSerial2Sleep { get; private set; } = null!;

    internal RddroneBms772PmConfigurationForPmSleepModeMenu() : base("PM configuration for PM_SLEEP mode")
    {
        SelectedMcuPowerModeDuringPmSleep = this.Choice<McuPowerModeDuringPmSleep>(choice =>
        {
            choice.Prompt("MCU power mode during PM_SLEEP");
            choice.Default(McuPowerModeDuringPmSleep.VlprSleep);

            choice.Option(McuPowerModeDuringPmSleep.RunSleep, "RUN_SLEEP", "MCU in RUN mode during PM_SLEEP")
                .Help("The MCU should remain in RUN mode during PM_SLEEP");

            choice.Option(McuPowerModeDuringPmSleep.VlprSleep, "VLPR_SLEEP", "MCU in VLPR mode during PM_STANDBY")
                .Help("The MCU should enter VLPR (very low power run) mode during PM_SLEEP");
        });

        if (Symbols.Spi.Value)
        {
            PmSpiSleep = this.Config<bool>("PM_SPI_SLEEP", isMenu: true)
                .Prompt("Enable SPI in PM_SLEEP mode")
                .Default(false)
                .Help("Enable PM configuration for SPI");
        }

        if (PmSpiSleep.Value)
        {
            if (Symbols.S32k1xxLpspi0.Value)
            {
                PmSpi0Sleep = this.Config<bool>("PM_SPI0_SLEEP", isMenu: true)
                    .Prompt("Enable LPSPI0 in PM_SLEEP")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpspi1.Value)
            {
                PmSpi1Sleep = this.Config<bool>("PM_SPI1_SLEEP", isMenu: true)
                    .Prompt("Enable LPSPI1 in PM_SLEEP")
                    .Default(false);
            }
        }

        if (Symbols.Serial.Value)
        {
            PmSerialSleep = this.Config<bool>("PM_SERIAL_SLEEP", isMenu: true)
                .Prompt("Enable serial in PM_SLEEP mode")
                .Default(false)
                .Help("Enable PM configuration for SERIAL");
        }

        if (PmSerialSleep.Value)
        {
            if (Symbols.SerialConsole.Value)
            {
                PmConsoleSleep = this.Config<bool>("PM_CONSOLE_SLEEP")
                    .Prompt("Enable serial console in PM_SLEEP")
                    .Default(false);
                if (Symbols.PmConsoleSleep.Value)
                {
                    if (Symbols.Lpuart0SerialConsole.Value)
                    {
                        Symbols.PmSerial0Sleep.Value = true;
                    }
                    if (Symbols.Lpuart1SerialConsole.Value)
                    {
                        Symbols.PmSerial1Sleep.Value = true;
                    }
                    if (Symbols.Lpuart2SerialConsole.Value)
                    {
                        Symbols.PmSerial2Sleep.Value = true;
                    }
                }
            }

            if (Symbols.S32k1xxLpuart0.Value)
            {
                PmSerial0Sleep = this.Config<bool>("PM_SERIAL0_SLEEP")
                    .Prompt("Enable LPUART0 in PM_SLEEP mode")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpuart1.Value)
            {
                PmSerial1Sleep = this.Config<bool>("PM_SERIAL1_SLEEP")
                    .Prompt("Enable LPUART1 in PM_SLEEP mode")
                    .Default(false);
            }

            if (Symbols.S32k1xxLpuart2.Value)
            {
                PmSerial2Sleep = this.Config<bool>("PM_SERIAL2_SLEEP")
                    .Prompt("Enable LPUART2 in PM_SLEEP mode")
                    .Default(false);
            }
        }
    }
}
