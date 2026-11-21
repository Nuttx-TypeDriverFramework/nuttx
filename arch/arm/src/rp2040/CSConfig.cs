using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Rp2040;

internal sealed class Rp2040Menu : Menu
{
    public enum SourceClock { Ref, Sys, Usb, Adc, Rtc }
    public enum SourceClock2 { Ref, Sys, Usb, Adc, Rtc }
    public enum SourceClock3 { Ref, Sys, Usb, Adc, Rtc }
    public enum SourceClock4 { Ref, Sys, Usb, Adc, Rtc }
    public Config<bool> Rp2040Dmac { get; private set; } = null!;
    public Config<bool> Rp2040Uart0 { get; private set; } = null!;
    public Config<int> Rp2040Uart0Baud { get; private set; } = null!;
    public Config<int> Rp2040Uart0Parity { get; private set; } = null!;
    public Config<int> Rp2040Uart0Bits { get; private set; } = null!;
    public Config<int> Rp2040Uart02stop { get; private set; } = null!;
    public Config<bool> Rp2040Uart1 { get; private set; } = null!;
    public Config<int> Rp2040Uart1Baud { get; private set; } = null!;
    public Config<int> Rp2040Uart1Parity { get; private set; } = null!;
    public Config<int> Rp2040Uart1Bits { get; private set; } = null!;
    public Config<int> Rp2040Uart12stop { get; private set; } = null!;
    public Config<bool> Rp2040Spi { get; private set; } = null!;
    public Config<bool> Rp2040Spi0 { get; private set; } = null!;
    public Config<bool> Rp2040Spi1 { get; private set; } = null!;
    public Config<bool> Rp2040SpiDma { get; private set; } = null!;
    public Config<int> Rp2040SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Rp2040SpiDriver { get; private set; } = null!;
    public Config<bool> Rp2040I2c { get; private set; } = null!;
    public Config<bool> Rp2040I2c0 { get; private set; } = null!;
    public Config<bool> Rp2040I2c1 { get; private set; } = null!;
    public Config<bool> Rp2040I2cDriver { get; private set; } = null!;
    public Config<bool> Rp2040I2cSlave { get; private set; } = null!;
    public Config<bool> Rp2040I2c0Slave { get; private set; } = null!;
    public Config<int> Rp2040I2c0SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp2040I2c0Slave10bit { get; private set; } = null!;
    public Config<bool> Rp2040I2c1Slave { get; private set; } = null!;
    public Config<int> Rp2040I2c1SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp2040I2c1Slave10bit { get; private set; } = null!;
    public Config<bool> Rp2040Pwm { get; private set; } = null!;
    public Config<bool> Rp2040PwmMultichan { get; private set; } = null!;
    public Config<int> Rp2040PwmNchannels { get; private set; } = null!;
    public Config<bool> Rp2040Pwm0 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm0aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm0bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm0PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm1 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm1aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm1bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm1PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm2 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm2aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm2bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm2PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm3 { get; private set; } = null!;
    public Config<int> Rp2040Pwm3aGpio { get; private set; } = null!;
    public Config<bool> Rp2040Pwm3aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm3bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm3PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm4 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm4aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm4bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm4PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm5 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm5aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm5bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm5PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm6 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm6aInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm6bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm6PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040Pwm7 { get; private set; } = null!;
    public Config<bool> Rp2040Pwm7aInvert { get; private set; } = null!;
    public Config<int> Rp2040Pwm7bGpio { get; private set; } = null!;
    public Config<bool> Rp2040Pwm7bInvert { get; private set; } = null!;
    public Config<bool> Rp2040Pwm7PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp2040I2s { get; private set; } = null!;
    public Config<int> Rp2040I2sMaxinflight { get; private set; } = null!;
    public Config<int> Rp2040I2sDatalen { get; private set; } = null!;
    public Config<int> Rp2040I2sPio { get; private set; } = null!;
    public Config<int> Rp2040I2sPioSm { get; private set; } = null!;
    public Config<bool> Rp2040Spisd { get; private set; } = null!;
    public Config<int> Rp2040SpisdSlotNo { get; private set; } = null!;
    public Config<int> Rp2040SpisdSpiCh { get; private set; } = null!;
    public Config<bool> Rp2040Adc { get; private set; } = null!;
    public Config<bool> Rp2040AdcChannel0 { get; private set; } = null!;
    public Config<bool> Rp2040AdcChannel1 { get; private set; } = null!;
    public Config<bool> Rp2040AdcChannel2 { get; private set; } = null!;
    public Config<bool> Rp2040AdcChannel3 { get; private set; } = null!;
    public Config<bool> Rp2040AdcTemperature { get; private set; } = null!;
    public Config<bool> Rp2040ClkGpoutEnable { get; private set; } = null!;
    public Config<bool> Rp2040ClkGpout0 { get; private set; } = null!;
    public Choice<SourceClock> SelectedSourceClock { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout0Divint { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout0Divfrac { get; private set; } = null!;
    public Config<bool> Rp2040ClkGpout1 { get; private set; } = null!;
    public Choice<SourceClock2> SelectedSourceClock2 { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout1Divint { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout1Divfrac { get; private set; } = null!;
    public Config<bool> Rp2040ClkGpout2 { get; private set; } = null!;
    public Choice<SourceClock3> SelectedSourceClock3 { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout2Divint { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout2Divfrac { get; private set; } = null!;
    public Config<bool> Rp2040ClkGpout3 { get; private set; } = null!;
    public Choice<SourceClock4> SelectedSourceClock4 { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout3Divint { get; private set; } = null!;
    public Config<int> Rp2040ClkGpout3Divfrac { get; private set; } = null!;
    public Config<bool> Rp2040BoardHasWs2812 { get; private set; } = null!;
    public Config<bool> Rp2040FlashFileSystem { get; private set; } = null!;
    public Config<string> Rp2040FlashMountPoint { get; private set; } = null!;

    internal Rp2040Menu()
    {
        this.Comment("RP2040 Configuration Options");

        Rp2040Dmac = this.Config<bool>("RP2040_DMAC")
            .Prompt("DMAC support")
            .Default(true);
        if (Symbols.Rp2040Dmac.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Rp2040Uart0 = this.Config<bool>("RP2040_UART0")
            .Prompt("UART0")
            .Default(true)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART0");
        if (Symbols.Rp2040Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp2040Uart0.Value)
        {
            Rp2040Uart0Baud = this.Config<int>("RP2040_UART0_BAUD")
                .Prompt("RP2040 UART0 BAUD")
                .Default(115200)
                .Help("RP2040 UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp2040Uart0Parity = this.Config<int>("RP2040_UART0_PARITY")
                .Prompt("RP2040 UART0 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP2040 UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp2040Uart0Bits = this.Config<int>("RP2040_UART0_BITS")
                .Prompt("RP2040 UART0 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP2040 UART0 number of bits.  Default: 8");

            Rp2040Uart02stop = this.Config<int>("RP2040_UART0_2STOP")
                .Prompt("RP2040 UART0 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp2040Uart1 = this.Config<bool>("RP2040_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART1");
        if (Symbols.Rp2040Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp2040Uart1.Value)
        {
            Rp2040Uart1Baud = this.Config<int>("RP2040_UART1_BAUD")
                .Prompt("RP2040 UART1 BAUD")
                .Default(115200)
                .Help("RP2040 UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp2040Uart1Parity = this.Config<int>("RP2040_UART1_PARITY")
                .Prompt("RP2040 UART1 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP2040 UART1 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp2040Uart1Bits = this.Config<int>("RP2040_UART1_BITS")
                .Prompt("RP2040 UART1 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP2040 UART1 number of bits.  Default: 8");

            Rp2040Uart12stop = this.Config<int>("RP2040_UART1_2STOP")
                .Prompt("RP2040 UART1 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp2040Spi = this.Config<bool>("RP2040_SPI")
            .Prompt("SPI Master Mode Support");
        if (Symbols.Rp2040Spi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Rp2040Spi.Value)
        {
            Rp2040Spi0 = this.Config<bool>("RP2040_SPI0")
                .Prompt("SPI0")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI0");

            Rp2040Spi1 = this.Config<bool>("RP2040_SPI1")
                .Prompt("SPI1")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI1");

            if (Rp2040Dmac.Value)
            {
                Rp2040SpiDma = this.Config<bool>("RP2040_SPI_DMA")
                    .Prompt("SPI DMA")
                    .Default(true)
                    .Help("Use DMA to improve SPI transfer performance.");
            }

            if (Rp2040SpiDma.Value)
            {
                Rp2040SpiDmathreshold = this.Config<int>("RP2040_SPI_DMATHRESHOLD")
                    .Prompt("SPI DMA threshold")
                    .Default(4)
                    .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by RP2040_SPI_DMATHRESHOLD.");
            }

            Rp2040SpiDriver = this.Config<bool>("RP2040_SPI_DRIVER")
                .Prompt("SPI character driver")
                .Default(true)
                .Help("Build in support for a character driver at /dev/spi[N] that may be\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.");
            if (Symbols.Rp2040SpiDriver.Value)
            {
                Symbols.SpiDriver.Value = true;
            }
        }

        Rp2040I2c = this.Config<bool>("RP2040_I2C")
            .Prompt("I2C Master")
            .Help("Build in support for I2C master mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp2040I2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Rp2040I2c.Value)
        {
            Rp2040I2c0 = this.Config<bool>("RP2040_I2C0")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            Rp2040I2c1 = this.Config<bool>("RP2040_I2C1")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            Rp2040I2cDriver = this.Config<bool>("RP2040_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");
            if (Symbols.Rp2040I2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Rp2040I2cSlave = this.Config<bool>("RP2040_I2C_SLAVE")
            .Prompt("I2C Slave")
            .Help("Build in support for I2C slave mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp2040I2cSlave.Value)
        {
            Symbols.I2cSlave.Value = true;
        }

        if (Rp2040I2cSlave.Value)
        {
            Rp2040I2c0Slave = this.Config<bool>("RP2040_I2C0_SLAVE")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040I2c0Slave.Value)
            {
                Rp2040I2c0SlaveAddress = this.Config<int>("RP2040_I2C0_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp2040I2c0Slave10bit = this.Config<bool>("RP2040_I2C0_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }

            Rp2040I2c1Slave = this.Config<bool>("RP2040_I2C1_SLAVE")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            if (Rp2040I2c1Slave.Value)
            {
                Rp2040I2c1SlaveAddress = this.Config<int>("RP2040_I2C1_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp2040I2c1Slave10bit = this.Config<bool>("RP2040_I2C1_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }
        }

        Rp2040Pwm = this.Config<bool>("RP2040_PWM")
            .Prompt("PWM")
            .Help("After enabling PWM support here, configure the GPIO pins to use\nunder the Board Selection menu.");
        if (Symbols.Rp2040Pwm.Value)
        {
            Symbols.Pwm.Value = true;
        }

        if (Rp2040Pwm.Value)
        {
            Rp2040PwmMultichan = this.Config<bool>("RP2040_PWM_MULTICHAN")
                .Prompt("Support RP2040 Multi-Channel PWM")
                .Default(true)
                .Help("If support for multi-channel PWM is disabled, the generated code\nwill only support the A channel of the PWM slices.");

            if (Rp2040PwmMultichan.Value)
            {
                Rp2040PwmNchannels = this.Config<int>("RP2040_PWM_NCHANNELS")
                    .Prompt("Number of channels")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the number of channels is set to 1, the generated code will\nonly support the A channel of the PWM slices.  This is functionally\nidentical to disabling multi-channel PWM support.");
            }

            Rp2040Pwm0 = this.Config<bool>("RP2040_PWM0")
                .Prompt("PWM0")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm0.Value)
            {
                Rp2040Pwm0aInvert = this.Config<bool>("RP2040_PWM0A_INVERT")
                    .Prompt("PWM0 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm0bInvert = this.Config<bool>("RP2040_PWM0B_INVERT")
                        .Prompt("PWM0 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm0PhaseCorrect = this.Config<bool>("RP2040_PWM0_PHASE_CORRECT")
                    .Prompt("PWM0 phase correct")
                    .Default(false);
            }

            Rp2040Pwm1 = this.Config<bool>("RP2040_PWM1")
                .Prompt("PWM1")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm1.Value)
            {
                Rp2040Pwm1aInvert = this.Config<bool>("RP2040_PWM1A_INVERT")
                    .Prompt("PWM1 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm1bInvert = this.Config<bool>("RP2040_PWM1B_INVERT")
                        .Prompt("PWM1 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm1PhaseCorrect = this.Config<bool>("RP2040_PWM1_PHASE_CORRECT")
                    .Prompt("PWM1 phase correct")
                    .Default(false);
            }

            Rp2040Pwm2 = this.Config<bool>("RP2040_PWM2")
                .Prompt("PWM2")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm2.Value)
            {
                Rp2040Pwm2aInvert = this.Config<bool>("RP2040_PWM2A_INVERT")
                    .Prompt("PWM2 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm2bInvert = this.Config<bool>("RP2040_PWM2B_INVERT")
                        .Prompt("PWM2 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm2PhaseCorrect = this.Config<bool>("RP2040_PWM2_PHASE_CORRECT")
                    .Prompt("PWM2 phase correct")
                    .Default(false);
            }

            Rp2040Pwm3 = this.Config<bool>("RP2040_PWM3")
                .Prompt("PWM3")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm3.Value)
            {
                Rp2040Pwm3aGpio = this.Config<int>("RP2040_PWM3A_GPIO", typeSpecified: false);

                Rp2040Pwm3aInvert = this.Config<bool>("RP2040_PWM3A_INVERT")
                    .Prompt("PWM3 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm3bInvert = this.Config<bool>("RP2040_PWM3B_INVERT")
                        .Prompt("PWM3 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm3PhaseCorrect = this.Config<bool>("RP2040_PWM3_PHASE_CORRECT")
                    .Prompt("PWM3 phase correct")
                    .Default(false);
            }

            Rp2040Pwm4 = this.Config<bool>("RP2040_PWM4")
                .Prompt("PWM4")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm4.Value)
            {
                Rp2040Pwm4aInvert = this.Config<bool>("RP2040_PWM4A_INVERT")
                    .Prompt("PWM4 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm4bInvert = this.Config<bool>("RP2040_PWM4B_INVERT")
                        .Prompt("PWM4 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm4PhaseCorrect = this.Config<bool>("RP2040_PWM4_PHASE_CORRECT")
                    .Prompt("PWM4 phase correct")
                    .Default(false);
            }

            Rp2040Pwm5 = this.Config<bool>("RP2040_PWM5")
                .Prompt("PWM5")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm5.Value)
            {
                Rp2040Pwm5aInvert = this.Config<bool>("RP2040_PWM5A_INVERT")
                    .Prompt("PWM5 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm5bInvert = this.Config<bool>("RP2040_PWM5B_INVERT")
                        .Prompt("PWM5 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm5PhaseCorrect = this.Config<bool>("RP2040_PWM5_PHASE_CORRECT")
                    .Prompt("PWM5 phase correct")
                    .Default(false);
            }

            Rp2040Pwm6 = this.Config<bool>("RP2040_PWM6")
                .Prompt("PWM6")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm6.Value)
            {
                Rp2040Pwm6aInvert = this.Config<bool>("RP2040_PWM6A_INVERT")
                    .Prompt("PWM6 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm6bInvert = this.Config<bool>("RP2040_PWM6B_INVERT")
                        .Prompt("PWM6 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm6PhaseCorrect = this.Config<bool>("RP2040_PWM6_PHASE_CORRECT")
                    .Prompt("PWM6 phase correct")
                    .Default(false);
            }

            Rp2040Pwm7 = this.Config<bool>("RP2040_PWM7")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp2040Pwm7.Value)
            {
                Rp2040Pwm7aInvert = this.Config<bool>("RP2040_PWM7A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp2040PwmMultichan.Value) & Symbols.Rp2040PwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp2040Pwm7bGpio = this.Config<int>("RP2040_PWM7B_GPIO", typeSpecified: false);

                    Rp2040Pwm7bInvert = this.Config<bool>("RP2040_PWM7B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp2040Pwm7PhaseCorrect = this.Config<bool>("RP2040_PWM7_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }
        }

        Rp2040I2s = this.Config<bool>("RP2040_I2S")
            .Prompt("I2S")
            .Help("See the Board Selection menu to configure the pins used by I2S.");
        if (Symbols.Rp2040I2s.Value)
        {
            Symbols.I2s.Value = true;
        }

        if (Rp2040I2s.Value)
        {
            Rp2040I2sMaxinflight = this.Config<int>("RP2040_I2S_MAXINFLIGHT")
                .Prompt("I2S queue size")
                .Default(16)
                .Help("This is the total number of transfers that can be enqueue before\nthe caller is required to wait.  This setting determines the number\ncertain queue data structures that will be pre-allocated.");

            Rp2040I2sDatalen = this.Config<int>("RP2040_I2S_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Rp2040I2sPio = this.Config<int>("RP2040_I2S_PIO")
                .Prompt("RP2040 PIO number used for I2S (0-1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            Rp2040I2sPioSm = this.Config<int>("RP2040_I2S_PIO_SM")
                .Prompt("RP2040 PIO state machine number used for I2S (0-3)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
        }

        Rp2040Spisd = this.Config<bool>("RP2040_SPISD")
            .Prompt("SPI SD Card")
            .Default(false);
        if (Symbols.Rp2040Spisd.Value)
        {
            Symbols.MmcsdSpi.Value = true;
        }

        if (Rp2040Spisd.Value)
        {
            Rp2040SpisdSlotNo = this.Config<int>("RP2040_SPISD_SLOT_NO")
                .Prompt("SPI SD Card Slot Number")
                .Default(0)
                .Help("Select spi sd card slot number.");

            Rp2040SpisdSpiCh = this.Config<int>("RP2040_SPISD_SPI_CH")
                .Prompt("SPI channel number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select spi channel number to use spi sd card.");
        }

        Rp2040Adc = this.Config<bool>("RP2040_ADC")
            .Prompt("Enable ADC Support")
            .Default(false)
            .Help("If y, the RP2040 ADC code will be built.\nIf the ADC device driver is not built, basic functions\nto programmatically access the ADC ports will be added.");

        if (Rp2040Adc.Value)
        {
            if (Symbols.Adc.Value)
            {
                Rp2040AdcChannel0 = this.Config<bool>("RP2040_ADC_CHANNEL0")
                    .Prompt("Read ADC channel 0")
                    .Default(false)
                    .Help("If y, then ADC0 will be read.");

                Rp2040AdcChannel1 = this.Config<bool>("RP2040_ADC_CHANNEL1")
                    .Prompt("Read ADC channel 1")
                    .Default(false)
                    .Help("If y, then ADC1 will be read.");

                Rp2040AdcChannel2 = this.Config<bool>("RP2040_ADC_CHANNEL2")
                    .Prompt("Read ADC channel 2")
                    .Default(false)
                    .Help("If y, then ADC2 will be read.");

                Rp2040AdcChannel3 = this.Config<bool>("RP2040_ADC_CHANNEL3")
                    .Prompt("Read ADC channel 3")
                    .Default(false)
                    .Help("If y, then ADC3 will be read.");

                Rp2040AdcTemperature = this.Config<bool>("RP2040_ADC_TEMPERATURE")
                    .Prompt("Read ADC chip temperature channel")
                    .Default(false)
                    .Help("If y, then the ADC chip temperature\nwill be read.");
            }
        }

        Rp2040ClkGpoutEnable = this.Config<bool>("RP2040_CLK_GPOUT_ENABLE", isMenu: true)
            .Prompt("Enable Clock Outputs")
            .Default(false);

        if (Rp2040ClkGpoutEnable.Value)
        {
            Rp2040ClkGpout0 = this.Config<bool>("RP2040_CLK_GPOUT0")
                .Prompt("CLK_GPOUT0 Clock Output (pin 21)")
                .Default(false)
                .Help("Enable CLK_GPOUT0");

            if (Rp2040ClkGpout0.Value)
            {
                SelectedSourceClock = this.Choice<SourceClock>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock.Ref, "RP2040_CLK_GPOUT0_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock.Sys, "RP2040_CLK_GPOUT0_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock.Usb, "RP2040_CLK_GPOUT0_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock.Adc, "RP2040_CLK_GPOUT0_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock.Rtc, "RP2040_CLK_GPOUT0_SRC_RTC", "RTC (46875 Hz)")
                        .Help("RTC reference clock. The RTC divides this clock to generate a 1 second reference.");
                });

                Rp2040ClkGpout0Divint = this.Config<int>("RP2040_CLK_GPOUT0_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp2040ClkGpout0Divfrac = this.Config<int>("RP2040_CLK_GPOUT0_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp2040ClkGpout1 = this.Config<bool>("RP2040_CLK_GPOUT1")
                .Prompt("CLK_GPOUT1 Clock Output (pin 23)")
                .Default(false)
                .Help("Enable CLK_GPOUT1");

            if (Rp2040ClkGpout1.Value)
            {
                SelectedSourceClock2 = this.Choice<SourceClock2>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock2.Ref, "RP2040_CLK_GPOUT1_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock2.Sys, "RP2040_CLK_GPOUT1_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock2.Usb, "RP2040_CLK_GPOUT1_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock2.Adc, "RP2040_CLK_GPOUT1_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock2.Rtc, "RP2040_CLK_GPOUT1_SRC_RTC", "RTC (46875 Hz)")
                        .Help("RTC reference clock. The RTC divides this clock to generate a 1 second reference.");
                });

                Rp2040ClkGpout1Divint = this.Config<int>("RP2040_CLK_GPOUT1_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp2040ClkGpout1Divfrac = this.Config<int>("RP2040_CLK_GPOUT1_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp2040ClkGpout2 = this.Config<bool>("RP2040_CLK_GPOUT2")
                .Prompt("CLK_GPOUT2 Clock Output (pin 24)")
                .Default(false)
                .Help("Enable CLK_GPOUT2");

            if (Rp2040ClkGpout2.Value)
            {
                SelectedSourceClock3 = this.Choice<SourceClock3>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock3.Ref, "RP2040_CLK_GPOUT2_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock3.Sys, "RP2040_CLK_GPOUT2_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock3.Usb, "RP2040_CLK_GPOUT2_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock3.Adc, "RP2040_CLK_GPOUT2_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock3.Rtc, "RP2040_CLK_GPOUT2_SRC_RTC", "RTC (46875 Hz)")
                        .Help("RTC reference clock. The RTC divides this clock to generate a 1 second reference.");
                });

                Rp2040ClkGpout2Divint = this.Config<int>("RP2040_CLK_GPOUT2_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp2040ClkGpout2Divfrac = this.Config<int>("RP2040_CLK_GPOUT2_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp2040ClkGpout3 = this.Config<bool>("RP2040_CLK_GPOUT3")
                .Prompt("CLK_GPOUT3 Clock Output (pin 25)")
                .Default(false)
                .Help("Enable CLK_GPOUT3");

            if (Rp2040ClkGpout3.Value)
            {
                SelectedSourceClock4 = this.Choice<SourceClock4>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock4.Ref, "RP2040_CLK_GPOUT3_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock4.Sys, "RP2040_CLK_GPOUT3_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock4.Usb, "RP2040_CLK_GPOUT3_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock4.Adc, "RP2040_CLK_GPOUT3_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock4.Rtc, "RP2040_CLK_GPOUT3_SRC_RTC", "RTC (46875 Hz)")
                        .Help("RTC reference clock. The RTC divides this clock to generate a 1 second reference.");
                });

                Rp2040ClkGpout3Divint = this.Config<int>("RP2040_CLK_GPOUT3_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp2040ClkGpout3Divfrac = this.Config<int>("RP2040_CLK_GPOUT3_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }
        }

        if (Symbols.Ws2812.Value)
        {
            Rp2040BoardHasWs2812 = this.Config<bool>("RP2040_BOARD_HAS_WS2812")
                .Prompt("Has ws2812 pixels")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used\nby ws2812.");
            if (Symbols.Rp2040BoardHasWs2812.Value)
            {
                Symbols.Ws2812NonSpiDriver.Value = true;
            }
        }

        Rp2040FlashFileSystem = this.Config<bool>("RP2040_FLASH_FILE_SYSTEM")
            .Prompt("Configure a read/write filesystem on unused flash memory")
            .Default(false)
            .Help("See the Board Selection menu to configure the size of the\nflash chip for a particular board.");
        if (Symbols.Rp2040FlashFileSystem.Value)
        {
            Symbols.Mtd.Value = true;
            Symbols.MtdSmart.Value = true;
            Symbols.FsSmartfs.Value = true;
        }

        if (Rp2040FlashFileSystem.Value)
        {
            Rp2040FlashMountPoint = this.Config<string>("RP2040_FLASH_MOUNT_POINT")
                .Prompt("mount point for flash file system")
                .Default("/flash")
                .Help("This is the mount point where the flash file system will\nbe mounted.  Leave this string empty to prevent automatic\nmounting of the filesystem.");
        }
    }
}
