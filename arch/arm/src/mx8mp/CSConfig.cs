using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Mx8mp;

internal sealed class Mx8mpMenu : Menu
{
    public Mx8mpIMx8mpPeripheralSelectionMenu IMx8mpPeripheralSelection { get; private set; } = null!;

    internal Mx8mpMenu()
    {
        this.Comment("i.MX8MP Configuration Options");

        IMx8mpPeripheralSelection = this.Add(new Mx8mpIMx8mpPeripheralSelectionMenu());
    }
}

internal sealed class Mx8mpIMx8mpPeripheralSelectionMenu : Menu
{
    public Config<bool> Mx8mpUart1 { get; private set; } = null!;
    public Config<bool> Mx8mpUart2 { get; private set; } = null!;
    public Config<bool> Mx8mpUart3 { get; private set; } = null!;
    public Config<bool> Mx8mpUart4 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c { get; private set; } = null!;
    public Config<bool> Mx8mpI2c1 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c2 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c3 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c4 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c5 { get; private set; } = null!;
    public Config<bool> Mx8mpI2c6 { get; private set; } = null!;
    public Config<bool> Mx8mpI2cDriver { get; private set; } = null!;
    public Config<bool> Mx8mpSpi { get; private set; } = null!;
    public Config<bool> Mx8mpSpi1 { get; private set; } = null!;
    public Config<bool> Mx8mpSpi2 { get; private set; } = null!;
    public Config<bool> Mx8mpSpi3 { get; private set; } = null!;
    public Config<bool> Mx8mpSpiDriver { get; private set; } = null!;
    public Config<bool> Mx8mpRpmsg { get; private set; } = null!;

    internal Mx8mpIMx8mpPeripheralSelectionMenu() : base("i.MX8MP Peripheral Selection")
    {
        Mx8mpUart1 = this.Config<bool>("MX8MP_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Mx8mpUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Mx8mpUart2 = this.Config<bool>("MX8MP_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Mx8mpUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Mx8mpUart3 = this.Config<bool>("MX8MP_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Mx8mpUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Mx8mpUart4 = this.Config<bool>("MX8MP_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.Mx8mpUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Mx8mpI2c = this.Config<bool>("MX8MP_I2C")
            .Prompt("I2C Master")
            .Help("Build in support for I2C master mode.");
        if (Symbols.Mx8mpI2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Mx8mpI2c.Value)
        {
            Mx8mpI2c1 = this.Config<bool>("MX8MP_I2C1")
                .Prompt("I2C1")
                .Default(false);
            if (Symbols.Mx8mpI2c1.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2c2 = this.Config<bool>("MX8MP_I2C2")
                .Prompt("I2C2")
                .Default(false);
            if (Symbols.Mx8mpI2c2.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2c3 = this.Config<bool>("MX8MP_I2C3")
                .Prompt("I2C3")
                .Default(false);
            if (Symbols.Mx8mpI2c3.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2c4 = this.Config<bool>("MX8MP_I2C4")
                .Prompt("I2C4")
                .Default(false);
            if (Symbols.Mx8mpI2c4.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2c5 = this.Config<bool>("MX8MP_I2C5")
                .Prompt("I2C5")
                .Default(false);
            if (Symbols.Mx8mpI2c5.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2c6 = this.Config<bool>("MX8MP_I2C6")
                .Prompt("I2C6")
                .Default(false);
            if (Symbols.Mx8mpI2c6.Value)
            {
                Symbols.I2c.Value = true;
            }

            Mx8mpI2cDriver = this.Config<bool>("MX8MP_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");
            if (Symbols.Mx8mpI2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Mx8mpSpi = this.Config<bool>("MX8MP_SPI")
            .Prompt("SPI Master")
            .Help("Build in support for SPI master mode.");
        if (Symbols.Mx8mpSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Mx8mpSpi.Value)
        {
            Mx8mpSpi1 = this.Config<bool>("MX8MP_SPI1")
                .Prompt("SPI1")
                .Default(false);
            if (Symbols.Mx8mpSpi1.Value)
            {
                Symbols.Spi.Value = true;
            }

            Mx8mpSpi2 = this.Config<bool>("MX8MP_SPI2")
                .Prompt("SPI2")
                .Default(false);
            if (Symbols.Mx8mpSpi2.Value)
            {
                Symbols.Spi.Value = true;
            }

            Mx8mpSpi3 = this.Config<bool>("MX8MP_SPI3")
                .Prompt("SPI3")
                .Default(false);
            if (Symbols.Mx8mpSpi3.Value)
            {
                Symbols.Spi.Value = true;
            }

            Mx8mpSpiDriver = this.Config<bool>("MX8MP_SPI_DRIVER")
                .Prompt("SPI character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/spi[N] that may b\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.");
            if (Symbols.Mx8mpSpiDriver.Value)
            {
                Symbols.SpiDriver.Value = true;
            }
        }

        if (Symbols.DevRpmsg.Value)
        {
            Mx8mpRpmsg = this.Config<bool>("MX8MP_RPMSG")
                .Prompt("RPMSG support")
                .Default(true)
                .Help("Enable RPMSG shared memory and behave as a client device that can be\naccessed by the IMX8MP A53 core running Linux IMX.");
        }
    }
}
