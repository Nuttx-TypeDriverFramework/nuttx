using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Rp23xxRv;

internal sealed class Rp23xxRvMenu : Menu
{
    public Config<bool> Rp23xxRvRp2350b { get; private set; } = null!;
    public Config<bool> Rp23xxRvDmac { get; private set; } = null!;
    public Config<bool> Rp23xxRvUart0 { get; private set; } = null!;
    public Config<int> Rp23xxRvUart0Baud { get; private set; } = null!;
    public Config<int> Rp23xxRvUart0Parity { get; private set; } = null!;
    public Config<int> Rp23xxRvUart0Bits { get; private set; } = null!;
    public Config<int> Rp23xxRvUart02stop { get; private set; } = null!;
    public Config<bool> Rp23xxRvUart1 { get; private set; } = null!;
    public Config<int> Rp23xxRvUart1Baud { get; private set; } = null!;
    public Config<int> Rp23xxRvUart1Parity { get; private set; } = null!;
    public Config<int> Rp23xxRvUart1Bits { get; private set; } = null!;
    public Config<int> Rp23xxRvUart12stop { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpi { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpi0 { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpi1 { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpiDma { get; private set; } = null!;
    public Config<int> Rp23xxRvSpiDmathreshold { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpiDriver { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c0 { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c1 { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2cDriver { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2cSlave { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c0Slave { get; private set; } = null!;
    public Config<int> Rp23xxRvI2c0SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c0Slave10bit { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c1Slave { get; private set; } = null!;
    public Config<int> Rp23xxRvI2c1SlaveAddress { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2c1Slave10bit { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwmMultichan { get; private set; } = null!;
    public Config<int> Rp23xxRvPwmNchannels { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm0 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm0aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm0bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm0PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm1 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm1aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm1bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm1PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm2 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm2aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm2bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm2PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm3 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm3aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm3bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm3PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm4 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm4aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm4bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm4PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm5 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm5aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm5bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm5PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm6 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm6aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm6bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm6PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm7 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm7aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm7bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm7PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm8 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm8aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm8bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm8PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm9 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm9aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm9bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm9PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm10 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm10aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm10bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm10PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm11 { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm11aInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm11bInvert { get; private set; } = null!;
    public Config<bool> Rp23xxRvPwm11PhaseCorrect { get; private set; } = null!;
    public Config<bool> Rp23xxRvI2s { get; private set; } = null!;
    public Config<int> Rp23xxRvI2sMaxinflight { get; private set; } = null!;
    public Config<int> Rp23xxRvI2sDatalen { get; private set; } = null!;
    public Config<int> Rp23xxRvI2sPio { get; private set; } = null!;
    public Config<int> Rp23xxRvI2sPioSm { get; private set; } = null!;
    public Config<bool> Rp23xxRvSpisd { get; private set; } = null!;
    public Config<int> Rp23xxRvSpisdSlotNo { get; private set; } = null!;
    public Config<int> Rp23xxRvSpisdSpiCh { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdc { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel0 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel1 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel2 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel3 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel4 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel5 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel6 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcChannel7 { get; private set; } = null!;
    public Config<bool> Rp23xxRvAdcTemperature { get; private set; } = null!;
    public Config<bool> Rp23xxRvBoardHasWs2812 { get; private set; } = null!;

    internal Rp23xxRvMenu()
    {
        this.Comment("RP23XX Configuration Options");

        Rp23xxRvRp2350b = this.Config<bool>("RP23XX_RV_RP2350B")
            .Prompt("Use RP2350B variant (QFN-80)")
            .Default(false);

        Rp23xxRvDmac = this.Config<bool>("RP23XX_RV_DMAC")
            .Prompt("DMAC support")
            .Default(true);
        if (Symbols.Rp23xxRvDmac.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Rp23xxRvUart0 = this.Config<bool>("RP23XX_RV_UART0")
            .Prompt("UART0")
            .Default(true)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART0");
        if (Symbols.Rp23xxRvUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp23xxRvUart0.Value)
        {
            Rp23xxRvUart0Baud = this.Config<int>("RP23XX_RV_UART0_BAUD")
                .Prompt("RP23XX UART0 BAUD")
                .Default(115200)
                .Help("RP23XX UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp23xxRvUart0Parity = this.Config<int>("RP23XX_RV_UART0_PARITY")
                .Prompt("RP23XX UART0 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP23XX UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp23xxRvUart0Bits = this.Config<int>("RP23XX_RV_UART0_BITS")
                .Prompt("RP23XX UART0 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP23XX UART0 number of bits.  Default: 8");

            Rp23xxRvUart02stop = this.Config<int>("RP23XX_RV_UART0_2STOP")
                .Prompt("RP23XX UART0 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp23xxRvUart1 = this.Config<bool>("RP23XX_RV_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Most UART parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by UART1");
        if (Symbols.Rp23xxRvUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Rp23xxRvUart1.Value)
        {
            Rp23xxRvUart1Baud = this.Config<int>("RP23XX_RV_UART1_BAUD")
                .Prompt("RP23XX UART1 BAUD")
                .Default(115200)
                .Help("RP23XX UART0 communication bit rate.  The range of available\nbaud rates depend on the clock supplied to the UART. Given\nthe normally configured 125 MHz clock, the baud\nrates between 120 and 7 812 500 baud are available.");

            Rp23xxRvUart1Parity = this.Config<int>("RP23XX_RV_UART1_PARITY")
                .Prompt("RP23XX UART1 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("RP23XX UART1 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Rp23xxRvUart1Bits = this.Config<int>("RP23XX_RV_UART1_BITS")
                .Prompt("RP23XX UART1 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("RP23XX UART1 number of bits.  Default: 8");

            Rp23xxRvUart12stop = this.Config<int>("RP23XX_RV_UART1_2STOP")
                .Prompt("RP23XX UART1 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");
        }

        Rp23xxRvSpi = this.Config<bool>("RP23XX_RV_SPI")
            .Prompt("SPI Master Mode Support");
        if (Symbols.Rp23xxRvSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Rp23xxRvSpi.Value)
        {
            Rp23xxRvSpi0 = this.Config<bool>("RP23XX_RV_SPI0")
                .Prompt("SPI0")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI0");

            Rp23xxRvSpi1 = this.Config<bool>("RP23XX_RV_SPI1")
                .Prompt("SPI1")
                .Default(false)
                .Help("Most SPI parameters are configured here.  See also the\nBoard Selection menu to configure the pins used by SPI1");

            if (Rp23xxRvDmac.Value)
            {
                Rp23xxRvSpiDma = this.Config<bool>("RP23XX_RV_SPI_DMA")
                    .Prompt("SPI DMA")
                    .Default(true)
                    .Help("Use DMA to improve SPI transfer performance.");
            }

            if (Rp23xxRvSpiDma.Value)
            {
                Rp23xxRvSpiDmathreshold = this.Config<int>("RP23XX_RV_SPI_DMATHRESHOLD")
                    .Prompt("SPI DMA threshold")
                    .Default(4)
                    .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by RP23XX_RV_SPI_DMATHRESHOLD.");
            }

            Rp23xxRvSpiDriver = this.Config<bool>("RP23XX_RV_SPI_DRIVER")
                .Prompt("SPI character driver")
                .Default(true)
                .Help("Build in support for a character driver at /dev/spi[N] that may be\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.");
            if (Symbols.Rp23xxRvSpiDriver.Value)
            {
                Symbols.SpiDriver.Value = true;
            }
        }

        Rp23xxRvI2c = this.Config<bool>("RP23XX_RV_I2C")
            .Prompt("I2C Master")
            .Help("Build in support for I2C master mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp23xxRvI2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Rp23xxRvI2c.Value)
        {
            Rp23xxRvI2c0 = this.Config<bool>("RP23XX_RV_I2C0")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            Rp23xxRvI2c1 = this.Config<bool>("RP23XX_RV_I2C1")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            Rp23xxRvI2cDriver = this.Config<bool>("RP23XX_RV_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");
            if (Symbols.Rp23xxRvI2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Rp23xxRvI2cSlave = this.Config<bool>("RP23XX_RV_I2C_SLAVE")
            .Prompt("I2C Slave")
            .Help("Build in support for I2C slave mode.\nNote: Do not configure the same port as both master and slave.");
        if (Symbols.Rp23xxRvI2cSlave.Value)
        {
            Symbols.I2cSlave.Value = true;
        }

        if (Rp23xxRvI2cSlave.Value)
        {
            Rp23xxRvI2c0Slave = this.Config<bool>("RP23XX_RV_I2C0_SLAVE")
                .Prompt("I2C0")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvI2c0Slave.Value)
            {
                Rp23xxRvI2c0SlaveAddress = this.Config<int>("RP23XX_RV_I2C0_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp23xxRvI2c0Slave10bit = this.Config<bool>("RP23XX_RV_I2C0_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }

            Rp23xxRvI2c1Slave = this.Config<bool>("RP23XX_RV_I2C1_SLAVE")
                .Prompt("I2C1")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used by I2C1.");

            if (Rp23xxRvI2c1Slave.Value)
            {
                Rp23xxRvI2c1SlaveAddress = this.Config<int>("RP23XX_RV_I2C1_SLAVE_ADDRESS")
                    .Prompt("Slave Address (in decimal)")
                    .Default(42)
                    .Help("This is the default address of this device on the I2C bus.\nIt should be the canonical address (not the shifted address)\nin the range 8-119 for 7-bit mode and in the range 0-1023\nfor 10-bit mode.");

                Rp23xxRvI2c1Slave10bit = this.Config<bool>("RP23XX_RV_I2C1_SLAVE_10BIT")
                    .Prompt("Enable 10-bit slave address")
                    .Default(false)
                    .Help("Set to enable 10-bit mode addressing.");
            }
        }

        Rp23xxRvPwm = this.Config<bool>("RP23XX_RV_PWM")
            .Prompt("PWM")
            .Help("After enabling PWM support here, configure the GPIO pins to use\nunder the Board Selection menu.");
        if (Symbols.Rp23xxRvPwm.Value)
        {
            Symbols.Pwm.Value = true;
        }

        if (Rp23xxRvPwm.Value)
        {
            Rp23xxRvPwmMultichan = this.Config<bool>("RP23XX_RV_PWM_MULTICHAN")
                .Prompt("Support RP23XX Multi-Channel PWM")
                .Default(true)
                .Help("If support for multi-channel PWM is disabled, the generated code\nwill only support the A channel of the PWM slices.");

            if (Rp23xxRvPwmMultichan.Value)
            {
                Rp23xxRvPwmNchannels = this.Config<int>("RP23XX_RV_PWM_NCHANNELS")
                    .Prompt("Number of channels")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the number of channels is set to 1, the generated code will\nonly support the A channel of the PWM slices.  This is functionally\nidentical to disabling multi-channel PWM support.");
            }

            Rp23xxRvPwm0 = this.Config<bool>("RP23XX_RV_PWM0")
                .Prompt("PWM0")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm0.Value)
            {
                Rp23xxRvPwm0aInvert = this.Config<bool>("RP23XX_RV_PWM0A_INVERT")
                    .Prompt("PWM0 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm0bInvert = this.Config<bool>("RP23XX_RV_PWM0B_INVERT")
                        .Prompt("PWM0 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm0PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM0_PHASE_CORRECT")
                    .Prompt("PWM0 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm1 = this.Config<bool>("RP23XX_RV_PWM1")
                .Prompt("PWM1")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm1.Value)
            {
                Rp23xxRvPwm1aInvert = this.Config<bool>("RP23XX_RV_PWM1A_INVERT")
                    .Prompt("PWM1 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm1bInvert = this.Config<bool>("RP23XX_RV_PWM1B_INVERT")
                        .Prompt("PWM1 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm1PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM1_PHASE_CORRECT")
                    .Prompt("PWM1 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm2 = this.Config<bool>("RP23XX_RV_PWM2")
                .Prompt("PWM2")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm2.Value)
            {
                Rp23xxRvPwm2aInvert = this.Config<bool>("RP23XX_RV_PWM2A_INVERT")
                    .Prompt("PWM2 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm2bInvert = this.Config<bool>("RP23XX_RV_PWM2B_INVERT")
                        .Prompt("PWM2 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm2PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM2_PHASE_CORRECT")
                    .Prompt("PWM2 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm3 = this.Config<bool>("RP23XX_RV_PWM3")
                .Prompt("PWM3")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm3.Value)
            {
                Rp23xxRvPwm3aInvert = this.Config<bool>("RP23XX_RV_PWM3A_INVERT")
                    .Prompt("PWM3 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm3bInvert = this.Config<bool>("RP23XX_RV_PWM3B_INVERT")
                        .Prompt("PWM3 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm3PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM3_PHASE_CORRECT")
                    .Prompt("PWM3 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm4 = this.Config<bool>("RP23XX_RV_PWM4")
                .Prompt("PWM4")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm4.Value)
            {
                Rp23xxRvPwm4aInvert = this.Config<bool>("RP23XX_RV_PWM4A_INVERT")
                    .Prompt("PWM4 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm4bInvert = this.Config<bool>("RP23XX_RV_PWM4B_INVERT")
                        .Prompt("PWM4 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm4PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM4_PHASE_CORRECT")
                    .Prompt("PWM4 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm5 = this.Config<bool>("RP23XX_RV_PWM5")
                .Prompt("PWM5")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm5.Value)
            {
                Rp23xxRvPwm5aInvert = this.Config<bool>("RP23XX_RV_PWM5A_INVERT")
                    .Prompt("PWM5 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm5bInvert = this.Config<bool>("RP23XX_RV_PWM5B_INVERT")
                        .Prompt("PWM5 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm5PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM5_PHASE_CORRECT")
                    .Prompt("PWM5 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm6 = this.Config<bool>("RP23XX_RV_PWM6")
                .Prompt("PWM6")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm6.Value)
            {
                Rp23xxRvPwm6aInvert = this.Config<bool>("RP23XX_RV_PWM6A_INVERT")
                    .Prompt("PWM6 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm6bInvert = this.Config<bool>("RP23XX_RV_PWM6B_INVERT")
                        .Prompt("PWM6 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm6PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM6_PHASE_CORRECT")
                    .Prompt("PWM6 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm7 = this.Config<bool>("RP23XX_RV_PWM7")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm7.Value)
            {
                Rp23xxRvPwm7aInvert = this.Config<bool>("RP23XX_RV_PWM7A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm7bInvert = this.Config<bool>("RP23XX_RV_PWM7B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm7PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM7_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm8 = this.Config<bool>("RP23XX_RV_PWM8")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm8.Value)
            {
                Rp23xxRvPwm8aInvert = this.Config<bool>("RP23XX_RV_PWM8A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm8bInvert = this.Config<bool>("RP23XX_RV_PWM8B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm8PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM8_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm9 = this.Config<bool>("RP23XX_RV_PWM9")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm9.Value)
            {
                Rp23xxRvPwm9aInvert = this.Config<bool>("RP23XX_RV_PWM9A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm9bInvert = this.Config<bool>("RP23XX_RV_PWM9B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm9PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM9_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm10 = this.Config<bool>("RP23XX_RV_PWM10")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm10.Value)
            {
                Rp23xxRvPwm10aInvert = this.Config<bool>("RP23XX_RV_PWM10A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm10bInvert = this.Config<bool>("RP23XX_RV_PWM10B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm10PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM10_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }

            Rp23xxRvPwm11 = this.Config<bool>("RP23XX_RV_PWM11")
                .Prompt("PWM7")
                .Help("See the Board Selection menu to configure the pins used by I2C0.");

            if (Rp23xxRvPwm11.Value)
            {
                Rp23xxRvPwm11aInvert = this.Config<bool>("RP23XX_RV_PWM11A_INVERT")
                    .Prompt("PWM7 channel 1 invert")
                    .Default(false)
                    .Help("If invert is enabled, the PWM on the A pin will idle high\nwith the pulse going low.");

                if ((RuleValue)(Rp23xxRvPwmMultichan.Value) & Symbols.Rp23xxRvPwmNchannels.Raw > RuleValue.From("1"))
                {
                    Rp23xxRvPwm11bInvert = this.Config<bool>("RP23XX_RV_PWM11B_INVERT")
                        .Prompt("PWM7 channel 2 invert")
                        .Default(false)
                        .Help("If invert is enabled, the PWM on the B pin will idle high\nwith the pulse going low.");
                }

                Rp23xxRvPwm11PhaseCorrect = this.Config<bool>("RP23XX_RV_PWM11_PHASE_CORRECT")
                    .Prompt("PWM7 phase correct")
                    .Default(false);
            }
        }

        Rp23xxRvI2s = this.Config<bool>("RP23XX_RV_I2S")
            .Prompt("I2S")
            .Help("See the Board Selection menu to configure the pins used by I2S.");
        if (Symbols.Rp23xxRvI2s.Value)
        {
            Symbols.I2s.Value = true;
        }

        if (Rp23xxRvI2s.Value)
        {
            Rp23xxRvI2sMaxinflight = this.Config<int>("RP23XX_RV_I2S_MAXINFLIGHT")
                .Prompt("I2S queue size")
                .Default(16)
                .Help("This is the total number of transfers that can be enqueue before\nthe caller is required to wait.  This setting determines the number\ncertain queue data structures that will be pre-allocated.");

            Rp23xxRvI2sDatalen = this.Config<int>("RP23XX_RV_I2S_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Rp23xxRvI2sPio = this.Config<int>("RP23XX_RV_I2S_PIO")
                .Prompt("RP23XX PIO number used for I2S (0-1)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            Rp23xxRvI2sPioSm = this.Config<int>("RP23XX_RV_I2S_PIO_SM")
                .Prompt("RP23XX PIO state machine number used for I2S (0-3)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
        }

        Rp23xxRvSpisd = this.Config<bool>("RP23XX_RV_SPISD")
            .Prompt("SPI SD Card")
            .Default(false);
        if (Symbols.Rp23xxRvSpisd.Value)
        {
            Symbols.MmcsdSpi.Value = true;
        }

        if (Rp23xxRvSpisd.Value)
        {
            Rp23xxRvSpisdSlotNo = this.Config<int>("RP23XX_RV_SPISD_SLOT_NO")
                .Prompt("SPI SD Card Slot Number")
                .Default(0)
                .Help("Select spi sd card slot number.");

            Rp23xxRvSpisdSpiCh = this.Config<int>("RP23XX_RV_SPISD_SPI_CH")
                .Prompt("SPI channel number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select spi channel number to use spi sd card.");
        }

        Rp23xxRvAdc = this.Config<bool>("RP23XX_RV_ADC")
            .Prompt("Enable ADC Support")
            .Default(false)
            .Help("If y, the RP23XX ADC code will be built.\nIf the ADC device driver is not built, basic functions\nto programmatically access the ADC ports will be added.");

        if (Rp23xxRvAdc.Value)
        {
            if (Symbols.Adc.Value)
            {
                Rp23xxRvAdcChannel0 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL0")
                    .Prompt("Read ADC channel 0")
                    .Default(false)
                    .Help("If y, then ADC0 will be read.");

                Rp23xxRvAdcChannel1 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL1")
                    .Prompt("Read ADC channel 1")
                    .Default(false)
                    .Help("If y, then ADC1 will be read.");

                Rp23xxRvAdcChannel2 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL2")
                    .Prompt("Read ADC channel 2")
                    .Default(false)
                    .Help("If y, then ADC2 will be read.");

                Rp23xxRvAdcChannel3 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL3")
                    .Prompt("Read ADC channel 3")
                    .Default(false)
                    .Help("If y, then ADC3 will be read.");

                Rp23xxRvAdcChannel4 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL4")
                    .Prompt("Read ADC channel 4")
                    .Default(false)
                    .Help("If y, then ADC4 will be read.");

                Rp23xxRvAdcChannel5 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL5")
                    .Prompt("Read ADC channel 5")
                    .Default(false)
                    .Help("If y, then ADC5 will be read.");

                Rp23xxRvAdcChannel6 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL6")
                    .Prompt("Read ADC channel 6")
                    .Default(false)
                    .Help("If y, then ADC6 will be read.");

                Rp23xxRvAdcChannel7 = this.Config<bool>("RP23XX_RV_ADC_CHANNEL7")
                    .Prompt("Read ADC channel 7")
                    .Default(false)
                    .Help("If y, then ADC7 will be read.");

                Rp23xxRvAdcTemperature = this.Config<bool>("RP23XX_RV_ADC_TEMPERATURE")
                    .Prompt("Read ADC chip temperature channel")
                    .Default(false)
                    .Help("If y, then the ADC chip temperature\nwill be read.");
            }
        }

        if (Symbols.Ws2812.Value)
        {
            Rp23xxRvBoardHasWs2812 = this.Config<bool>("RP23XX_RV_BOARD_HAS_WS2812")
                .Prompt("Has ws2812 pixels")
                .Default(false)
                .Help("See the Board Selection menu to configure the pins used\nby ws2812.");
            if (Symbols.Rp23xxRvBoardHasWs2812.Value)
            {
                Symbols.Ws2812NonSpiDriver.Value = true;
            }
        }
    }
}
