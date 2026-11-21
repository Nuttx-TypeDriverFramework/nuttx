using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Rp23xx;

internal sealed class Rp23xxMenu : Menu
{
    public enum SourceClock { Ref, Sys, Usb, Adc, Peri, Hstx }
    public enum SourceClock2 { Ref, Sys, Usb, Adc, Peri, Hstx }
    public enum SourceClock3 { Ref, Sys, Usb, Adc, Peri, Hstx }
    public enum SourceClock4 { Ref, Sys, Usb, Adc, Peri, Hstx }
    public Config<bool> Rp23xxRp2350b { get; private set; } = null!;
    public Config<bool> Rp23xxDmac { get; private set; } = null!;
    public Config<bool> Rp23xxSystimerSystick { get; private set; } = null!;
    public Config<bool> Rp23xxUart0 { get; private set; } = null!;
    public Config<int> Rp23xxUart0Baud { get; private set; } = null!;
    public Config<int> Rp23xxUart0Parity { get; private set; } = null!;
    public Config<int> Rp23xxUart0Bits { get; private set; } = null!;
    public Config<int> Rp23xxUart02stop { get; private set; } = null!;
    public Config<bool> Rp23xxUart1 { get; private set; } = null!;
    public Config<int> Rp23xxUart1Baud { get; private set; } = null!;
    public Config<int> Rp23xxUart1Parity { get; private set; } = null!;
    public Config<int> Rp23xxUart1Bits { get; private set; } = null!;
    public Config<int> Rp23xxUart12stop { get; private set; } = null!;
    public Config<bool> Rp23xxSpi { get; private set; } = null!;
    public Config<bool> Rp23xxSpi0 { get; private set; } = null!;
    public Config<bool> Rp23xxSpi1 { get; private set; } = null!;
    public Config<bool> Rp23xxSpiDma { get; private set; } = null!;
    public Config<int> Rp23xxSpiDmathreshold { get; private set; } = null!;
    public Config<bool> Rp23xxSpiDriver { get; private set; } = null!;
    public Config<bool> Rp23xxI2c { get; private set; } = null!;
    public Config<bool> Rp23xxI2c0 { get; private set; } = null!;
    public Config<bool> Rp23xxI2c1 { get; private set; } = null!;
    public Config<bool> Rp23xxI2cDriver { get; private set; } = null!;
    public Config<bool> Rp23xxI2cSlave { get; private set; } = null!;
    public Config<bool> Rp23xxI2c0Slave { get; private set; } = null!;
    public Config<int> Rp23xxI2c0SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp23xxI2c0Slave10bit { get; private set; } = null!;
    public Config<bool> Rp23xxI2c1Slave { get; private set; } = null!;
    public Config<int> Rp23xxI2c1SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp23xxI2c1Slave10bit { get; private set; } = null!;
    public Config<bool> Rp23xxPwm { get; private set; } = null!;
    public Config<bool> Rp23xxPwmMultichan { get; private set; } = null!;
    public Config<int> Rp23xxPwmNchannels { get; private set; } = null!;
    public Config<bool> Rp23xxPwm0 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm0aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm0bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm0PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm1 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm1aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm1bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm1PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm2 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm2aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm2bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm2PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm3 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm3aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm3bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm3PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm4 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm4aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm4bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm4PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm5 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm5aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm5bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm5PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm6 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm6aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm6bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm6PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm7 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm7aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm7bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm7PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm8 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm8aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm8bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm8PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm9 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm9aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm9bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm9PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm10 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm10aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm10bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm10PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxPwm11 { get; private set; } = null!;
    public Config<bool> Rp23xxPwm11aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm11bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxPwm11PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxI2s { get; private set; } = null!;
    public Config<int> Rp23xxI2sMaxinflight { get; private set; } = null!;
    public Config<int> Rp23xxI2sDatalen { get; private set; } = null!;
    public Config<int> Rp23xxI2sPio { get; private set; } = null!;
    public Config<int> Rp23xxI2sPioSm { get; private set; } = null!;
    public Config<bool> Rp23xxSpisd { get; private set; } = null!;
    public Config<int> Rp23xxSpisdSlotNo { get; private set; } = null!;
    public Config<int> Rp23xxSpisdSpiCh { get; private set; } = null!;
    public Config<bool> Rp23xxAdc { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel0 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel1 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel2 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel3 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel4 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel5 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel6 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcChannel7 { get; private set; } = null!;
    public Config<bool> Rp23xxAdcTemperature { get; private set; } = null!;
    public Config<bool> Rp23xxClkGpoutEnable { get; private set; } = null!;
    public Config<bool> Rp23xxClkGpout0 { get; private set; } = null!;
    public Choice<SourceClock> SelectedSourceClock { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout0Divint { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout0Divfrac { get; private set; } = null!;
    public Config<bool> Rp23xxClkGpout1 { get; private set; } = null!;
    public Choice<SourceClock2> SelectedSourceClock2 { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout1Divint { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout1Divfrac { get; private set; } = null!;
    public Config<bool> Rp23xxClkGpout2 { get; private set; } = null!;
    public Choice<SourceClock3> SelectedSourceClock3 { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout2Divint { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout2Divfrac { get; private set; } = null!;
    public Config<bool> Rp23xxClkGpout3 { get; private set; } = null!;
    public Choice<SourceClock4> SelectedSourceClock4 { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout3Divint { get; private set; } = null!;
    public Config<int> Rp23xxClkGpout3Divfrac { get; private set; } = null!;
    public Config<bool> Rp23xxBoardHasWs2812 { get; private set; } = null!;

    internal Rp23xxMenu()
    {
        this.Comment("RP23XX Configuration Options");

        Rp23xxRp2350b = this.Config<bool>("RP23XX_RP2350B")
            .Prompt("Use RP2350B variant (QFN-80)")
            .Default(false);

        Rp23xxDmac = this.Config<bool>("RP23XX_DMAC")
            .Prompt("DMAC support")
            .Default(true);
        if (Symbols.Rp23xxDmac.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Rp23xxSystimerSystick = this.Config<bool>("RP23XX_SYSTIMER_SYSTICK")
            .Prompt("SysTick System Timer")
            .Default(false)
            .Help("Use ARM SysTick.");
        if (Symbols.Rp23xxSystimerSystick.Value)
        {
            Symbols.TimerArch.Value = true;
            Symbols.Timer.Value = true;
            Symbols.Armv8mSystick.Value = true;
        }

        Rp23xxUart0 = this.Config<bool>("RP23XX_UART0")
            .Prompt("UART0")
            .Default(true)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART0");
        if (Symbols.Rp23xxUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp23xxUart0.Value)
        {
            Rp23xxUart0Baud = this.Config<int>("RP23XX_UART0_BAUD")
                .Prompt("RP23XX UART0 BAUD")
                .Default(115200)
                .Help("RP23XX UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp23xxUart0Parity = this.Config<int>("RP23XX_UART0_PARITY")
                .Prompt("RP23XX UART0 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP23XX UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp23xxUart0Bits = this.Config<int>("RP23XX_UART0_BITS")
                .Prompt("RP23XX UART0 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP23XX UART0 number of bits.  Default: 8");

            Rp23xxUart02stop = this.Config<int>("RP23XX_UART0_2STOP")
                .Prompt("RP23XX UART0 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp23xxUart1 = this.Config<bool>("RP23XX_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART1");
        if (Symbols.Rp23xxUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp23xxUart1.Value)
        {
            Rp23xxUart1Baud = this.Config<int>("RP23XX_UART1_BAUD")
                .Prompt("RP23XX UART1 BAUD")
                .Default(115200)
                .Help("RP23XX UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp23xxUart1Parity = this.Config<int>("RP23XX_UART1_PARITY")
                .Prompt("RP23XX UART1 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP23XX UART1 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp23xxUart1Bits = this.Config<int>("RP23XX_UART1_BITS")
                .Prompt("RP23XX UART1 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP23XX UART1 number of bits.  Default: 8");

            Rp23xxUart12stop = this.Config<int>("RP23XX_UART1_2STOP")
                .Prompt("RP23XX UART1 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp23xxSpi = this.Config<bool>("RP23XX_SPI")
            .Prompt("SPI Master Mode Support");
        if (Symbols.Rp23xxSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Rp23xxSpi.Value)
        {
            Rp23xxSpi0 = this.Config<bool>("RP23XX_SPI0")
                .Prompt("SPI0")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI0");

            Rp23xxSpi1 = this.Config<bool>("RP23XX_SPI1")
                .Prompt("SPI1")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI1");

            if (Rp23xxDmac.Value)
            {
                Rp23xxSpiDma = this.Config<bool>("RP23XX_SPI_DMA")
                    .Prompt("SPI DMA")
                    .Default(true)
                    .Help("Use DMA to improve SPI transfer performance.");
            }

            if (Rp23xxSpiDma.Value)
            {
                Rp23xxSpiDmathreshold = this.Config<int>("RP23XX_SPI_DMATHRESHOLD")
                    .Prompt("SPI DMA threshold")
                    .Default(4)
                    .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by RP23XX_SPI_DMATHRESHOLD.");
            }

            Rp23xxSpiDriver = this.Config<bool>("RP23XX_SPI_DRIVER")
                .Prompt("SPI character driver")
                .Default(true)
                .Help("Build in support for a character driver at /dev/spi[N] that may be\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.");
            if (Symbols.Rp23xxSpiDriver.Value)
            {
                Symbols.SpiDriver.Value = true;
            }
        }

        Rp23xxI2c = this.Config<bool>("RP23XX_I2C")
            .Prompt("I2C Master")
            .Help("Build in support for I2C master mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp23xxI2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Rp23xxI2c.Value)
        {
            Rp23xxI2c0 = this.Config<bool>("RP23XX_I2C0")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            Rp23xxI2c1 = this.Config<bool>("RP23XX_I2C1")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            Rp23xxI2cDriver = this.Config<bool>("RP23XX_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");
            if (Symbols.Rp23xxI2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Rp23xxI2cSlave = this.Config<bool>("RP23XX_I2C_SLAVE")
            .Prompt("I2C Slave")
            .Help("Build in support for I2C slave mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp23xxI2cSlave.Value)
        {
            Symbols.I2cSlave.Value = true;
        }

        if (Rp23xxI2cSlave.Value)
        {
            Rp23xxI2c0Slave = this.Config<bool>("RP23XX_I2C0_SLAVE")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxI2c0Slave.Value)
            {
                Rp23xxI2c0SlaveAddress = this.Config<int>("RP23XX_I2C0_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp23xxI2c0Slave10bit = this.Config<bool>("RP23XX_I2C0_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }

            Rp23xxI2c1Slave = this.Config<bool>("RP23XX_I2C1_SLAVE")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            if (Rp23xxI2c1Slave.Value)
            {
                Rp23xxI2c1SlaveAddress = this.Config<int>("RP23XX_I2C1_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp23xxI2c1Slave10bit = this.Config<bool>("RP23XX_I2C1_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }
        }

        Rp23xxPwm = this.Config<bool>("RP23XX_PWM")
            .Prompt("PWM")
            .Help("After enabling PWM support here, configure the GPIO pins to use\nunder the Board Selection menu.");
        if (Symbols.Rp23xxPwm.Value)
        {
            Symbols.Pwm.Value = true;
        }

        if (Rp23xxPwm.Value)
        {
            Rp23xxPwmMultichan = this.Config<bool>("RP23XX_PWM_MULTICHAN")
                .Prompt("Support RP23XX Multi-Channel PWM")
                .Default(true)
                .Help("If support for multi-channel PWM is disabled, the generated code\nwill only support the A channel of the PWM slices.");

            if (Rp23xxPwmMultichan.Value)
            {
                Rp23xxPwmNchannels = this.Config<int>("RP23XX_PWM_NCHANNELS")
                    .Prompt("Number of channels")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the number of channels is set to 1, the generated code will\nonly support the A channel of the PWM slices.  This is functionally\nidentical to disabling multi-channel PWM support.");
            }

            Rp23xxPwm0 = this.Config<bool>("RP23XX_PWM0")
                .Prompt("PWM0")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm0.Value)
            {
                Rp23xxPwm0aInvert = this.Config<bool>("RP23XX_PWM0A_INVERT")
                    .Prompt("PWM0 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm0bInvert = this.Config<bool>("RP23XX_PWM0B_INVERT")
                        .Prompt("PWM0 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm0PhaseCorrect = this.Config<bool>("RP23XX_PWM0_PHASE_CORRECT")
                    .Prompt("PWM0 phase correct")
                    .Default(false);
            }

            Rp23xxPwm1 = this.Config<bool>("RP23XX_PWM1")
                .Prompt("PWM1")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm1.Value)
            {
                Rp23xxPwm1aInvert = this.Config<bool>("RP23XX_PWM1A_INVERT")
                    .Prompt("PWM1 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm1bInvert = this.Config<bool>("RP23XX_PWM1B_INVERT")
                        .Prompt("PWM1 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm1PhaseCorrect = this.Config<bool>("RP23XX_PWM1_PHASE_CORRECT")
                    .Prompt("PWM1 phase correct")
                    .Default(false);
            }

            Rp23xxPwm2 = this.Config<bool>("RP23XX_PWM2")
                .Prompt("PWM2")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm2.Value)
            {
                Rp23xxPwm2aInvert = this.Config<bool>("RP23XX_PWM2A_INVERT")
                    .Prompt("PWM2 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm2bInvert = this.Config<bool>("RP23XX_PWM2B_INVERT")
                        .Prompt("PWM2 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm2PhaseCorrect = this.Config<bool>("RP23XX_PWM2_PHASE_CORRECT")
                    .Prompt("PWM2 phase correct")
                    .Default(false);
            }

            Rp23xxPwm3 = this.Config<bool>("RP23XX_PWM3")
                .Prompt("PWM3")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm3.Value)
            {
                Rp23xxPwm3aInvert = this.Config<bool>("RP23XX_PWM3A_INVERT")
                    .Prompt("PWM3 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm3bInvert = this.Config<bool>("RP23XX_PWM3B_INVERT")
                        .Prompt("PWM3 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm3PhaseCorrect = this.Config<bool>("RP23XX_PWM3_PHASE_CORRECT")
                    .Prompt("PWM3 phase correct")
                    .Default(false);
            }

            Rp23xxPwm4 = this.Config<bool>("RP23XX_PWM4")
                .Prompt("PWM4")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm4.Value)
            {
                Rp23xxPwm4aInvert = this.Config<bool>("RP23XX_PWM4A_INVERT")
                    .Prompt("PWM4 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm4bInvert = this.Config<bool>("RP23XX_PWM4B_INVERT")
                        .Prompt("PWM4 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm4PhaseCorrect = this.Config<bool>("RP23XX_PWM4_PHASE_CORRECT")
                    .Prompt("PWM4 phase correct")
                    .Default(false);
            }

            Rp23xxPwm5 = this.Config<bool>("RP23XX_PWM5")
                .Prompt("PWM5")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm5.Value)
            {
                Rp23xxPwm5aInvert = this.Config<bool>("RP23XX_PWM5A_INVERT")
                    .Prompt("PWM5 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm5bInvert = this.Config<bool>("RP23XX_PWM5B_INVERT")
                        .Prompt("PWM5 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm5PhaseCorrect = this.Config<bool>("RP23XX_PWM5_PHASE_CORRECT")
                    .Prompt("PWM5 phase correct")
                    .Default(false);
            }

            Rp23xxPwm6 = this.Config<bool>("RP23XX_PWM6")
                .Prompt("PWM6")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm6.Value)
            {
                Rp23xxPwm6aInvert = this.Config<bool>("RP23XX_PWM6A_INVERT")
                    .Prompt("PWM6 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm6bInvert = this.Config<bool>("RP23XX_PWM6B_INVERT")
                        .Prompt("PWM6 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm6PhaseCorrect = this.Config<bool>("RP23XX_PWM6_PHASE_CORRECT")
                    .Prompt("PWM6 phase correct")
                    .Default(false);
            }

            Rp23xxPwm7 = this.Config<bool>("RP23XX_PWM7")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm7.Value)
            {
                Rp23xxPwm7aInvert = this.Config<bool>("RP23XX_PWM7A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm7bInvert = this.Config<bool>("RP23XX_PWM7B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm7PhaseCorrect = this.Config<bool>("RP23XX_PWM7_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxPwm8 = this.Config<bool>("RP23XX_PWM8")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm8.Value)
            {
                Rp23xxPwm8aInvert = this.Config<bool>("RP23XX_PWM8A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm8bInvert = this.Config<bool>("RP23XX_PWM8B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm8PhaseCorrect = this.Config<bool>("RP23XX_PWM8_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxPwm9 = this.Config<bool>("RP23XX_PWM9")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm9.Value)
            {
                Rp23xxPwm9aInvert = this.Config<bool>("RP23XX_PWM9A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm9bInvert = this.Config<bool>("RP23XX_PWM9B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm9PhaseCorrect = this.Config<bool>("RP23XX_PWM9_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxPwm10 = this.Config<bool>("RP23XX_PWM10")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm10.Value)
            {
                Rp23xxPwm10aInvert = this.Config<bool>("RP23XX_PWM10A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm10bInvert = this.Config<bool>("RP23XX_PWM10B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm10PhaseCorrect = this.Config<bool>("RP23XX_PWM10_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxPwm11 = this.Config<bool>("RP23XX_PWM11")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxPwm11.Value)
            {
                Rp23xxPwm11aInvert = this.Config<bool>("RP23XX_PWM11A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxPwmMultichan.Value) & Symbols.Rp23xxPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxPwm11bInvert = this.Config<bool>("RP23XX_PWM11B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxPwm11PhaseCorrect = this.Config<bool>("RP23XX_PWM11_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }
        }

        Rp23xxI2s = this.Config<bool>("RP23XX_I2S")
            .Prompt("I2S")
            .Help("See the Board Selection menu to configure the pins used by I2S.");
        if (Symbols.Rp23xxI2s.Value)
        {
            Symbols.I2s.Value = true;
        }

        if (Rp23xxI2s.Value)
        {
            Rp23xxI2sMaxinflight = this.Config<int>("RP23XX_I2S_MAXINFLIGHT")
                .Prompt("I2S queue size")
                .Default(16)
                .Help("This is the total number of transfers that can be enqueue before\nthe caller is required to wait.  This setting determines the number\ncertain queue data structures that will be pre-allocated.");

            Rp23xxI2sDatalen = this.Config<int>("RP23XX_I2S_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Rp23xxI2sPio = this.Config<int>("RP23XX_I2S_PIO")
                .Prompt("RP23XX PIO number used for I2S (0-1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            Rp23xxI2sPioSm = this.Config<int>("RP23XX_I2S_PIO_SM")
                .Prompt("RP23XX PIO state machine number used for I2S (0-3)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
        }

        Rp23xxSpisd = this.Config<bool>("RP23XX_SPISD")
            .Prompt("SPI SD Card")
            .Default(false);
        if (Symbols.Rp23xxSpisd.Value)
        {
            Symbols.MmcsdSpi.Value = true;
        }

        if (Rp23xxSpisd.Value)
        {
            Rp23xxSpisdSlotNo = this.Config<int>("RP23XX_SPISD_SLOT_NO")
                .Prompt("SPI SD Card Slot Number")
                .Default(0)
                .Help("Select spi sd card slot number.");

            Rp23xxSpisdSpiCh = this.Config<int>("RP23XX_SPISD_SPI_CH")
                .Prompt("SPI channel number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select spi channel number to use spi sd card.");
        }

        Rp23xxAdc = this.Config<bool>("RP23XX_ADC")
            .Prompt("Enable ADC Support")
            .Default(false)
            .Help("If y, the RP23XX ADC code will be built.\nIf the ADC device driver is not built, basic functions\nto programmatically access the ADC ports will be added.");

        if (Rp23xxAdc.Value)
        {
            if (Symbols.Adc.Value)
            {
                Rp23xxAdcChannel0 = this.Config<bool>("RP23XX_ADC_CHANNEL0")
                    .Prompt("Read ADC channel 0")
                    .Default(false)
                    .Help("If y, then ADC0 will be read.");

                Rp23xxAdcChannel1 = this.Config<bool>("RP23XX_ADC_CHANNEL1")
                    .Prompt("Read ADC channel 1")
                    .Default(false)
                    .Help("If y, then ADC1 will be read.");

                Rp23xxAdcChannel2 = this.Config<bool>("RP23XX_ADC_CHANNEL2")
                    .Prompt("Read ADC channel 2")
                    .Default(false)
                    .Help("If y, then ADC2 will be read.");

                Rp23xxAdcChannel3 = this.Config<bool>("RP23XX_ADC_CHANNEL3")
                    .Prompt("Read ADC channel 3")
                    .Default(false)
                    .Help("If y, then ADC3 will be read.");

                Rp23xxAdcChannel4 = this.Config<bool>("RP23XX_ADC_CHANNEL4")
                    .Prompt("Read ADC channel 4")
                    .Default(false)
                    .Help("If y, then ADC4 will be read.");

                Rp23xxAdcChannel5 = this.Config<bool>("RP23XX_ADC_CHANNEL5")
                    .Prompt("Read ADC channel 5")
                    .Default(false)
                    .Help("If y, then ADC5 will be read.");

                Rp23xxAdcChannel6 = this.Config<bool>("RP23XX_ADC_CHANNEL6")
                    .Prompt("Read ADC channel 6")
                    .Default(false)
                    .Help("If y, then ADC6 will be read.");

                Rp23xxAdcChannel7 = this.Config<bool>("RP23XX_ADC_CHANNEL7")
                    .Prompt("Read ADC channel 7")
                    .Default(false)
                    .Help("If y, then ADC7 will be read.");

                Rp23xxAdcTemperature = this.Config<bool>("RP23XX_ADC_TEMPERATURE")
                    .Prompt("Read ADC chip temperature channel")
                    .Default(false)
                    .Help("If y, then the ADC chip temperature\nwill be read.");
            }
        }

        Rp23xxClkGpoutEnable = this.Config<bool>("RP23XX_CLK_GPOUT_ENABLE", isMenu: true)
            .Prompt("Enable Clock Outputs")
            .Default(false);

        if (Rp23xxClkGpoutEnable.Value)
        {
            Rp23xxClkGpout0 = this.Config<bool>("RP23XX_CLK_GPOUT0")
                .Prompt("CLK_GPOUT0 Clock Output (pin 21)")
                .Default(false)
                .Help("Enable CLK_GPOUT0");

            if (Rp23xxClkGpout0.Value)
            {
                SelectedSourceClock = this.Choice<SourceClock>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock.Ref, "RP23XX_CLK_GPOUT0_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock.Sys, "RP23XX_CLK_GPOUT0_SRC_SYS", "SYS (150 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock.Usb, "RP23XX_CLK_GPOUT0_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock.Adc, "RP23XX_CLK_GPOUT0_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock.Peri, "RP23XX_CLK_GPOUT0_SRC_PERI", "PERI (150 MHz)")
                        .Help("Peripheral reference clock. Defaults to system clock (150MHz).");

                    choice.Option(SourceClock.Hstx, "RP23XX_CLK_GPOUT0_SRC_HSTX", "HSTX (150 MHz)")
                        .Help("HSTX reference clock. Defaults to system clock (150MHz).");
                });

                Rp23xxClkGpout0Divint = this.Config<int>("RP23XX_CLK_GPOUT0_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp23xxClkGpout0Divfrac = this.Config<int>("RP23XX_CLK_GPOUT0_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp23xxClkGpout1 = this.Config<bool>("RP23XX_CLK_GPOUT1")
                .Prompt("CLK_GPOUT1 Clock Output (pin 23)")
                .Default(false)
                .Help("Enable CLK_GPOUT1");

            if (Rp23xxClkGpout1.Value)
            {
                SelectedSourceClock2 = this.Choice<SourceClock2>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock2.Ref, "RP23XX_CLK_GPOUT1_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock2.Sys, "RP23XX_CLK_GPOUT1_SRC_SYS", "SYS (150 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock2.Usb, "RP23XX_CLK_GPOUT1_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock2.Adc, "RP23XX_CLK_GPOUT1_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock2.Peri, "RP23XX_CLK_GPOUT1_SRC_PERI", "PERI (150 MHz)")
                        .Help("Peripheral reference clock. Defaults to system clock (150MHz).");

                    choice.Option(SourceClock2.Hstx, "RP23XX_CLK_GPOUT1_SRC_HSTX", "HSTX (150 MHz)")
                        .Help("HSTX reference clock. Defaults to system clock (150MHz).");
                });

                Rp23xxClkGpout1Divint = this.Config<int>("RP23XX_CLK_GPOUT1_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp23xxClkGpout1Divfrac = this.Config<int>("RP23XX_CLK_GPOUT1_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp23xxClkGpout2 = this.Config<bool>("RP23XX_CLK_GPOUT2")
                .Prompt("CLK_GPOUT2 Clock Output (pin 24)")
                .Default(false)
                .Help("Enable CLK_GPOUT2");

            if (Rp23xxClkGpout2.Value)
            {
                SelectedSourceClock3 = this.Choice<SourceClock3>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock3.Ref, "RP23XX_CLK_GPOUT2_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock3.Sys, "RP23XX_CLK_GPOUT2_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock3.Usb, "RP23XX_CLK_GPOUT2_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock3.Adc, "RP23XX_CLK_GPOUT2_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock3.Peri, "RP23XX_CLK_GPOUT2_SRC_PERI", "PERI (150 MHz)")
                        .Help("Peripheral reference clock. Defaults to system clock (150MHz).");

                    choice.Option(SourceClock3.Hstx, "RP23XX_CLK_GPOUT2_SRC_HSTX", "HSTX (150 MHz)")
                        .Help("HSTX reference clock. Defaults to system clock (150MHz).");
                });

                Rp23xxClkGpout2Divint = this.Config<int>("RP23XX_CLK_GPOUT2_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp23xxClkGpout2Divfrac = this.Config<int>("RP23XX_CLK_GPOUT2_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }

            Rp23xxClkGpout3 = this.Config<bool>("RP23XX_CLK_GPOUT3")
                .Prompt("CLK_GPOUT3 Clock Output (pin 25)")
                .Default(false)
                .Help("Enable CLK_GPOUT3");

            if (Rp23xxClkGpout3.Value)
            {
                SelectedSourceClock4 = this.Choice<SourceClock4>(choice =>
                {
                    choice.Prompt("Source Clock");

                    choice.Option(SourceClock4.Ref, "RP23XX_CLK_GPOUT3_SRC_REF", "REF (6 - 12 MHz)")
                        .Help("Reference clock that is always running unless in DORMANT mode. Runs from\nRing Oscillator (ROSC) at power-up but can be switched to Crystal\nOscillator (XOSC) for more accuracy.");

                    choice.Option(SourceClock4.Sys, "RP23XX_CLK_GPOUT3_SRC_SYS", "SYS (125 MHz)")
                        .Help("System clock that is always running unless in DORMANT mode. Runs from\nclk_ref at power-up but is typically switched to a PLL.");

                    choice.Option(SourceClock4.Usb, "RP23XX_CLK_GPOUT3_SRC_USB", "USB (48 MHz)")
                        .Help("USB reference clock. Must be 48MHz.");

                    choice.Option(SourceClock4.Adc, "RP23XX_CLK_GPOUT3_SRC_ADC", "ADC (48 MHz)")
                        .Help("ADC reference clock. Must be 48MHz.");

                    choice.Option(SourceClock4.Peri, "RP23XX_CLK_GPOUT3_SRC_PERI", "PERI (150 MHz)")
                        .Help("Peripheral reference clock. Defaults to system clock (150MHz).");

                    choice.Option(SourceClock4.Hstx, "RP23XX_CLK_GPOUT3_SRC_HSTX", "HSTX (150 MHz)")
                        .Help("HSTX reference clock. Defaults to system clock (150MHz).");
                });

                Rp23xxClkGpout3Divint = this.Config<int>("RP23XX_CLK_GPOUT3_DIVINT")
                    .Prompt("Divisor (Integer)")
                    .Default(1);

                Rp23xxClkGpout3Divfrac = this.Config<int>("RP23XX_CLK_GPOUT3_DIVFRAC")
                    .Prompt("Divisor (Fractional)")
                    .Default(0);
            }
        }

        if (Symbols.Ws2812.Value)
        {
            Rp23xxBoardHasWs2812 = this.Config<bool>("RP23XX_BOARD_HAS_WS2812")
                .Prompt("Has ws2812 pixels")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used\nby ws2812.");
            if (Symbols.Rp23xxBoardHasWs2812.Value)
            {
                Symbols.Ws2812NonSpiDriver.Value = true;
            }
        }
    }
}
