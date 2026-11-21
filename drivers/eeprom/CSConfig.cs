using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Eeprom;

internal sealed class EepromMenu : Menu
{
    public Config<bool> Eeprom { get; private set; } = null!;
    public Config<bool> SpiEe25xx { get; private set; } = null!;
    public Config<int> Ee25xxSpimode { get; private set; } = null!;
    public Config<int> Ee25xxFrequency { get; private set; } = null!;
    public Config<int> Ee25xxStartDelay { get; private set; } = null!;
    public Config<int> Ee25xxStopDelay { get; private set; } = null!;
    public Config<int> Ee25xxCsDelay { get; private set; } = null!;
    public Config<int> Ee25xxIfdelay { get; private set; } = null!;
    public Config<bool> I2cEe24xx { get; private set; } = null!;
    public Config<int> Ee24xxFrequency { get; private set; } = null!;
    public Config<bool> At24csUuid { get; private set; } = null!;

    internal EepromMenu()
    {
        Eeprom = this.Config<bool>("EEPROM", isMenu: true)
            .Prompt("EEPROM support")
            .Default(false)
            .Help("This directory holds implementations of EEPROM drivers.");

        if (Eeprom.Value)
        {
            if (Symbols.Spi.Value)
            {
                SpiEe25xx = this.Config<bool>("SPI_EE_25XX")
                    .Prompt("Microchip 25xxNNN / Atmel AT25NNN / ST M95NNN SPI EEPROM devices")
                    .Default(false)
                    .Help("This selection enables support for the Microchip/Atmel/ST SPI EEPROM\ndevices");
            }

            if (SpiEe25xx.Value)
            {
                Ee25xxSpimode = this.Config<int>("EE25XX_SPIMODE")
                    .Prompt("SPI mode (0-3)")
                    .Default(0);

                Ee25xxFrequency = this.Config<int>("EE25XX_FREQUENCY")
                    .Prompt("SPI EEPROM SCK frequency")
                    .Default(10000000)
                    .Help("Default SPI bus frequency, it can be overwritten at runtime using the\nEEPIOC_SETSPEED ioctl. See eeprom/eeprom.h.");

                if (Symbols.SpiDelayControl.Value)
                {
                    Ee25xxStartDelay = this.Config<int>("EE25XX_START_DELAY")
                        .Prompt("SPI start delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000)
                        .Help("The delay between CS active and first CLK. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Ee25xxStopDelay = this.Config<int>("EE25XX_STOP_DELAY")
                        .Prompt("SPI stop delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000)
                        .Help("The delay between last CLK and CS inactive. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Ee25xxCsDelay = this.Config<int>("EE25XX_CS_DELAY")
                        .Prompt("SPI CS delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000)
                        .Help("The delay between CS inactive and CS active again. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Ee25xxIfdelay = this.Config<int>("EE25XX_IFDELAY")
                        .Prompt("SPI interface delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000)
                        .Help("The delay between frames. In ns.");
                }
            }

            if (Symbols.I2c.Value)
            {
                I2cEe24xx = this.Config<bool>("I2C_EE_24XX")
                    .Prompt("Microchip 24xxNNN / Atmel AT24NNN / ST M24NNN I2C EEPROM devices")
                    .Default(false)
                    .Help("This selection enables support for the Microchip/Atmel/ST I2C EEPROM\ndevices");
            }

            if (I2cEe24xx.Value)
            {
                Ee24xxFrequency = this.Config<int>("EE24XX_FREQUENCY")
                    .Prompt("I2C EEPROM frequency (100000 or 400000)")
                    .Default(100000)
                    .Help("Default I2C bus frequency, it can be overwritten at runtime using the\nEEPIOC_SETSPEED ioctl. See eeprom/eeprom.h.");

                At24csUuid = this.Config<bool>("AT24CS_UUID")
                    .Prompt("Device driver support for Atmel AT24CSxx UUID")
                    .Default(false)
                    .Help("The Atmel AT24CSxx family have a 128-bit UUID which appears as\nanother I2C slave whose address is offset from the EEPROM by +8.\nThis option registers a char device driver with the \".uuid\" suffix.");
            }
        }
    }
}
