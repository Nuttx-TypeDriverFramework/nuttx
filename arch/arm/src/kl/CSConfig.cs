using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Kl;

internal sealed class KlMenu : Menu
{
    public enum KinetisChipSelection { Mkl25z64, Mkl25z128, Mkl26z128 }
    public enum SysTickClockSource { Coreclk, CoreclkDiv16 }
    public Choice<KinetisChipSelection> SelectedKinetisChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyKl2x { get; private set; } = null!;
    public KlKinetisPeripheralSupportMenu KinetisPeripheralSupport { get; private set; } = null!;
    public Choice<SysTickClockSource> SelectedSysTickClockSource { get; private set; } = null!;
    public Config<bool> KlTpm0Pwm { get; private set; } = null!;
    public Config<int> KlTpm0Channel { get; private set; } = null!;
    public Config<bool> KlTpm1Pwm { get; private set; } = null!;
    public Config<int> KlTpm1Channel { get; private set; } = null!;
    public Config<bool> KlTpm2Pwm { get; private set; } = null!;
    public Config<int> KlTpm2Channel { get; private set; } = null!;
    public Config<bool> KlGpioirq { get; private set; } = null!;
    public Config<bool> KlPortaints { get; private set; } = null!;
    public Config<bool> KlPortdints { get; private set; } = null!;

    internal KlMenu()
    {
        this.Comment("Kinetis Configuration Options");

        if (Symbols.ArchChipKl.Value)
        {
            SelectedKinetisChipSelection = this.Choice<KinetisChipSelection>(choice =>
            {
                choice.Prompt("Kinetis Chip Selection");
                choice.Default(KinetisChipSelection.Mkl25z128);

                choice.Option(KinetisChipSelection.Mkl25z64, "ARCH_CHIP_MKL25Z64", "MKL25Z64");
                if (choice.Is(KinetisChipSelection.Mkl25z64))
                {
                    Symbols.ArchFamilyKl2x.Value = true;
                }

                choice.Option(KinetisChipSelection.Mkl25z128, "ARCH_CHIP_MKL25Z128", "MKL25Z128");
                if (choice.Is(KinetisChipSelection.Mkl25z128))
                {
                    Symbols.ArchFamilyKl2x.Value = true;
                }

                choice.Option(KinetisChipSelection.Mkl26z128, "ARCH_CHIP_MKL26Z128", "MKL26Z128");
                if (choice.Is(KinetisChipSelection.Mkl26z128))
                {
                    Symbols.ArchFamilyKl2x.Value = true;
                }
            });
        }

        ArchFamilyKl2x = this.Config<bool>("ARCH_FAMILY_KL2X")
            .Default(false);

        KinetisPeripheralSupport = this.Add(new KlKinetisPeripheralSupportMenu());

        SelectedSysTickClockSource = this.Choice<SysTickClockSource>(choice =>
        {
            choice.Prompt("SysTick clock source");
            choice.Default(SysTickClockSource.Coreclk);

            choice.Option(SysTickClockSource.Coreclk, "KL_SYSTICK_CORECLK", "Cortex-M0 core clock");

            choice.Option(SysTickClockSource.CoreclkDiv16, "KL_SYSTICK_CORECLK_DIV16", "Cortex-M0 core clock divided by 16");
        });

        if (Symbols.KlTpm0.Value)
        {
            KlTpm0Pwm = this.Config<bool>("KL_TPM0_PWM")
                .Prompt("TPM0 PWM")
                .Default(false)
                .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KL_TPM0\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KlTpm0Pwm.Value)
        {
            KlTpm0Channel = this.Config<int>("KL_TPM0_CHANNEL")
                .Prompt("TPM0 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("If TIM0 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,5}");
        }

        if (Symbols.KlTpm1.Value)
        {
            KlTpm1Pwm = this.Config<bool>("KL_TPM1_PWM")
                .Prompt("TPM1 PWM")
                .Default(false)
                .Help("Reserve timer 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KL_TPM1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KlTpm1Pwm.Value)
        {
            KlTpm1Channel = this.Config<int>("KL_TPM1_CHANNEL")
                .Prompt("TPM1 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: () => SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z64) || SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z128) || SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl26z128))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: () => !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z64) && !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z128) && !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl26z128))
                .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,5}");
        }

        if (Symbols.KlTpm2.Value)
        {
            KlTpm2Pwm = this.Config<bool>("KL_TPM2_PWM")
                .Prompt("TPM2 PWM")
                .Default(false)
                .Help("Reserve timer 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KL_TPM2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KlTpm2Pwm.Value)
        {
            KlTpm2Channel = this.Config<int>("KL_TPM2_CHANNEL")
                .Prompt("TPM2 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: () => SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z64) || SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z128) || SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl26z128))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: () => !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z64) && !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl25z128) && !SelectedKinetisChipSelection.Is(KinetisChipSelection.Mkl26z128))
                .Help("If TIM2 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,5}");
        }

        this.Comment("Kinetis GPIO Interrupt Configuration");

        KlGpioirq = this.Config<bool>("KL_GPIOIRQ")
            .Prompt("GPIO pin interrupts")
            .Help("Enable support for interrupting GPIO pins");

        if (KlGpioirq.Value)
        {
            KlPortaints = this.Config<bool>("KL_PORTAINTS")
                .Prompt("GPIOA interrupts")
                .Help("Enable support for 32 interrupts from GPIO port A pins");

            KlPortdints = this.Config<bool>("KL_PORTDINTS")
                .Prompt("GPIOD interrupts")
                .Help("Enable support for 32 interrupts from GPIO port D pins");
        }
    }
}

internal sealed class KlKinetisPeripheralSupportMenu : Menu
{
    public Config<bool> KlTrace { get; private set; } = null!;
    public Config<bool> KlFlexbus { get; private set; } = null!;
    public Config<bool> KlUart0 { get; private set; } = null!;
    public Config<bool> KlUart1 { get; private set; } = null!;
    public Config<bool> KlUart2 { get; private set; } = null!;
    public Config<bool> KlRngb { get; private set; } = null!;
    public Config<bool> KlFlexcan0 { get; private set; } = null!;
    public Config<bool> KlFlexcan1 { get; private set; } = null!;
    public Config<bool> KlSpi0 { get; private set; } = null!;
    public Config<bool> KlSpi1 { get; private set; } = null!;
    public Config<bool> KlSpi2 { get; private set; } = null!;
    public Config<bool> KlI2c0 { get; private set; } = null!;
    public Config<bool> KlI2c1 { get; private set; } = null!;
    public Config<bool> KlI2s { get; private set; } = null!;
    public Config<bool> KlDac0 { get; private set; } = null!;
    public Config<bool> KlDac1 { get; private set; } = null!;
    public Config<bool> KlAdc0 { get; private set; } = null!;
    public Config<bool> KlAdc1 { get; private set; } = null!;
    public Config<bool> KlCmp { get; private set; } = null!;
    public Config<bool> KlVref { get; private set; } = null!;
    public Config<bool> KlTpm0 { get; private set; } = null!;
    public Config<bool> KlTpm1 { get; private set; } = null!;
    public Config<bool> KlTpm2 { get; private set; } = null!;
    public Config<bool> KlLptimer { get; private set; } = null!;
    public Config<bool> KlRtc { get; private set; } = null!;
    public Config<bool> KlSlcd { get; private set; } = null!;
    public Config<bool> KlEwm { get; private set; } = null!;
    public Config<bool> KlCmt { get; private set; } = null!;
    public Config<bool> KlUsbotg { get; private set; } = null!;
    public Config<bool> KlUsbdcd { get; private set; } = null!;
    public Config<bool> KlLlwu { get; private set; } = null!;
    public Config<bool> KlTsi { get; private set; } = null!;
    public Config<bool> KlFtfl { get; private set; } = null!;
    public Config<bool> KlDma { get; private set; } = null!;
    public Config<bool> KlCrc { get; private set; } = null!;
    public Config<bool> KlPdb { get; private set; } = null!;
    public Config<bool> KlPit { get; private set; } = null!;

    internal KlKinetisPeripheralSupportMenu() : base("Kinetis Peripheral Support")
    {
        KlTrace = this.Config<bool>("KL_TRACE")
            .Prompt("Trace")
            .Default(false)
            .Help("Enable trace clocking on power up.");

        KlFlexbus = this.Config<bool>("KL_FLEXBUS")
            .Prompt("FlexBus")
            .Default(false)
            .Help("Enable flexbus clocking on power up.");

        KlUart0 = this.Config<bool>("KL_UART0")
            .Prompt("UART0")
            .Default(false)
            .Help("Support UART0");
        if (Symbols.KlUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
        }

        KlUart1 = this.Config<bool>("KL_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Support UART1");
        if (Symbols.KlUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }

        KlUart2 = this.Config<bool>("KL_UART2")
            .Prompt("UART2")
            .Default(false)
            .Help("Support UART2");
        if (Symbols.KlUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
        }

        if (Symbols.ArchFamilyK60.Value)
        {
            KlRngb = this.Config<bool>("KL_RNGB")
                .Prompt("Random number generator")
                .Default(false)
                .Help("Support the random number generator(K60 only)");
            if (Symbols.KlRngb.Value)
            {
                Symbols.ArchHaveRng.Value = true;
            }
        }

        KlFlexcan0 = this.Config<bool>("KL_FLEXCAN0")
            .Prompt("FlexCAN0")
            .Default(false)
            .Help("Support FlexCAN0");

        KlFlexcan1 = this.Config<bool>("KL_FLEXCAN1")
            .Prompt("FlexCAN1")
            .Default(false)
            .Help("Support FlexCAN1");

        KlSpi0 = this.Config<bool>("KL_SPI0")
            .Prompt("SPI0")
            .Default(false)
            .Help("Support SPI0");
        if (Symbols.KlSpi0.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.SpiExchange.Value = true;
        }

        KlSpi1 = this.Config<bool>("KL_SPI1")
            .Prompt("SPI1")
            .Default(false)
            .Help("Support SPI1");
        if (Symbols.KlSpi1.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.SpiExchange.Value = true;
        }

        KlSpi2 = this.Config<bool>("KL_SPI2")
            .Prompt("SPI2")
            .Default(false)
            .Help("Support SPI2");

        KlI2c0 = this.Config<bool>("KL_I2C0")
            .Prompt("I2C0")
            .Default(false)
            .Help("Support I2C0");

        KlI2c1 = this.Config<bool>("KL_I2C1")
            .Prompt("I2C1")
            .Default(false)
            .Help("Support I2C1");

        KlI2s = this.Config<bool>("KL_I2S")
            .Prompt("I2S")
            .Default(false)
            .Help("Support I2S");

        KlDac0 = this.Config<bool>("KL_DAC0")
            .Prompt("DAC0")
            .Default(false)
            .Help("Support DAC0");

        KlDac1 = this.Config<bool>("KL_DAC1")
            .Prompt("DAC1")
            .Default(false)
            .Help("Support DAC1");

        KlAdc0 = this.Config<bool>("KL_ADC0")
            .Prompt("ADC0")
            .Default(false)
            .Help("Support ADC0");

        KlAdc1 = this.Config<bool>("KL_ADC1")
            .Prompt("ADC1")
            .Default(false)
            .Help("Support ADC1");

        KlCmp = this.Config<bool>("KL_CMP")
            .Prompt("CMP")
            .Default(false)
            .Help("Support CMP");

        KlVref = this.Config<bool>("KL_VREF")
            .Prompt("VREF")
            .Default(false)
            .Help("Support VREF");

        KlTpm0 = this.Config<bool>("KL_TPM0")
            .Prompt("Timer/PWM Module 0")
            .Default(false)
            .Help("Support FlexTimer 0");

        KlTpm1 = this.Config<bool>("KL_TPM1")
            .Prompt("Timer/PWM Module 1")
            .Default(false)
            .Help("Support FlexTimer 1");

        KlTpm2 = this.Config<bool>("KL_TPM2")
            .Prompt("Timer/PWM Module 2")
            .Default(false)
            .Help("Support FlexTimer 2");

        KlLptimer = this.Config<bool>("KL_LPTIMER")
            .Prompt("Low power timer (LPTIMER)")
            .Default(false)
            .Help("Support the low power timer");

        KlRtc = this.Config<bool>("KL_RTC")
            .Prompt("RTC")
            .Default(false)
            .Help("Support RTC");

        if (Symbols.ArchFamilyK40.Value)
        {
            KlSlcd = this.Config<bool>("KL_SLCD")
                .Prompt("Segment LCD (SLCD)")
                .Default(false)
                .Help("Support the segment LCD (K40 only)");
        }

        KlEwm = this.Config<bool>("KL_EWM")
            .Prompt("External watchdog (WVM)")
            .Default(false)
            .Help("Support the external watchdog");

        KlCmt = this.Config<bool>("KL_CMT")
            .Prompt("Carrier modulator transmitter (CMT)")
            .Default(false)
            .Help("Support Carrier Modulator Transmitter");

        KlUsbotg = this.Config<bool>("KL_USBOTG")
            .Prompt("USB OTG")
            .Default(false)
            .Help("Support USB OTG (see also USBHOST and USBDEV)");

        KlUsbdcd = this.Config<bool>("KL_USBDCD")
            .Prompt("USB device controller")
            .Default(false)
            .Help("Support the USB Device Charger Detection module");

        KlLlwu = this.Config<bool>("KL_LLWU")
            .Prompt("Low leakage wake-up unit (LLWU)")
            .Default(false)
            .Help("Support the Low Leakage Wake-Up Unit");

        KlTsi = this.Config<bool>("KL_TSI")
            .Prompt("Touchscreen interface (TSI)")
            .Default(false)
            .Help("Support the touch screeen interface");

        KlFtfl = this.Config<bool>("KL_FTFL")
            .Prompt("FLASH (FTFL)")
            .Default(false)
            .Help("Support FLASH");

        KlDma = this.Config<bool>("KL_DMA")
            .Prompt("DMA")
            .Default(false)
            .Help("Support DMA");

        KlCrc = this.Config<bool>("KL_CRC")
            .Prompt("CRC")
            .Default(false)
            .Help("Support CRC");

        KlPdb = this.Config<bool>("KL_PDB")
            .Prompt("Programmable delay block (PDB)")
            .Default(false)
            .Help("Support the Programmable Delay Block");

        KlPit = this.Config<bool>("KL_PIT")
            .Prompt("Programmable interval timer (PIT)")
            .Default(false)
            .Help("Support Programmable Interval Timers");
    }
}
