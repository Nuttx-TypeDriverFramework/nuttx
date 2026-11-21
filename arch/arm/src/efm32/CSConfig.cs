using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Efm32;

internal sealed class Efm32Menu : Menu
{
    public enum Efm32ChipSelection { Efm32tg840f32, Efm32g880f128, Efm32g890f128, Efm32gg332f1024, Efm32gg990f1024 }
    public enum Usart0Mode { Isuart, Isspi }
    public enum Usart1Mode { Isuart, Isspi }
    public enum Usart2Mode { Isuart, Isspi }
    public enum LeuartSerialConsole { Leuart0SerialConsole, Leuart1SerialConsole, NoLeuartSerialConsole }
    public Choice<Efm32ChipSelection> SelectedEfm32ChipSelection { get; private set; } = null!;
    public Config<bool> Efm32Efm32tg { get; private set; } = null!;
    public Config<bool> Efm32Efm32g { get; private set; } = null!;
    public Config<bool> Efm32Efm32gg { get; private set; } = null!;
    public Efm32PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> Efm32GpioIrq { get; private set; } = null!;
    public Config<bool> Efm32Leclock { get; private set; } = null!;
    public Config<int> Efm32DmaAltdsec { get; private set; } = null!;
    public Choice<Usart0Mode> SelectedUsart0Mode { get; private set; } = null!;
    public Choice<Usart1Mode> SelectedUsart1Mode { get; private set; } = null!;
    public Choice<Usart2Mode> SelectedUsart2Mode { get; private set; } = null!;
    public Choice<LeuartSerialConsole> SelectedLeuartSerialConsole { get; private set; } = null!;
    public Efm32Leuart0ConfigurationMenu Leuart0Configuration { get; private set; } = null!;
    public Efm32Leuart1ConfigurationMenu Leuart1Configuration { get; private set; } = null!;
    public Efm32SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Efm32UsbFsHostConfigurationMenu UsbFsHostConfiguration { get; private set; } = null!;
    public Config<bool> Efm32Timer0 { get; private set; } = null!;
    public Config<bool> Efm32Timer0Pwm { get; private set; } = null!;
    public Config<int> Efm32Timer0Channel { get; private set; } = null!;
    public Config<bool> Efm32Timer1 { get; private set; } = null!;
    public Config<bool> Efm32Timer1Pwm { get; private set; } = null!;
    public Config<int> Efm32Timer1Channel { get; private set; } = null!;
    public Config<bool> Efm32Timer2 { get; private set; } = null!;
    public Config<bool> Efm32Timer2Pwm { get; private set; } = null!;
    public Config<int> Efm32Timer2Channel { get; private set; } = null!;
    public Config<bool> Efm32Timer3 { get; private set; } = null!;
    public Config<bool> Efm32Timer3Pwm { get; private set; } = null!;
    public Config<int> Efm32Timer3Channel { get; private set; } = null!;
    public Config<bool> Efm32RtcBurtc { get; private set; } = null!;

    internal Efm32Menu()
    {
        if (Symbols.ArchChipEfm32.Value)
        {
            this.Comment("EFM32 Configuration Options");

            SelectedEfm32ChipSelection = this.Choice<Efm32ChipSelection>(choice =>
            {
                choice.Prompt("EFM32 Chip Selection");
                choice.Default(Efm32ChipSelection.Efm32tg840f32);

                choice.Option(Efm32ChipSelection.Efm32tg840f32, "ARCH_CHIP_EFM32TG840F32", "EFM32TG840F32")
                    .Help("This chip is a Tiny Gecko with 32 KB flash and 4 KB RAM in a QFN64\npackage");
                if (choice.Is(Efm32ChipSelection.Efm32tg840f32))
                {
                    Symbols.Efm32Efm32tg.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(Efm32ChipSelection.Efm32g880f128, "ARCH_CHIP_EFM32G880F128", "EFM32G880F128")
                    .Help("This chip is a Gecko with 128KiB flash and 16KiB RAM in a LQFP100\npackage");
                if (choice.Is(Efm32ChipSelection.Efm32g880f128))
                {
                    Symbols.Efm32Efm32g.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(Efm32ChipSelection.Efm32g890f128, "ARCH_CHIP_EFM32G890F128", "EFM32G890F128")
                    .Help("This chip is a Gecko with 128KiB flash and 16KiB RAM in a BGA112\npackage");
                if (choice.Is(Efm32ChipSelection.Efm32g890f128))
                {
                    Symbols.Efm32Efm32g.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(Efm32ChipSelection.Efm32gg332f1024, "ARCH_CHIP_EFM32GG332F1024", "EFM32GG332F1024")
                    .Help("This chip is a Giant Gecko with 1024KiB flash and 128KiB RAM in a\nQFP64 package.");
                if (choice.Is(Efm32ChipSelection.Efm32gg332f1024))
                {
                    Symbols.Efm32Efm32gg.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(Efm32ChipSelection.Efm32gg990f1024, "ARCH_CHIP_EFM32GG990F1024", "EFM32GG990F1024")
                    .Help("This chip is a Giant Gecko with 1024KiB flash and 128KiB RAM in a\nBGA112 package.");
                if (choice.Is(Efm32ChipSelection.Efm32gg990f1024))
                {
                    Symbols.Efm32Efm32gg.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }
            });

            Efm32Efm32tg = this.Config<bool>("EFM32_EFM32TG")
                .Default(false);

            Efm32Efm32g = this.Config<bool>("EFM32_EFM32G")
                .Default(false);
            if (Symbols.Efm32Efm32g.Value)
            {
                Symbols.Efm32HaveUsart2.Value = true;
                Symbols.Efm32HaveUart0.Value = true;
                Symbols.Efm32HaveLeuart1.Value = true;
            }

            Efm32Efm32gg = this.Config<bool>("EFM32_EFM32GG")
                .Default(false);
            if (Symbols.Efm32Efm32gg.Value)
            {
                Symbols.Efm32HaveUsart2.Value = true;
                Symbols.Efm32HaveUart0.Value = true;
                Symbols.Efm32HaveUart1.Value = true;
                Symbols.Efm32HaveLeuart1.Value = true;
                Symbols.Efm32HaveOtgfs.Value = true;
            }

            PeripheralSupport = this.Add(new Efm32PeripheralSupportMenu());

            Efm32GpioIrq = this.Config<bool>("EFM32_GPIO_IRQ")
                .Prompt("GPIO pin interrupts")
                .Help("Enable support for interrupting GPIO pins");

            Efm32Leclock = this.Config<bool>("EFM32_LECLOCK")
                .Prompt("Enable LE clocking (unconditionally)")
                .Default(false)
                .Help("Even you don't use core clock LE as source for LFA or LFB, to read\nare write any register not clocked by HFPERCLK or HFCORECLK,\nHFCORECLKLE should be enabled.");

            if (Symbols.Efm32Dma.Value)
            {
                if (Symbols.Experimental.Value)
                {
                    Efm32DmaAltdsec = this.Config<int>("EFM32_DMA_ALTDSEC")
                        .Prompt("Enable alternate descriptors")
                        .Default(8)
                        .Help("Enable support for alternate descriptors.  Not fully implemented.");
                }
            }

            if (Symbols.Efm32Usart0.Value)
            {
                SelectedUsart0Mode = this.Choice<Usart0Mode>(choice =>
                {
                    choice.Prompt("USART0 Mode");
                    choice.Default(Usart0Mode.Isuart);

                    choice.Option(Usart0Mode.Isuart, "EFM32_USART0_ISUART", "USART0 is a UART");
                    if (choice.Is(Usart0Mode.Isuart))
                    {
                        Symbols.Usart0Serialdriver.Value = true;
                        Symbols.Efm32UsartIsuart.Value = true;
                    }

                    choice.Option(Usart0Mode.Isspi, "EFM32_USART0_ISSPI", "USART0 is SPI");
                    if (choice.Is(Usart0Mode.Isspi))
                    {
                        Symbols.Efm32UsartIsspi.Value = true;
                    }
                });
            }

            if (Symbols.Efm32Usart1.Value)
            {
                SelectedUsart1Mode = this.Choice<Usart1Mode>(choice =>
                {
                    choice.Prompt("USART1 Mode");
                    choice.Default(Usart1Mode.Isuart);

                    choice.Option(Usart1Mode.Isuart, "EFM32_USART1_ISUART", "USART1 is a UART");
                    if (choice.Is(Usart1Mode.Isuart))
                    {
                        Symbols.Usart1Serialdriver.Value = true;
                        Symbols.Efm32UsartIsuart.Value = true;
                    }

                    choice.Option(Usart1Mode.Isspi, "EFM32_USART1_ISSPI", "USART1 is SPI");
                    if (choice.Is(Usart1Mode.Isspi))
                    {
                        Symbols.Efm32UsartIsspi.Value = true;
                    }
                });
            }

            if (Symbols.Efm32Usart2.Value)
            {
                SelectedUsart2Mode = this.Choice<Usart2Mode>(choice =>
                {
                    choice.Prompt("USART2 Mode");
                    choice.Default(Usart2Mode.Isuart);

                    choice.Option(Usart2Mode.Isuart, "EFM32_USART2_ISUART", "USART2 is a UART");
                    if (choice.Is(Usart2Mode.Isuart))
                    {
                        Symbols.Usart2Serialdriver.Value = true;
                        Symbols.Efm32UsartIsuart.Value = true;
                    }

                    choice.Option(Usart2Mode.Isspi, "EFM32_USART2_ISSPI", "USART2 is SPI");
                    if (choice.Is(Usart2Mode.Isspi))
                    {
                        Symbols.Efm32UsartIsspi.Value = true;
                    }
                });
            }

            if (Symbols.DevConsole.Value && Symbols.Efm32Leuart.Value)
            {
                SelectedLeuartSerialConsole = this.Choice<LeuartSerialConsole>(choice =>
                {
                    choice.Prompt("LEUART Serial Console");
                    choice.Default(LeuartSerialConsole.NoLeuartSerialConsole);

                    if (Symbols.Efm32Leuart0.Value)
                    {
                        if (Symbols.OtherSerialConsole.Value)
                        {
                            choice.Option(LeuartSerialConsole.Leuart0SerialConsole, "LEUART0_SERIAL_CONSOLE", "Use LEUART0 as the serial console")
                                .Help("Use the LEUART0 device as the serial console");
                        }
                    }

                    if (Symbols.Efm32Leuart1.Value)
                    {
                        if (Symbols.OtherSerialConsole.Value)
                        {
                            choice.Option(LeuartSerialConsole.Leuart1SerialConsole, "LEUART1_SERIAL_CONSOLE", "Use LEUART1 as the serial console")
                                .Help("Use the LEUART0 device as the serial console");
                        }
                    }

                    choice.Option(LeuartSerialConsole.NoLeuartSerialConsole, "NO_LEUART_SERIAL_CONSOLE", "No LEUART serial console")
                        .Help("No serial console OR some other serial device provides the serial console");
                });
            }

            if (Symbols.Efm32Leuart0.Value)
            {
                Leuart0Configuration = this.Add(new Efm32Leuart0ConfigurationMenu());
            }

            if (Symbols.Efm32Leuart1.Value)
            {
                Leuart1Configuration = this.Add(new Efm32Leuart1ConfigurationMenu());
            }

            if (Symbols.Efm32UsartIsspi.Value)
            {
                SpiConfiguration = this.Add(new Efm32SpiConfigurationMenu());
            }

            if (Symbols.Usbhost.Value && Symbols.Efm32Otgfs.Value)
            {
                UsbFsHostConfiguration = this.Add(new Efm32UsbFsHostConfigurationMenu());
            }

            if (Symbols.Efm32HaveTimer0.Raw)
            {
                Efm32Timer0 = this.Config<bool>("EFM32_TIMER0")
                    .Prompt("TIMER0")
                    .Default(false);
            }

            if (Symbols.Efm32Timer0.Value)
            {
                Efm32Timer0Pwm = this.Config<bool>("EFM32_TIMER0_PWM")
                    .Prompt("TIMER0 PWM")
                    .Default(false)
                    .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.\nIf EFM32_TIMER0 is defined then THIS following may also be defined\nto indicate that the timer is intended to be used for pulsed output\nmodulation.");
            }

            if (Efm32Timer0Pwm.Value)
            {
                Efm32Timer0Channel = this.Config<int>("EFM32_TIMER0_CHANNEL")
                    .Prompt("TIMER0 PWM Output Channel")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("If TIMER0 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,1,2}");
            }

            if (Symbols.Efm32HaveTimer1.Raw)
            {
                Efm32Timer1 = this.Config<bool>("EFM32_TIMER1")
                    .Prompt("TIMER1")
                    .Default(false);
            }

            if (Symbols.Efm32Timer1.Value)
            {
                Efm32Timer1Pwm = this.Config<bool>("EFM32_TIMER1_PWM")
                    .Prompt("TIMER1 PWM")
                    .Default(false)
                    .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.\nIf EFM32_TIMER1 is defined then THIS following may also be defined\nto indicate that the timer is intended to be used for pulsed output\nmodulation.");
            }

            if (Efm32Timer1Pwm.Value)
            {
                Efm32Timer1Channel = this.Config<int>("EFM32_TIMER1_CHANNEL")
                    .Prompt("TIMER1 PWM Output Channel")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("If TIMER1 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,1,2}");
            }

            if (Symbols.Efm32HaveTimer2.Raw)
            {
                Efm32Timer2 = this.Config<bool>("EFM32_TIMER2")
                    .Prompt("TIMER2")
                    .Default(false);
            }

            if (Symbols.Efm32Timer2.Value)
            {
                Efm32Timer2Pwm = this.Config<bool>("EFM32_TIMER2_PWM")
                    .Prompt("TIMER2 PWM")
                    .Default(false)
                    .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.\nIf EFM32_TIMER2 is defined then THIS following may also be defined\nto indicate that the timer is intended to be used for pulsed output\nmodulation.");
            }

            if (Efm32Timer2Pwm.Value)
            {
                Efm32Timer2Channel = this.Config<int>("EFM32_TIMER2_CHANNEL")
                    .Prompt("TIMER2 PWM Output Channel")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("If TIMER2 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,1,2}");
            }

            if (Symbols.Efm32HaveTimer3.Raw)
            {
                Efm32Timer3 = this.Config<bool>("EFM32_TIMER3")
                    .Prompt("TIMER3")
                    .Default(false);
            }

            if (Symbols.Efm32Timer3.Value)
            {
                Efm32Timer3Pwm = this.Config<bool>("EFM32_TIMER3_PWM")
                    .Prompt("TIMER3 PWM")
                    .Default(false)
                    .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.\nIf EFM32_TIMER3 is defined then THIS following may also be defined\nto indicate that the timer is intended to be used for pulsed output\nmodulation.");
            }

            if (Efm32Timer3Pwm.Value)
            {
                Efm32Timer3Channel = this.Config<int>("EFM32_TIMER3_CHANNEL")
                    .Prompt("TIMER3 PWM Output Channel")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("If TIMER3 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,1,2}");
            }

            Efm32RtcBurtc = this.Config<bool>("EFM32_RTC_BURTC")
                .Prompt("Use BURTC as RTC")
                .Default(false)
                .Help("Enable RTC with EFM32 BURTC");
        }
    }
}

internal sealed class Efm32PeripheralSupportMenu : Menu
{
    public Config<bool> Efm32HaveUsart2 { get; private set; } = null!;
    public Config<bool> Efm32HaveUart0 { get; private set; } = null!;
    public Config<bool> Efm32HaveUart1 { get; private set; } = null!;
    public Config<bool> Efm32HaveLeuart1 { get; private set; } = null!;
    public Config<bool> Efm32HaveOtgfs { get; private set; } = null!;
    public Config<bool> Efm32UsartIsuart { get; private set; } = null!;
    public Config<bool> Efm32UsartIsspi { get; private set; } = null!;
    public Config<bool> Efm32Uart { get; private set; } = null!;
    public Config<bool> Efm32Leuart { get; private set; } = null!;
    public Config<bool> Efm32Dma { get; private set; } = null!;
    public Config<bool> Efm32Rmu { get; private set; } = null!;
    public Config<bool> Efm32Flashprog { get; private set; } = null!;
    public Config<bool> Efm32RmuDebug { get; private set; } = null!;
    public Config<bool> Efm32I2c0 { get; private set; } = null!;
    public Config<bool> Efm32I2c1 { get; private set; } = null!;
    public Config<bool> Efm32Bitband { get; private set; } = null!;
    public Config<bool> Efm32Usart0 { get; private set; } = null!;
    public Config<bool> Efm32Usart1 { get; private set; } = null!;
    public Config<bool> Efm32Usart2 { get; private set; } = null!;
    public Config<bool> Efm32Uart0 { get; private set; } = null!;
    public Config<bool> Efm32Uart1 { get; private set; } = null!;
    public Config<bool> Efm32Leuart0 { get; private set; } = null!;
    public Config<bool> Efm32Leuart1 { get; private set; } = null!;
    public Config<bool> Efm32Otgfs { get; private set; } = null!;
    public Config<bool> Efm32Timer0 { get; private set; } = null!;
    public Config<bool> Efm32Timer1 { get; private set; } = null!;
    public Config<bool> Efm32Timer2 { get; private set; } = null!;
    public Config<bool> Efm32Timer3 { get; private set; } = null!;

    internal Efm32PeripheralSupportMenu() : base("EFM32 Peripheral Support")
    {
        Efm32HaveUsart2 = this.Config<bool>("EFM32_HAVE_USART2")
            .Default(false);

        Efm32HaveUart0 = this.Config<bool>("EFM32_HAVE_UART0")
            .Default(false);

        Efm32HaveUart1 = this.Config<bool>("EFM32_HAVE_UART1")
            .Default(false);

        Efm32HaveLeuart1 = this.Config<bool>("EFM32_HAVE_LEUART1")
            .Default(false);

        Efm32HaveOtgfs = this.Config<bool>("EFM32_HAVE_OTGFS")
            .Default(false);

        Efm32UsartIsuart = this.Config<bool>("EFM32_USART_ISUART")
            .Default(false);

        Efm32UsartIsspi = this.Config<bool>("EFM32_USART_ISSPI")
            .Default(false);

        Efm32Uart = this.Config<bool>("EFM32_UART")
            .Default(false);

        Efm32Leuart = this.Config<bool>("EFM32_LEUART")
            .Default(false);
        if (Symbols.Efm32Leuart.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        Efm32Dma = this.Config<bool>("EFM32_DMA")
            .Prompt("DMA")
            .Default(false);
        if (Symbols.Efm32Dma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Efm32Rmu = this.Config<bool>("EFM32_RMU")
            .Prompt("Reset Management Unit (RMU)")
            .Default(false);

        Efm32Flashprog = this.Config<bool>("EFM32_FLASHPROG")
            .Prompt("Enable Erase/Write flash function (MSC)")
            .Default(false);
        if (Symbols.Efm32Flashprog.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
            Symbols.ArchHaveRamfuncs.Value = true;
        }

        if (Efm32Rmu.Value && Symbols.DebugFeatures.Value)
        {
            Efm32RmuDebug = this.Config<bool>("EFM32_RMU_DEBUG")
                .Prompt("Reset Management Unit (RMU) DEBUG")
                .Default(false);
        }

        Efm32I2c0 = this.Config<bool>("EFM32_I2C0")
            .Prompt("I2C0")
            .Default(false);

        Efm32I2c1 = this.Config<bool>("EFM32_I2C1")
            .Prompt("I2C1")
            .Default(false);

        Efm32Bitband = this.Config<bool>("EFM32_BITBAND")
            .Prompt("BITBAND")
            .Default(false);

        Efm32Usart0 = this.Config<bool>("EFM32_USART0")
            .Prompt("USART0")
            .Default(false);
        if (Symbols.Efm32Usart0.Value)
        {
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Efm32Usart1 = this.Config<bool>("EFM32_USART1")
            .Prompt("USART1")
            .Default(false);
        if (Symbols.Efm32Usart1.Value)
        {
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Efm32HaveUsart2.Value)
        {
            Efm32Usart2 = this.Config<bool>("EFM32_USART2")
                .Prompt("USART2")
                .Default(false);
            if (Symbols.Efm32Usart2.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        Efm32Uart0 = this.Config<bool>("EFM32_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Efm32Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.Efm32Uart.Value = true;
        }

        Efm32Uart1 = this.Config<bool>("EFM32_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Efm32Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.Efm32Uart.Value = true;
        }

        Efm32Leuart0 = this.Config<bool>("EFM32_LEUART0")
            .Prompt("Low energy UART0")
            .Default(false);
        if (Symbols.Efm32Leuart0.Value)
        {
            Symbols.OtherUartSerialdriver.Value = true;
            Symbols.Efm32Leuart.Value = true;
        }

        if (Efm32HaveLeuart1.Value)
        {
            Efm32Leuart1 = this.Config<bool>("EFM32_LEUART1")
                .Prompt("Low energy UART1")
                .Default(false);
            if (Symbols.Efm32Leuart1.Value)
            {
                Symbols.OtherUartSerialdriver.Value = true;
                Symbols.Efm32Leuart.Value = true;
            }
        }

        if (Efm32HaveOtgfs.Value && Symbols.Experimental.Value)
        {
            Efm32Otgfs = this.Config<bool>("EFM32_OTGFS")
                .Prompt("USB Full-Speed OTG")
                .Default(false);
            if (Symbols.Efm32Otgfs.Value)
            {
                if (Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        Efm32Timer0 = this.Config<bool>("EFM32_TIMER0")
            .Prompt("TIMER0")
            .Default(false);
        if (Symbols.Efm32Timer0.Value)
        {
            Symbols.ArchHaveTimer0.Raw = "y";
            Symbols.Efm32Timer.Raw = "y";
        }

        Efm32Timer1 = this.Config<bool>("EFM32_TIMER1")
            .Prompt("TIMER1")
            .Default(false);
        if (Symbols.Efm32Timer1.Value)
        {
            Symbols.ArchHaveTimer1.Raw = "y";
            Symbols.Efm32Timer.Raw = "y";
        }

        Efm32Timer2 = this.Config<bool>("EFM32_TIMER2")
            .Prompt("TIMER2")
            .Default(false);
        if (Symbols.Efm32Timer2.Value)
        {
            Symbols.ArchHaveTimer2.Raw = "y";
            Symbols.Efm32Timer.Raw = "y";
        }

        Efm32Timer3 = this.Config<bool>("EFM32_TIMER3")
            .Prompt("TIMER3")
            .Default(false);
        if (Symbols.Efm32Timer3.Value)
        {
            Symbols.ArchHaveTimer3.Raw = "y";
            Symbols.Efm32Timer.Raw = "y";
        }
    }
}

internal sealed class Efm32Leuart0ConfigurationMenu : Menu
{
    public Config<int> Leuart0Rxbufsize { get; private set; } = null!;
    public Config<int> Leuart0Txbufsize { get; private set; } = null!;
    public Config<int> Leuart0Baud { get; private set; } = null!;
    public Config<int> Leuart0Bits { get; private set; } = null!;
    public Config<int> Leuart0Parity { get; private set; } = null!;
    public Config<int> Leuart02stop { get; private set; } = null!;

    internal Efm32Leuart0ConfigurationMenu() : base("LEUART0 Configuration")
    {
        Leuart0Rxbufsize = this.Config<int>("LEUART0_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Leuart0Txbufsize = this.Config<int>("LEUART0_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Leuart0Baud = this.Config<int>("LEUART0_BAUD")
            .Prompt("BAUD rate")
            .Default(2400)
            .Help("The configured BAUD of the UART.");

        Leuart0Bits = this.Config<int>("LEUART0_BITS")
            .Prompt("Character size")
            .Default(8)
            .Range(static () => RuleValue.From("8"), static () => RuleValue.From("9"))
            .Help("The number of bits.  Must be either 8 or 9.");

        Leuart0Parity = this.Config<int>("LEUART0_PARITY")
            .Prompt("Parity setting")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Leuart02stop = this.Config<int>("LEUART0_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("1=Two stop bits");
    }
}

internal sealed class Efm32Leuart1ConfigurationMenu : Menu
{
    public Config<int> Leuart1Rxbufsize { get; private set; } = null!;
    public Config<int> Leuart1Txbufsize { get; private set; } = null!;
    public Config<int> Leuart1Baud { get; private set; } = null!;
    public Config<int> Leuart1Bits { get; private set; } = null!;
    public Config<int> Leuart1Parity { get; private set; } = null!;
    public Config<int> Leuart12stop { get; private set; } = null!;

    internal Efm32Leuart1ConfigurationMenu() : base("LEUART1 Configuration")
    {
        Leuart1Rxbufsize = this.Config<int>("LEUART1_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(64)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Leuart1Txbufsize = this.Config<int>("LEUART1_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(64)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        Leuart1Baud = this.Config<int>("LEUART1_BAUD")
            .Prompt("BAUD rate")
            .Default(2400)
            .Help("The configured BAUD of the UART.");

        Leuart1Bits = this.Config<int>("LEUART1_BITS")
            .Prompt("Character size")
            .Default(8)
            .Range(static () => RuleValue.From("8"), static () => RuleValue.From("9"))
            .Help("The number of bits.  Must be either 8 or 9.");

        Leuart1Parity = this.Config<int>("LEUART1_PARITY")
            .Prompt("Parity setting")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Default(0)
            .Help("0=no parity, 1=odd parity, 2=even parity");

        Leuart12stop = this.Config<int>("LEUART1_2STOP")
            .Prompt("use 2 stop bits")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("1=Two stop bits");
    }
}

internal sealed class Efm32SpiConfigurationMenu : Menu
{
    public Config<bool> Efm32SpiDma { get; private set; } = null!;
    public Config<int> Efm32SpiDmaTimeoNsec { get; private set; } = null!;
    public Config<int> Efm32SpiDmaMinsize { get; private set; } = null!;

    internal Efm32SpiConfigurationMenu() : base("SPI Configuration")
    {
        if (Symbols.Efm32Dma.Value)
        {
            Efm32SpiDma = this.Config<bool>("EFM32_SPI_DMA")
                .Prompt("SPI DMA support")
                .Default(false)
                .Help("Select to enable DMA SPI transfers");
        }

        if (Efm32SpiDma.Value)
        {
            Efm32SpiDmaTimeoNsec = this.Config<int>("EFM32_SPI_DMA_TIMEO_NSEC")
                .Prompt("Per word timeout (nsec)")
                .Default(500)
                .Help("A timeout will be be used to detect hung DMA transfers.  The timeout\nwill vary as a function of the number of words transferred.  This\nvalue provides the per-word timeout value in nanoseconds.");

            Efm32SpiDmaMinsize = this.Config<int>("EFM32_SPI_DMA_MINSIZE")
                .Prompt("Minimum DMA size")
                .Default(16)
                .Help("DMA is particularly helpful for the case of large SPI transfers.\nSmaller SPI transfer may be more efficiently performed without DMA.\nThis option determines a threshold:  For transfers of this size and\nbelow, DMA will not be used.  A value of zero will force all DMA-\nbased transfers.");
        }
    }
}

internal sealed class Efm32UsbFsHostConfigurationMenu : Menu
{
    public Config<int> Efm32OtgfsRxfifoSize { get; private set; } = null!;
    public Config<int> Efm32OtgfsNptxfifoSize { get; private set; } = null!;
    public Config<int> Efm32OtgfsPtxfifoSize { get; private set; } = null!;
    public Config<int> Efm32OtgfsDescsize { get; private set; } = null!;
    public Config<bool> Efm32OtgfsSofintr { get; private set; } = null!;

    internal Efm32UsbFsHostConfigurationMenu() : base("USB FS Host Configuration")
    {
        Efm32OtgfsRxfifoSize = this.Config<int>("EFM32_OTGFS_RXFIFO_SIZE")
            .Prompt("Rx Packet Size")
            .Default(128)
            .Help("Size of the RX FIFO in 32-bit words. Default 128 (512 bytes)");

        Efm32OtgfsNptxfifoSize = this.Config<int>("EFM32_OTGFS_NPTXFIFO_SIZE")
            .Prompt("Non-periodic Tx FIFO Size")
            .Default(96)
            .Help("Size of the non-periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Efm32OtgfsPtxfifoSize = this.Config<int>("EFM32_OTGFS_PTXFIFO_SIZE")
            .Prompt("Periodic Tx FIFO size")
            .Default(128)
            .Help("Size of the periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        Efm32OtgfsDescsize = this.Config<int>("EFM32_OTGFS_DESCSIZE")
            .Prompt("Descriptor Size")
            .Default(128)
            .Help("Maximum size to allocate for descriptor memory descriptor.  Default: 128");

        Efm32OtgfsSofintr = this.Config<bool>("EFM32_OTGFS_SOFINTR")
            .Prompt("Enable SOF interrupts")
            .Default(false)
            .Help("Enable SOF interrupts.  Why would you ever want to do that?");
    }
}
