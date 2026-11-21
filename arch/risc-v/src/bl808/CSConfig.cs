using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Bl808;

internal sealed class Bl808Menu : Menu
{
    public Bl808PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Bl808Menu()
    {
        this.Comment("BL808 Configuration Options");

        PeripheralSupport = this.Add(new Bl808PeripheralSupportMenu());
    }
}

internal sealed class Bl808PeripheralSupportMenu : Menu
{
    public Config<bool> Bl808Gpadc { get; private set; } = null!;
    public Bl808GpadcOptionsMenu GpadcOptions { get; private set; } = null!;
    public Config<bool> Bl808I2c0 { get; private set; } = null!;
    public Config<int> Bl808I2c0Scl { get; private set; } = null!;
    public Config<int> Bl808I2c0Sda { get; private set; } = null!;
    public Config<bool> Bl808I2c1 { get; private set; } = null!;
    public Config<int> Bl808I2c1Scl { get; private set; } = null!;
    public Config<int> Bl808I2c1Sda { get; private set; } = null!;
    public Config<bool> Bl808I2c2 { get; private set; } = null!;
    public Config<int> Bl808I2c2Scl { get; private set; } = null!;
    public Config<int> Bl808I2c2Sda { get; private set; } = null!;
    public Config<bool> Bl808I2c3 { get; private set; } = null!;
    public Config<int> Bl808I2c3Scl { get; private set; } = null!;
    public Config<int> Bl808I2c3Sda { get; private set; } = null!;
    public Config<bool> Bl808Uart0 { get; private set; } = null!;
    public Config<bool> Bl808Uart1 { get; private set; } = null!;
    public Config<bool> Bl808Uart2 { get; private set; } = null!;
    public Config<bool> Bl808Uart3 { get; private set; } = null!;
    public Config<bool> Bl808Spi0 { get; private set; } = null!;
    public Config<bool> Bl808Spi0DegEnable { get; private set; } = null!;
    public Config<bool> Bl808Spi0ContEnable { get; private set; } = null!;
    public Config<bool> Bl808Spi0ByteInv { get; private set; } = null!;
    public Config<bool> Bl808Spi0BitInv { get; private set; } = null!;
    public Config<int> Bl808Spi0Miso { get; private set; } = null!;
    public Config<int> Bl808Spi0Mosi { get; private set; } = null!;
    public Config<int> Bl808Spi0Sclk { get; private set; } = null!;
    public Config<int> Bl808Spi0Ss { get; private set; } = null!;
    public Config<bool> Bl808Spi1 { get; private set; } = null!;
    public Config<bool> Bl808Spi1DegEnable { get; private set; } = null!;
    public Config<bool> Bl808Spi1ContEnable { get; private set; } = null!;
    public Config<bool> Bl808Spi1ByteInv { get; private set; } = null!;
    public Config<bool> Bl808Spi1BitInv { get; private set; } = null!;
    public Config<int> Bl808Spi1Miso { get; private set; } = null!;
    public Config<int> Bl808Spi1Mosi { get; private set; } = null!;
    public Config<int> Bl808Spi1Sclk { get; private set; } = null!;
    public Config<int> Bl808Spi1Ss { get; private set; } = null!;
    public Config<bool> Bl808Timers { get; private set; } = null!;
    public Config<bool> Bl808Wdt { get; private set; } = null!;

    internal Bl808PeripheralSupportMenu() : base("BL808 Peripheral Support")
    {
        Bl808Gpadc = this.Config<bool>("BL808_GPADC")
            .Prompt("GPADC")
            .Default(false);

        if (Bl808Gpadc.Value)
        {
            GpadcOptions = this.Add(new Bl808GpadcOptionsMenu());
        }

        Bl808I2c0 = this.Config<bool>("BL808_I2C0", isMenu: true)
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.Bl808I2c0.Value)
        {
            Symbols.I2c.Value = true;
            Symbols.I2cDriver.Value = true;
            Symbols.ArchHaveI2creset.Value = true;
        }

        if (Bl808I2c0.Value)
        {
            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808I2c0Scl = this.Config<int>("BL808_I2C0_SCL")
                .Prompt("SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808I2c0Sda = this.Config<int>("BL808_I2C0_SDA")
                .Prompt("SDA Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808I2c1 = this.Config<bool>("BL808_I2C1", isMenu: true)
            .Prompt("I2C 1")
            .Default(false);
        if (Symbols.Bl808I2c1.Value)
        {
            Symbols.I2c.Value = true;
            Symbols.I2cDriver.Value = true;
            Symbols.ArchHaveI2creset.Value = true;
        }

        if (Bl808I2c1.Value)
        {
            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808I2c1Scl = this.Config<int>("BL808_I2C1_SCL")
                .Prompt("SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808I2c1Sda = this.Config<int>("BL808_I2C1_SDA")
                .Prompt("SDA Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808I2c2 = this.Config<bool>("BL808_I2C2", isMenu: true)
            .Prompt("I2C 2")
            .Default(false);
        if (Symbols.Bl808I2c2.Value)
        {
            Symbols.I2c.Value = true;
            Symbols.I2cDriver.Value = true;
            Symbols.ArchHaveI2creset.Value = true;
        }

        if (Bl808I2c2.Value)
        {
            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808I2c2Scl = this.Config<int>("BL808_I2C2_SCL")
                .Prompt("SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808I2c2Sda = this.Config<int>("BL808_I2C2_SDA")
                .Prompt("SDA Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808I2c3 = this.Config<bool>("BL808_I2C3", isMenu: true)
            .Prompt("I2C 3")
            .Default(false);
        if (Symbols.Bl808I2c3.Value)
        {
            Symbols.I2c.Value = true;
            Symbols.I2cDriver.Value = true;
            Symbols.ArchHaveI2creset.Value = true;
        }

        if (Bl808I2c3.Value)
        {
            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808I2c3Scl = this.Config<int>("BL808_I2C3_SCL")
                .Prompt("SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808I2c3Sda = this.Config<int>("BL808_I2C3_SDA")
                .Prompt("SDA Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808Uart0 = this.Config<bool>("BL808_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Bl808Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl808Uart1 = this.Config<bool>("BL808_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Bl808Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl808Uart2 = this.Config<bool>("BL808_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.Bl808Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl808Uart3 = this.Config<bool>("BL808_UART3")
            .Prompt("UART 3")
            .Default(false);
        if (Symbols.Bl808Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl808Spi0 = this.Config<bool>("BL808_SPI0", isMenu: true)
            .Prompt("SPI 0")
            .Default(false);
        if (Symbols.Bl808Spi0.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Bl808Spi0.Value)
        {
            Bl808Spi0DegEnable = this.Config<bool>("BL808_SPI0_DEG_ENABLE")
                .Prompt("Deglitch enable")
                .Default(true);

            Bl808Spi0ContEnable = this.Config<bool>("BL808_SPI0_CONT_ENABLE")
                .Prompt("Continuous transfer mode")
                .Default(true);

            Bl808Spi0ByteInv = this.Config<bool>("BL808_SPI0_BYTE_INV")
                .Prompt("Invert byte transfer order")
                .Default(false);

            Bl808Spi0BitInv = this.Config<bool>("BL808_SPI0_BIT_INV")
                .Prompt("Invert bit transfer order")
                .Default(false);

            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808Spi0Miso = this.Config<int>("BL808_SPI0_MISO")
                .Prompt("MISO Pin")
                .Default(14)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi0Mosi = this.Config<int>("BL808_SPI0_MOSI")
                .Prompt("MOSI Pin")
                .Default(13)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi0Sclk = this.Config<int>("BL808_SPI0_SCLK")
                .Prompt("SCLK Pin")
                .Default(15)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi0Ss = this.Config<int>("BL808_SPI0_SS")
                .Prompt("SS Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808Spi1 = this.Config<bool>("BL808_SPI1", isMenu: true)
            .Prompt("SPI 1")
            .Default(false);
        if (Symbols.Bl808Spi1.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Bl808Spi1.Value)
        {
            Bl808Spi1DegEnable = this.Config<bool>("BL808_SPI1_DEG_ENABLE")
                .Prompt("Deglitch enable")
                .Default(true);

            Bl808Spi1ContEnable = this.Config<bool>("BL808_SPI1_CONT_ENABLE")
                .Prompt("Continuous transfer mode")
                .Default(true);

            Bl808Spi1ByteInv = this.Config<bool>("BL808_SPI1_BYTE_INV")
                .Prompt("Invert byte transfer order")
                .Default(false);

            Bl808Spi1BitInv = this.Config<bool>("BL808_SPI1_BIT_INV")
                .Prompt("Invert bit transfer order")
                .Default(false);

            this.Comment("Refer to datasheet for valid pin assignments");

            Bl808Spi1Miso = this.Config<int>("BL808_SPI1_MISO")
                .Prompt("MISO Pin")
                .Default(14)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi1Mosi = this.Config<int>("BL808_SPI1_MOSI")
                .Prompt("MOSI Pin")
                .Default(13)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi1Sclk = this.Config<int>("BL808_SPI1_SCLK")
                .Prompt("SCLK Pin")
                .Default(15)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));

            Bl808Spi1Ss = this.Config<int>("BL808_SPI1_SS")
                .Prompt("SS Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
        }

        Bl808Timers = this.Config<bool>("BL808_TIMERS")
            .Prompt("Timers")
            .Default(false);
        if (Symbols.Bl808Timers.Value)
        {
            Symbols.Timer.Value = true;
        }

        Bl808Wdt = this.Config<bool>("BL808_WDT")
            .Prompt("Watchdog Timers")
            .Default(false);
        if (Symbols.Bl808Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }
    }
}

internal sealed class Bl808GpadcOptionsMenu : Menu
{
    public enum Bl808GpadcRes { Value12, Value14, Value16 }
    public Choice<Bl808GpadcRes> SelectedBl808GpadcRes { get; private set; } = null!;
    public Config<int> Bl808GpadcNchannels { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd0 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd1 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd2 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd3 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd4 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd5 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd6 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd7 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd8 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd9 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd10 { get; private set; } = null!;
    public Config<int> Bl808GpadcScanOrd11 { get; private set; } = null!;

    internal Bl808GpadcOptionsMenu() : base("BL808 GPADC Options")
    {
        if (Symbols.Bl808Gpadc.Value)
        {
            SelectedBl808GpadcRes = this.Choice<Bl808GpadcRes>("BL808_GPADC_RES", choice =>
            {
                choice.Prompt("GPADC Resolution");
                choice.Default(Bl808GpadcRes.Value12);

                choice.Option(Bl808GpadcRes.Value12, "BL808_GPADC_RES_12", "12 bits");

                choice.Option(Bl808GpadcRes.Value14, "BL808_GPADC_RES_14", "14 bits");

                choice.Option(Bl808GpadcRes.Value16, "BL808_GPADC_RES_16", "16 bits");
            });
        }

        Bl808GpadcNchannels = this.Config<int>("BL808_GPADC_NCHANNELS")
            .Prompt("Number of channels")
            .Default(12)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("12"));

        this.Comment("Channel scanning order - set the channel number for each scanning position");

        this.Comment("Only positions smaller than the number of channels will be used.");

        this.Comment("Channel codes:");

        this.Comment("0-11: External channels");

        this.Comment("12 or 13: DAC output A or B");

        this.Comment("16: VREF");

        this.Comment("18: VBAT/2");

        this.Comment("23: GND");

        Bl808GpadcScanOrd0 = this.Config<int>("BL808_GPADC_SCAN_ORD0")
            .Prompt("Position 0")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd1 = this.Config<int>("BL808_GPADC_SCAN_ORD1")
            .Prompt("Position 1")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd2 = this.Config<int>("BL808_GPADC_SCAN_ORD2")
            .Prompt("Position 2")
            .Default(2)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd3 = this.Config<int>("BL808_GPADC_SCAN_ORD3")
            .Prompt("Position 3")
            .Default(3)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd4 = this.Config<int>("BL808_GPADC_SCAN_ORD4")
            .Prompt("Position 4")
            .Default(4)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd5 = this.Config<int>("BL808_GPADC_SCAN_ORD5")
            .Prompt("Position 5")
            .Default(5)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd6 = this.Config<int>("BL808_GPADC_SCAN_ORD6")
            .Prompt("Position 6")
            .Default(6)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd7 = this.Config<int>("BL808_GPADC_SCAN_ORD7")
            .Prompt("Position 7")
            .Default(7)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd8 = this.Config<int>("BL808_GPADC_SCAN_ORD8")
            .Prompt("Position 8")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd9 = this.Config<int>("BL808_GPADC_SCAN_ORD9")
            .Prompt("Position 9")
            .Default(9)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd10 = this.Config<int>("BL808_GPADC_SCAN_ORD10")
            .Prompt("Position 10")
            .Default(10)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));

        Bl808GpadcScanOrd11 = this.Config<int>("BL808_GPADC_SCAN_ORD11")
            .Prompt("Position 11")
            .Default(11)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("23"));
    }
}
