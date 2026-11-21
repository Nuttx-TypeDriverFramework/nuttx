using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Bcm2711;

internal sealed class Bcm2711Menu : Menu
{
    public Bcm2711BroadcomBcm2711PeripheralSelectionMenu BroadcomBcm2711PeripheralSelection { get; private set; } = null!;

    internal Bcm2711Menu()
    {
        if (Symbols.ArchChipBcm2711.Value)
        {
            this.Comment("BCM2711 configuration options");

            BroadcomBcm2711PeripheralSelection = this.Add(new Bcm2711BroadcomBcm2711PeripheralSelectionMenu());
        }
    }
}

internal sealed class Bcm2711BroadcomBcm2711PeripheralSelectionMenu : Menu
{
    public Config<bool> Bcm2711LowPeripheral { get; private set; } = null!;
    public Config<bool> Bcm2711I2c { get; private set; } = null!;
    public Config<bool> Bcm2711I2c0 { get; private set; } = null!;
    public Config<int> Bcm2711I2c0Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c0Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2c1 { get; private set; } = null!;
    public Config<int> Bcm2711I2c1Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c1Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2c3 { get; private set; } = null!;
    public Config<int> Bcm2711I2c3Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c3Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2c4 { get; private set; } = null!;
    public Config<int> Bcm2711I2c4Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c4Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2c5 { get; private set; } = null!;
    public Config<int> Bcm2711I2c5Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c5Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2c6 { get; private set; } = null!;
    public Config<int> Bcm2711I2c6Sda { get; private set; } = null!;
    public Config<int> Bcm2711I2c6Scl { get; private set; } = null!;
    public Config<bool> Bcm2711I2cDriver { get; private set; } = null!;
    public Config<bool> Bcm2711Spi { get; private set; } = null!;
    public Config<bool> Bcm2711Spi0 { get; private set; } = null!;
    public Config<int> Bcm2711Spi0Ce0 { get; private set; } = null!;
    public Config<int> Bcm2711Spi0Ce1 { get; private set; } = null!;
    public Config<int> Bcm2711Spi0Miso { get; private set; } = null!;
    public Config<int> Bcm2711Spi0Mosi { get; private set; } = null!;
    public Config<int> Bcm2711Spi0Sclk { get; private set; } = null!;
    public Config<bool> Bcm2711Spi1 { get; private set; } = null!;
    public Config<bool> Bcm2711Spi2 { get; private set; } = null!;
    public Config<bool> Bcm2711Spi3 { get; private set; } = null!;
    public Config<bool> Bcm2711Spi4 { get; private set; } = null!;
    public Config<bool> Bcm2711Spi5 { get; private set; } = null!;
    public Config<bool> Bcm2711Spi6 { get; private set; } = null!;
    public Config<bool> Bcm2711Emmc { get; private set; } = null!;
    public Config<bool> Bcm2711Emmc1 { get; private set; } = null!;
    public Config<int> Bcm2711Emmc1Xferspeed { get; private set; } = null!;
    public Config<bool> Bcm2711Emmc2 { get; private set; } = null!;
    public Config<int> Bcm2711Emmc2Xferspeed { get; private set; } = null!;
    public Config<bool> Bcm2711Framebuffer { get; private set; } = null!;
    public Config<int> Bcm2711FbWidth { get; private set; } = null!;
    public Config<int> Bcm2711FbHeight { get; private set; } = null!;
    public Config<bool> Bcm2711FbForceResolution { get; private set; } = null!;

    internal Bcm2711BroadcomBcm2711PeripheralSelectionMenu() : base("Broadcom BCM2711 Peripheral Selection")
    {
        Bcm2711LowPeripheral = this.Config<bool>("BCM2711_LOW_PERIPHERAL")
            .Prompt("BCM2711 Low Peripheral Mode")
            .Default(true)
            .Help("Use the Broadcom BCM2711 in low peripheral addressing mode.");

        Bcm2711I2c = this.Config<bool>("BCM2711_I2C")
            .Prompt("I2C Master")
            .Help("Support for I2C in master mode.");
        if (Symbols.Bcm2711I2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Bcm2711I2c.Value)
        {
            Bcm2711I2c0 = this.Config<bool>("BCM2711_I2C0")
                .Prompt("I2C0")
                .Default(false)
                .Help("Enable the I2C0 interface.\nSee board selection menu to configure the pins used by I2C0.");

            if (Bcm2711I2c0.Value)
            {
                Bcm2711I2c0Sda = this.Config<int>("BCM2711_I2C0_SDA")
                    .Prompt("I2C0 SDA pin")
                    .Default(0)
                    .Help("Selects the GPIO pin to use for I2C0 SDA.");

                Bcm2711I2c0Scl = this.Config<int>("BCM2711_I2C0_SCL")
                    .Prompt("I2C0 SCL pin")
                    .Default(1)
                    .Help("Selects the GPIO pin to use for I2C0 SCL.");
            }

            Bcm2711I2c1 = this.Config<bool>("BCM2711_I2C1")
                .Prompt("I2C1")
                .Default(false)
                .Help("Enable the I2C1 interface.\nSee board selection menu to configure the pins used by I2C1.");

            if (Bcm2711I2c1.Value)
            {
                Bcm2711I2c1Sda = this.Config<int>("BCM2711_I2C1_SDA")
                    .Prompt("I2C1 SDA pin")
                    .Default(2)
                    .Help("Selects the GPIO pin to use for I2C1 SDA.");

                Bcm2711I2c1Scl = this.Config<int>("BCM2711_I2C1_SCL")
                    .Prompt("I2C1 SCL pin")
                    .Default(3)
                    .Help("Selects the GPIO pin to use for I2C1 SCL.");
            }

            Bcm2711I2c3 = this.Config<bool>("BCM2711_I2C3")
                .Prompt("I2C3")
                .Default(false)
                .Help("Enable the I2C3 interface.\nSee board selection menu to configure the pins used by I2C3.");

            if (Bcm2711I2c3.Value)
            {
                Bcm2711I2c3Sda = this.Config<int>("BCM2711_I2C3_SDA")
                    .Prompt("I2C3 SDA pin")
                    .Default(4)
                    .Help("Selects the GPIO pin to use for I2C3 SDA.");

                Bcm2711I2c3Scl = this.Config<int>("BCM2711_I2C3_SCL")
                    .Prompt("I2C3 SCL pin")
                    .Default(5)
                    .Help("Selects the GPIO pin to use for I2C3 SCL.");
            }

            Bcm2711I2c4 = this.Config<bool>("BCM2711_I2C4")
                .Prompt("I2C4")
                .Default(false)
                .Help("Enable the I2C4 interface.\nSee board selection menu to configure the pins used by I2C4.");

            if (Bcm2711I2c4.Value)
            {
                Bcm2711I2c4Sda = this.Config<int>("BCM2711_I2C4_SDA")
                    .Prompt("I2C4 SDA pin")
                    .Default(8)
                    .Help("Selects the GPIO pin to use for I2C4 SDA.");

                Bcm2711I2c4Scl = this.Config<int>("BCM2711_I2C4_SCL")
                    .Prompt("I2C4 SCL pin")
                    .Default(9)
                    .Help("Selects the GPIO pin to use for I2C4 SCL.");
            }

            Bcm2711I2c5 = this.Config<bool>("BCM2711_I2C5")
                .Prompt("I2C5")
                .Default(false)
                .Help("Enable the I2C5 interface.\nSee board selection menu to configure the pins used by I2C5.");

            if (Bcm2711I2c5.Value)
            {
                Bcm2711I2c5Sda = this.Config<int>("BCM2711_I2C5_SDA")
                    .Prompt("I2C5 SDA pin")
                    .Default(12)
                    .Help("Selects the GPIO pin to use for I2C5 SDA.");

                Bcm2711I2c5Scl = this.Config<int>("BCM2711_I2C5_SCL")
                    .Prompt("I2C5 SCL pin")
                    .Default(13)
                    .Help("Selects the GPIO pin to use for I2C5 SCL.");
            }

            Bcm2711I2c6 = this.Config<bool>("BCM2711_I2C6")
                .Prompt("I2C6")
                .Default(false)
                .Help("Enable the I2C6 interface.\nSee board selection menu to configure the pins used by I2C6.");

            if (Bcm2711I2c6.Value)
            {
                Bcm2711I2c6Sda = this.Config<int>("BCM2711_I2C6_SDA")
                    .Prompt("I2C6 SDA pin")
                    .Default(22)
                    .Help("Selects the GPIO pin to use for I2C6 SDA.");

                Bcm2711I2c6Scl = this.Config<int>("BCM2711_I2C6_SCL")
                    .Prompt("I2C6 SCL pin")
                    .Default(23)
                    .Help("Selects the GPIO pin to use for I2C6 SCL.");
            }

            Bcm2711I2cDriver = this.Config<bool>("BCM2711_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Support for the I2C character driver at /dev/i2c[N]. Can be used\nfor I2C bus transfers from application code. This driver is intended\nfor testing, not for use in any real driver application.");
            if (Symbols.Bcm2711I2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Bcm2711Spi = this.Config<bool>("BCM2711_SPI")
            .Prompt("SPI support")
            .Help("Support for SPI interfaces.");
        if (Symbols.Bcm2711Spi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Bcm2711Spi.Value)
        {
            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi0 = this.Config<bool>("BCM2711_SPI0")
                    .Prompt("SPI0")
                    .Default(false)
                    .Help("Enable the SPI0 interface.");
            }

            if (Bcm2711Spi0.Value)
            {
                if (Bcm2711Spi0.Value)
                {
                    Bcm2711Spi0Ce0 = this.Config<int>("BCM2711_SPI0_CE0")
                        .Prompt("CE0 GPIO")
                        .Default(8)
                        .Help("The GPIO pin for the chip enable 0 signal (8, 36, 43)");
                }

                if (Bcm2711Spi0.Value)
                {
                    Bcm2711Spi0Ce1 = this.Config<int>("BCM2711_SPI0_CE1")
                        .Prompt("CE1 GPIO")
                        .Default(7)
                        .Help("The GPIO pin for the chip enable 1 signal (7, 35, 44)");
                }

                if (Bcm2711Spi0.Value)
                {
                    Bcm2711Spi0Miso = this.Config<int>("BCM2711_SPI0_MISO")
                        .Prompt("MISO GPIO")
                        .Default(9)
                        .Help("The GPIO pin for the MISO signal (9, 37, 40)");
                }

                if (Bcm2711Spi0.Value)
                {
                    Bcm2711Spi0Mosi = this.Config<int>("BCM2711_SPI0_MOSI")
                        .Prompt("MOSI GPIO")
                        .Default(10)
                        .Help("The GPIO pin for the MOSI signal (10, 38, 41)");
                }

                if (Bcm2711Spi0.Value)
                {
                    Bcm2711Spi0Sclk = this.Config<int>("BCM2711_SPI0_SCLK")
                        .Prompt("SCLK GPIO")
                        .Default(11)
                        .Help("The GPIO pin for the SCLK signal (11, 39, 42)");
                }
            }

            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi1 = this.Config<bool>("BCM2711_SPI1")
                    .Prompt("SPI1")
                    .Default(false)
                    .Help("Enable the SPI1 interface (auxiliary).");
            }

            Bcm2711Spi2 = this.Config<bool>("BCM2711_SPI2")
                .Prompt("SPI2")
                .Default(false)
                .Help("Enable the SPI2 interface (auxiliary).");

            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi3 = this.Config<bool>("BCM2711_SPI3")
                    .Prompt("SPI3")
                    .Default(false)
                    .Help("Enable the SPI3 interface.");
            }

            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi4 = this.Config<bool>("BCM2711_SPI4")
                    .Prompt("SPI4")
                    .Default(false)
                    .Help("Enable the SPI4 interface.");
            }

            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi5 = this.Config<bool>("BCM2711_SPI5")
                    .Prompt("SPI5")
                    .Default(false)
                    .Help("Enable the SPI5 interface.");
            }

            if (Bcm2711Spi.Value)
            {
                Bcm2711Spi6 = this.Config<bool>("BCM2711_SPI6")
                    .Prompt("SPI6")
                    .Default(false)
                    .Help("Enable the SPI6 interface.");
            }
        }

        if (Symbols.Experimental.Value)
        {
            Bcm2711Emmc = this.Config<bool>("BCM2711_EMMC")
                .Prompt("EMMC support")
                .Default(false)
                .Help("Enables support for EMMC interfaces.");
            if (Symbols.Bcm2711Emmc.Value)
            {
                Symbols.Mmcsd.Value = true;
                Symbols.MmcsdSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
            }
        }

        if (Bcm2711Emmc.Value)
        {
            if (Bcm2711Emmc.Value)
            {
                Bcm2711Emmc1 = this.Config<bool>("BCM2711_EMMC1")
                    .Prompt("EMMC1 interface support")
                    .Default(false)
                    .Help("Enables support for the EMMC1 interface.");
            }

            if (Bcm2711Emmc1.Value)
            {
                Bcm2711Emmc1Xferspeed = this.Config<int>("BCM2711_EMMC1_XFERSPEED")
                    .Prompt("EMMC1 transfer speed (Hz)")
                    .Range(static () => RuleValue.From("25000000"), static () => RuleValue.From("208000000"))
                    .Default(25000000)
                    .Help("The transfer speed in Hz to use for EMMC1 transfers.");
            }

            if (Bcm2711Emmc.Value)
            {
                Bcm2711Emmc2 = this.Config<bool>("BCM2711_EMMC2")
                    .Prompt("EMMC2 interface support")
                    .Default(false)
                    .Help("Enables support for the EMMC2 interface.");
            }

            if (Bcm2711Emmc2.Value)
            {
                Bcm2711Emmc2Xferspeed = this.Config<int>("BCM2711_EMMC2_XFERSPEED")
                    .Prompt("EMMC2 transfer speed (Hz)")
                    .Range(static () => RuleValue.From("25000000"), static () => RuleValue.From("208000000"))
                    .Default(25000000)
                    .Help("The transfer speed in Hz to use for EMMC2 transfers.");
            }
        }

        if (Symbols.VideoFb.Value)
        {
            Bcm2711Framebuffer = this.Config<bool>("BCM2711_FRAMEBUFFER")
                .Prompt("Frame buffer graphics support")
                .Default(false)
                .Help("Support for the VideoCore frame buffer interface.");
        }

        Bcm2711FbWidth = this.Config<int>("BCM2711_FB_WIDTH")
            .Prompt("Default x resolution (width)")
            .Default(1920)
            .Help("The x resolution (width) of the frame buffer.");

        Bcm2711FbHeight = this.Config<int>("BCM2711_FB_HEIGHT")
            .Prompt("Default y resolution (height)")
            .Default(1080)
            .Help("The y resolution (height) of the frame buffer.");

        if (Symbols.VideoFb.Value)
        {
            Bcm2711FbForceResolution = this.Config<bool>("BCM2711_FB_FORCE_RESOLUTION")
                .Prompt("Force resolution")
                .Default(false)
                .Help("Force the frame buffer allocation to use the default resolution instead\nof querying the physical display and using that.");
        }
    }
}
