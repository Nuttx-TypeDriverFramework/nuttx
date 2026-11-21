using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avrdx;

internal sealed class AvrdxMenu : Menu
{
    public enum AtmelAvrDaDbChipSelection { Avr128da28, Avr128da64, Avr128db64 }
    public enum InternalHighFrequencyOscillatorClockSpeed { Value1mhz, Value2mhz, Value3mhz, Value4mhz, Value8mhz, Value12mhz, Value16mhz, Value20mhz, Value24mhz }
    public Config<bool> AvrHaveUsart2 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart4 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart5 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart1Alt1 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart2Alt1 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart3Alt1 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart4Alt1 { get; private set; } = null!;
    public Config<bool> AvrHaveUsart5Alt1 { get; private set; } = null!;
    public Config<bool> AvrHasPortb { get; private set; } = null!;
    public Config<bool> AvrHasPorte { get; private set; } = null!;
    public Config<bool> AvrHasPortg { get; private set; } = null!;
    public Config<bool> AvrHaveTwi0Alt1 { get; private set; } = null!;
    public Config<bool> AvrHaveTwi1 { get; private set; } = null!;
    public Config<bool> AvrHaveTwi1Alt1 { get; private set; } = null!;
    public Choice<AtmelAvrDaDbChipSelection> SelectedAtmelAvrDaDbChipSelection { get; private set; } = null!;
    public Config<bool> AvrAvrdxGpioIsrMux { get; private set; } = null!;
    public AvrdxAvrDaDbPeripheralSelectionsMenu AvrDaDbPeripheralSelections { get; private set; } = null!;
    public Choice<InternalHighFrequencyOscillatorClockSpeed> SelectedInternalHighFrequencyOscillatorClockSpeed { get; private set; } = null!;
    public Config<int> AvrdxHfoClockFreq { get; private set; } = null!;
    public Config<bool> AvrdxArchUdelay { get; private set; } = null!;
    public Config<bool> AvrdxArchUdelayNoExtclk { get; private set; } = null!;
    public Config<bool> AvrdxArchUdelayNoOsc32k { get; private set; } = null!;

    internal AvrdxMenu()
    {
        if (Symbols.ArchChipAvrdx.Value)
        {
            this.Comment("AVR DA/DB Configuration Options");

            AvrHaveUsart2 = this.Config<bool>("AVR_HAVE_USART_2")
                .Default(false)
                .Help("Chip has USART 2 (and also 0 and 1)");

            AvrHaveUsart4 = this.Config<bool>("AVR_HAVE_USART_4")
                .Default(false)
                .Help("Chip has USART 4 (and also 3)");

            AvrHaveUsart5 = this.Config<bool>("AVR_HAVE_USART_5")
                .Default(false)
                .Help("Chip has USART 5");

            AvrHaveUsart1Alt1 = this.Config<bool>("AVR_HAVE_USART1_ALT1")
                .Default(false)
                .Help("Chip has alternate pin position for USART 1");

            AvrHaveUsart2Alt1 = this.Config<bool>("AVR_HAVE_USART2_ALT1")
                .Default(false)
                .Help("Chip has alternate pin position for USART 2");

            AvrHaveUsart3Alt1 = this.Config<bool>("AVR_HAVE_USART3_ALT1")
                .Default(false)
                .Help("Chip has alternate pin position for USART 3");

            AvrHaveUsart4Alt1 = this.Config<bool>("AVR_HAVE_USART4_ALT1")
                .Default(false)
                .Help("Chip has alternate pin position for USART 4");

            AvrHaveUsart5Alt1 = this.Config<bool>("AVR_HAVE_USART5_ALT1")
                .Default(false)
                .Help("Chip has alternate pin position for USART 5");

            AvrHasPortb = this.Config<bool>("AVR_HAS_PORTB")
                .Default(false);

            AvrHasPorte = this.Config<bool>("AVR_HAS_PORTE")
                .Default(false);

            AvrHasPortg = this.Config<bool>("AVR_HAS_PORTG")
                .Default(false);

            AvrHaveTwi0Alt1 = this.Config<bool>("AVR_HAVE_TWI0_ALT1")
                .Default(false)
                .Help("Chip has alternate pin configuration 1 for TWI0");

            AvrHaveTwi1 = this.Config<bool>("AVR_HAVE_TWI1")
                .Default(false);

            AvrHaveTwi1Alt1 = this.Config<bool>("AVR_HAVE_TWI1_ALT1")
                .Default(false)
                .Help("Chip has alternate pin configuration 1 for TW1");

            SelectedAtmelAvrDaDbChipSelection = this.Choice<AtmelAvrDaDbChipSelection>(choice =>
            {
                choice.Prompt("Atmel AVR DA/DB chip selection");
                choice.Default(AtmelAvrDaDbChipSelection.Avr128da28);

                choice.Option(AtmelAvrDaDbChipSelection.Avr128da28, "ARCH_CHIP_AVR128DA28", "AVR128DA28")
                    .Help("Atmel AVR128DA28 8-bit AVR.");
                if (choice.Is(AtmelAvrDaDbChipSelection.Avr128da28))
                {
                    Symbols.AvrHasRampz.Value = true;
                    Symbols.AvrHaveUsart2.Value = true;
                }

                choice.Option(AtmelAvrDaDbChipSelection.Avr128da64, "ARCH_CHIP_AVR128DA64", "AVR128DA64")
                    .Help("Atmel AVR128DA64 8-bit AVR.");
                if (choice.Is(AtmelAvrDaDbChipSelection.Avr128da64))
                {
                    Symbols.AvrHasRampz.Value = true;
                    Symbols.AvrHaveUsart2.Value = true;
                    Symbols.AvrHaveUsart1Alt1.Value = true;
                    Symbols.AvrHaveUsart2Alt1.Value = true;
                    Symbols.AvrHaveUsart4.Value = true;
                    Symbols.AvrHaveUsart3Alt1.Value = true;
                    Symbols.AvrHaveUsart4Alt1.Value = true;
                    Symbols.AvrHaveUsart5.Value = true;
                    Symbols.AvrHaveUsart5Alt1.Value = true;
                    Symbols.AvrHasPortb.Value = true;
                    Symbols.AvrHasPorte.Value = true;
                    Symbols.AvrHasPortg.Value = true;
                    Symbols.AvrHaveTwi0Alt1.Value = true;
                    Symbols.AvrHaveTwi1.Value = true;
                    Symbols.AvrHaveTwi1Alt1.Value = true;
                }

                choice.Option(AtmelAvrDaDbChipSelection.Avr128db64, "ARCH_CHIP_AVR128DB64", "AVR128DB64")
                    .Help("Atmel AVR128DB64 8-bit AVR.");
                if (choice.Is(AtmelAvrDaDbChipSelection.Avr128db64))
                {
                    Symbols.AvrHasRampz.Value = true;
                    Symbols.AvrHaveUsart2.Value = true;
                    Symbols.AvrHaveUsart1Alt1.Value = true;
                    Symbols.AvrHaveUsart2Alt1.Value = true;
                    Symbols.AvrHaveUsart4.Value = true;
                    Symbols.AvrHaveUsart3Alt1.Value = true;
                    Symbols.AvrHaveUsart4Alt1.Value = true;
                    Symbols.AvrHaveUsart5.Value = true;
                    Symbols.AvrHaveUsart5Alt1.Value = true;
                    Symbols.AvrHasPortb.Value = true;
                    Symbols.AvrHasPorte.Value = true;
                    Symbols.AvrHasPortg.Value = true;
                    Symbols.AvrHaveTwi0Alt1.Value = true;
                    Symbols.AvrHaveTwi1.Value = true;
                    Symbols.AvrHaveTwi1Alt1.Value = true;
                }
            });

            AvrAvrdxGpioIsrMux = this.Config<bool>("AVR_AVRDX_GPIO_ISR_MUX")
                .Prompt("GPIO ISR multiplexer")
                .Default(false)
                .Help("Compile ISR multiplexer code for GPIO. It can be used\ninstead of direct call of irq_attach when multiple\nusers (eg. drivers) want to use the same interrupt\nvector with different pins on the same port.\n\nSay Y if your board needs this.");

            AvrDaDbPeripheralSelections = this.Add(new AvrdxAvrDaDbPeripheralSelectionsMenu());

            SelectedInternalHighFrequencyOscillatorClockSpeed = this.Choice<InternalHighFrequencyOscillatorClockSpeed>(choice =>
            {
                choice.Prompt("Internal High-Frequency Oscillator clock speed");
                choice.Default(InternalHighFrequencyOscillatorClockSpeed.Value24mhz);

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value1mhz, "AVRDX_HFO_CLOCK_1MHZ", "1MHz")
                    .Help("Internal oscillator set to 1MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value2mhz, "AVRDX_HFO_CLOCK_2MHZ", "2MHz")
                    .Help("Internal oscillator set to 2MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value3mhz, "AVRDX_HFO_CLOCK_3MHZ", "3MHz")
                    .Help("Internal oscillator set to 3MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value4mhz, "AVRDX_HFO_CLOCK_4MHZ", "4MHz")
                    .Help("Internal oscillator set to 4MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value8mhz, "AVRDX_HFO_CLOCK_8MHZ", "8MHz")
                    .Help("Internal oscillator set to 8MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value12mhz, "AVRDX_HFO_CLOCK_12MHZ", "12MHz")
                    .Help("Internal oscillator set to 12MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value16mhz, "AVRDX_HFO_CLOCK_16MHZ", "16MHz")
                    .Help("Internal oscillator set to 16MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value20mhz, "AVRDX_HFO_CLOCK_20MHZ", "20MHz")
                    .Help("Internal oscillator set to 20MHz");

                choice.Option(InternalHighFrequencyOscillatorClockSpeed.Value24mhz, "AVRDX_HFO_CLOCK_24MHZ", "24MHz")
                    .Help("Internal oscillator set to 24MHz");
            });

            AvrdxHfoClockFreq = this.Config<int>("AVRDX_HFO_CLOCK_FREQ")
                .Default(1000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value1mhz))
                .Default(2000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value2mhz))
                .Default(3000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value3mhz))
                .Default(4000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value4mhz))
                .Default(8000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value8mhz))
                .Default(12000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value12mhz))
                .Default(16000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value16mhz))
                .Default(20000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value20mhz))
                .Default(24000000, when: () => SelectedInternalHighFrequencyOscillatorClockSpeed.Is(InternalHighFrequencyOscillatorClockSpeed.Value24mhz));

            AvrdxArchUdelay = this.Config<bool>("AVRDX_ARCH_UDELAY")
                .Prompt("Use AVR DA/DB implementation of up_udelay")
                .Default(true)
                .Help("This option enables architecture-specific implementation\nof up_udelay.\n\nThe implementation is still a busy wait that runs a loop\nas many times as needed for requested delay period. It is\n\"dynamic\" meaning that it calculates number of loops needed\nfrom current CPU frequency.\n\nIf disabled, BOARD_LOOPSPERMSEC needs to be configured.");
            if (Symbols.AvrdxArchUdelay.Value)
            {
                Symbols.ArchHaveUdelay.Value = true;
            }

            if (AvrdxArchUdelay.Value)
            {
                AvrdxArchUdelayNoExtclk = this.Config<bool>("AVRDX_ARCH_UDELAY_NO_EXTCLK")
                    .Prompt("External clock is not supported in up_udelay")
                    .Default(true)
                    .Help("Selecting this option indicates that the board does not use\nexternal clock source (EXTCLK setting in CLKCTRL.MCLKCTRLA.)\n\nThe implementation of up_udelay is able to determine CPU\nclock frequency of the other sources but not this one.\nIf external clock is in use, the implementation needs to fall\nback to the value of BOARD_LOOPSPERMSEC which must\nbe specified.\n\nIf external clock is not in use (and this option is set),\nBOARD_LOOPSPERMSEC must be set to its default value of -1.\n\nNote that this option does not apply to the XOSC32K setting.\nWe are able to determine CPU clock frequency rather easily\nwhen driven by external 32.768 kHz crystal oscillator.\n\nAlso note that if this option is enabled and the board uses\nexternal clock (EXTCLK), up_udelay will fail and wait for\nmaximum amount of time.\n\nSay Y if your board does not use external clock.");
                if (Symbols.AvrdxArchUdelayNoExtclk.Value)
                {
                    Symbols.ArchHaveDynamicUdelay.Value = true;
                }
            }

            if (AvrdxArchUdelay.Value)
            {
                AvrdxArchUdelayNoOsc32k = this.Config<bool>("AVRDX_ARCH_UDELAY_NO_OSC32K")
                    .Prompt("32.768kHz oscillator is not supported in up_udelay")
                    .Default(true)
                    .Help("Selecting this option indicates that the board does not use\neither of OSC32K and XOSC32K settings in CLKCTRL.MCLKCTRLA.\nIn other words - neither source of 32.768kHz clock is used.\n\nIf this is set, the implementation of up_udelay will skip\nsupport for these frequencies to save flash space. Note that\nif one of these clock sources is used anyway, up_udelay\nwill fail and wait for maximum amount of time.\n\nSay Y if your board does not use 32.768kHz clock.");
            }
        }
    }
}

internal sealed class AvrdxAvrDaDbPeripheralSelectionsMenu : Menu
{
    public enum AvrUsart0Mux { Default, Alt, None }
    public enum AvrUsart1Mux { Default, Alt, None }
    public enum AvrUsart2Mux { Default, Alt, None }
    public enum AvrUsart3Mux { Default, Alt, None }
    public enum AvrUsart4Mux { Default, Alt, None }
    public enum AvrUsart5Mux { Default, Alt, None }
    public enum AvrTwi0Alt { Alt0, Alt1, Alt2 }
    public enum AvrTwi0Mode { Std, Fast, Fastplus }
    public enum AvrTwi0Sdahold { Off, Value50ns, Value300ns, Value500ns }
    public enum AvrTwi1Alt { Alt0, Alt1, Alt2 }
    public enum AvrTwi1Mode { Std, Fast, Fastplus }
    public enum AvrTwi1Sdahold { Off, Value50ns, Value300ns, Value500ns }
    public Config<bool> AvrUsart0 { get; private set; } = null!;
    public Choice<AvrUsart0Mux> SelectedAvrUsart0Mux { get; private set; } = null!;
    public Config<bool> AvrUsart1 { get; private set; } = null!;
    public Choice<AvrUsart1Mux> SelectedAvrUsart1Mux { get; private set; } = null!;
    public Config<bool> AvrUsart2 { get; private set; } = null!;
    public Choice<AvrUsart2Mux> SelectedAvrUsart2Mux { get; private set; } = null!;
    public Config<bool> AvrUsart3 { get; private set; } = null!;
    public Choice<AvrUsart3Mux> SelectedAvrUsart3Mux { get; private set; } = null!;
    public Config<bool> AvrUsart4 { get; private set; } = null!;
    public Choice<AvrUsart4Mux> SelectedAvrUsart4Mux { get; private set; } = null!;
    public Config<bool> AvrUsart5 { get; private set; } = null!;
    public Choice<AvrUsart5Mux> SelectedAvrUsart5Mux { get; private set; } = null!;
    public Config<bool> AvrTwi0 { get; private set; } = null!;
    public Choice<AvrTwi0Alt> SelectedAvrTwi0Alt { get; private set; } = null!;
    public Choice<AvrTwi0Mode> SelectedAvrTwi0Mode { get; private set; } = null!;
    public Choice<AvrTwi0Sdahold> SelectedAvrTwi0Sdahold { get; private set; } = null!;
    public Config<bool> AvrTwi1 { get; private set; } = null!;
    public Choice<AvrTwi1Alt> SelectedAvrTwi1Alt { get; private set; } = null!;
    public Choice<AvrTwi1Mode> SelectedAvrTwi1Mode { get; private set; } = null!;
    public Choice<AvrTwi1Sdahold> SelectedAvrTwi1Sdahold { get; private set; } = null!;
    public Config<bool> AvrTwiQcen { get; private set; } = null!;
    public Config<bool> AvrTwiForbidNostart { get; private set; } = null!;

    internal AvrdxAvrDaDbPeripheralSelectionsMenu() : base("AVR DA/DB Peripheral Selections")
    {
        if (Symbols.AvrHaveUsart2.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart0 = this.Config<bool>("AVR_USART0")
                    .Prompt("Enable serial driver for USART0")
                    .Help("Enable serial driver on USART0");
                if (Symbols.AvrUsart0.Value)
                {
                    Symbols.Usart0Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart0.Value)
        {
            SelectedAvrUsart0Mux = this.Choice<AvrUsart0Mux>("AVR_USART0_MUX", choice =>
            {
                choice.Prompt("USART0 pin selection");
                choice.Default(AvrUsart0Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART0 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart0Mux.Default, "AVR_USART0_DEFAULT", "Default USART0 pinout");

                choice.Option(AvrUsart0Mux.Alt, "AVR_USART0_ALT", "Alternate USART0 pinout")
                    .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");

                choice.Option(AvrUsart0Mux.None, "AVR_USART0_NONE", "Not connected");
            });
        }

        if (Symbols.AvrHaveUsart2.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart1 = this.Config<bool>("AVR_USART1")
                    .Prompt("Enable serial driver for USART1")
                    .Help("Enable serial driver on USART1");
                if (Symbols.AvrUsart1.Value)
                {
                    Symbols.Usart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart1.Value)
        {
            SelectedAvrUsart1Mux = this.Choice<AvrUsart1Mux>("AVR_USART1_MUX", choice =>
            {
                choice.Prompt("USART1 pin selection");
                choice.Default(AvrUsart1Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART1 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart1Mux.Default, "AVR_USART1_DEFAULT", "Default USART1 pinout");

                if (Symbols.AvrHaveUsart1Alt1.Value)
                {
                    choice.Option(AvrUsart1Mux.Alt, "AVR_USART1_ALT", "Alternate USART1 pinout")
                        .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");
                }

                choice.Option(AvrUsart1Mux.None, "AVR_USART1_NONE", "Not connected");
            });
        }

        if (Symbols.AvrHaveUsart2.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart2 = this.Config<bool>("AVR_USART2")
                    .Prompt("Enable serial driver for USART2")
                    .Help("Enable serial driver on USART2");
                if (Symbols.AvrUsart2.Value)
                {
                    Symbols.Usart2Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart2.Value)
        {
            SelectedAvrUsart2Mux = this.Choice<AvrUsart2Mux>("AVR_USART2_MUX", choice =>
            {
                choice.Prompt("USART2 pin selection");
                choice.Default(AvrUsart2Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART2 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart2Mux.Default, "AVR_USART2_DEFAULT", "Default USART2 pinout");

                if (Symbols.AvrHaveUsart2Alt1.Value)
                {
                    choice.Option(AvrUsart2Mux.Alt, "AVR_USART2_ALT", "Alternate USART2 pinout")
                        .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");
                }

                choice.Option(AvrUsart2Mux.None, "AVR_USART2_NONE", "Not connected");
            });
        }

        if (Symbols.AvrHaveUsart4.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart3 = this.Config<bool>("AVR_USART3")
                    .Prompt("Enable serial driver for USART3")
                    .Help("Enable serial driver on USART3");
                if (Symbols.AvrUsart3.Value)
                {
                    Symbols.Usart3Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart3.Value)
        {
            SelectedAvrUsart3Mux = this.Choice<AvrUsart3Mux>("AVR_USART3_MUX", choice =>
            {
                choice.Prompt("USART3 pin selection");
                choice.Default(AvrUsart3Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART3 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart3Mux.Default, "AVR_USART3_DEFAULT", "Default USART3 pinout");

                if (Symbols.AvrHaveUsart3Alt1.Value)
                {
                    choice.Option(AvrUsart3Mux.Alt, "AVR_USART3_ALT", "Alternate USART3 pinout")
                        .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");
                }

                choice.Option(AvrUsart3Mux.None, "AVR_USART3_NONE", "Not connected");
            });
        }

        if (Symbols.AvrHaveUsart4.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart4 = this.Config<bool>("AVR_USART4")
                    .Prompt("Enable serial driver for USART4")
                    .Help("Enable serial driver on USART1");
                if (Symbols.AvrUsart4.Value)
                {
                    Symbols.Usart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart4.Value)
        {
            SelectedAvrUsart4Mux = this.Choice<AvrUsart4Mux>("AVR_USART4_MUX", choice =>
            {
                choice.Prompt("USART4 pin selection");
                choice.Default(AvrUsart4Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART4 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart4Mux.Default, "AVR_USART4_DEFAULT", "Default USART4 pinout");

                if (Symbols.AvrHaveUsart4Alt1.Value)
                {
                    choice.Option(AvrUsart4Mux.Alt, "AVR_USART4_ALT", "Alternate USART4 pinout")
                        .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");
                }

                choice.Option(AvrUsart4Mux.None, "AVR_USART4_NONE", "Not connected");
            });
        }

        if (Symbols.AvrHaveUsart5.Value)
        {
            if (Symbols.Serial.Value)
            {
                AvrUsart5 = this.Config<bool>("AVR_USART5")
                    .Prompt("Enable serial driver for USART5")
                    .Help("Enable serial driver on USART5");
                if (Symbols.AvrUsart5.Value)
                {
                    Symbols.Usart5Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            }
        }

        if (AvrUsart5.Value)
        {
            SelectedAvrUsart5Mux = this.Choice<AvrUsart5Mux>("AVR_USART5_MUX", choice =>
            {
                choice.Prompt("USART5 pin selection");
                choice.Default(AvrUsart5Mux.Default);
                choice.Help("Select which I/O pins will be driven by USART5 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrUsart5Mux.Default, "AVR_USART5_DEFAULT", "Default USART5 pinout");

                if (Symbols.AvrHaveUsart5Alt1.Value)
                {
                    choice.Option(AvrUsart5Mux.Alt, "AVR_USART5_ALT", "Alternate USART5 pinout")
                        .Help("Board is wired to use alternative I/O pins,\n4-5 instead of 0-1 for TxD/RxD");
                }

                choice.Option(AvrUsart5Mux.None, "AVR_USART5_NONE", "Not connected");
            });
        }

        if (Symbols.I2c.Value)
        {
            AvrTwi0 = this.Config<bool>("AVR_TWI0")
                .Prompt("Enable TWI (I2C) driver for interface 0")
                .Help("Enable driver for TWI0");
        }

        if (AvrTwi0.Value)
        {
            SelectedAvrTwi0Alt = this.Choice<AvrTwi0Alt>("AVR_TWI0_ALT", choice =>
            {
                choice.Prompt("TWI0 pin selection");
                choice.Default(AvrTwi0Alt.Alt0);
                choice.Help("Select which I/O pins will be driven by TWI0 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrTwi0Alt.Alt0, "AVR_TWI0_ALT0", "Default TWI0 pinout");

                if (Symbols.AvrHaveTwi0Alt1.Value)
                {
                    choice.Option(AvrTwi0Alt.Alt1, "AVR_TWI0_ALT1", "Alternate TWI0 pinout 1");
                }

                choice.Option(AvrTwi0Alt.Alt2, "AVR_TWI0_ALT2", "Alternate TWI0 pinout 2");
            });
        }

        if (AvrTwi0.Value)
        {
            SelectedAvrTwi0Mode = this.Choice<AvrTwi0Mode>("AVR_TWI0_MODE", choice =>
            {
                choice.Prompt("TWI0 mode selection");
                choice.Default(AvrTwi0Mode.Std);
                choice.Help("Select TWI0 operating mode.");

                choice.Option(AvrTwi0Mode.Std, "AVR_TWI0_MODE_STD", "Standard mode");

                choice.Option(AvrTwi0Mode.Fast, "AVR_TWI0_MODE_FAST", "Fast mode");

                choice.Option(AvrTwi0Mode.Fastplus, "AVR_TWI0_MODE_FASTPLUS", "Fast plus mode");
            });
        }

        if (AvrTwi0.Value)
        {
            SelectedAvrTwi0Sdahold = this.Choice<AvrTwi0Sdahold>("AVR_TWI0_SDAHOLD", choice =>
            {
                choice.Prompt("SDA hold time selection");
                choice.Default(AvrTwi0Sdahold.Off);
                choice.Help("Select TWI0 SDA hold time. Refer to Electrical Characteristics\nin chip documentation for details");

                choice.Option(AvrTwi0Sdahold.Off, "AVR_TWI0_SDAHOLD_OFF", "Hold time OFF");

                choice.Option(AvrTwi0Sdahold.Value50ns, "AVR_TWI0_SDAHOLD_50NS", "50ns (short)");

                choice.Option(AvrTwi0Sdahold.Value300ns, "AVR_TWI0_SDAHOLD_300NS", "300ns (meets SMBus 2.0 specs under typical conditions)");

                choice.Option(AvrTwi0Sdahold.Value500ns, "AVR_TWI0_SDAHOLD_500NS", "500ns (meets SMBus 2.0 specs across all corners)");
            });
        }

        if (Symbols.I2c.Value)
        {
            if (Symbols.AvrHaveTwi1.Value)
            {
                AvrTwi1 = this.Config<bool>("AVR_TWI1")
                    .Prompt("Enable TWI (I2C) driver for interface 1")
                    .Help("Enable driver for TWI0");
            }
        }

        if (AvrTwi1.Value)
        {
            SelectedAvrTwi1Alt = this.Choice<AvrTwi1Alt>("AVR_TWI1_ALT", choice =>
            {
                choice.Prompt("TWI0 pin selection");
                choice.Default(AvrTwi1Alt.Alt0);
                choice.Help("Select which I/O pins will be driven by TWI1 interface.\nRefer to I/O Multiplexing and Port Multiplexer sections\nin chip documentation for specifics.");

                choice.Option(AvrTwi1Alt.Alt0, "AVR_TWI1_ALT0", "Default TWI1 pinout");

                if (Symbols.AvrHaveTwi1Alt1.Value)
                {
                    choice.Option(AvrTwi1Alt.Alt1, "AVR_TWI1_ALT1", "Alternate TWI1 pinout 1");
                }

                choice.Option(AvrTwi1Alt.Alt2, "AVR_TWI1_ALT2", "Alternate TWI1 pinout 2");
            });
        }

        if (AvrTwi1.Value)
        {
            SelectedAvrTwi1Mode = this.Choice<AvrTwi1Mode>("AVR_TWI1_MODE", choice =>
            {
                choice.Prompt("TWI1 mode selection");
                choice.Default(AvrTwi1Mode.Std);
                choice.Help("Select TWI1 operating mode.");

                choice.Option(AvrTwi1Mode.Std, "AVR_TWI1_MODE_STD", "Standard mode");

                choice.Option(AvrTwi1Mode.Fast, "AVR_TWI1_MODE_FAST", "Fast mode");

                choice.Option(AvrTwi1Mode.Fastplus, "AVR_TWI1_MODE_FASTPLUS", "Fast plus mode");
            });
        }

        if (AvrTwi1.Value)
        {
            SelectedAvrTwi1Sdahold = this.Choice<AvrTwi1Sdahold>("AVR_TWI1_SDAHOLD", choice =>
            {
                choice.Prompt("SDA hold time selection");
                choice.Default(AvrTwi1Sdahold.Off);
                choice.Help("Select TWI1 SDA hold time. Refer to Electrical Characteristics\nin chip documentation for details.");

                choice.Option(AvrTwi1Sdahold.Off, "AVR_TWI1_SDAHOLD_OFF", "Hold time OFF");

                choice.Option(AvrTwi1Sdahold.Value50ns, "AVR_TWI1_SDAHOLD_50NS", "50ns (short)");

                choice.Option(AvrTwi1Sdahold.Value300ns, "AVR_TWI1_SDAHOLD_300NS", "300ns (meets SMBus 2.0 specs under typical conditions)");

                choice.Option(AvrTwi1Sdahold.Value500ns, "AVR_TWI1_SDAHOLD_500NS", "500ns (meets SMBus 2.0 specs across all corners)");
            });
        }

        if (AvrTwi0.Value || AvrTwi1.Value)
        {
            AvrTwiQcen = this.Config<bool>("AVR_TWI_QCEN")
                .Prompt("Quick command enabled")
                .Default(static () => Symbols.False.Raw)
                .Help("Enable Quick Command mode. In this mode, messages with\nzero-length data are interpreted as SMBus quick commands\nwhich use R/non-W bit as a single bit of data transmitted\n(written) to the target device.\n\nIf not enabled, attempt to transmit message with zero-length\nis an error rejected with EINVAL.");

            AvrTwiForbidNostart = this.Config<bool>("AVR_TWI_FORBID_NOSTART")
                .Prompt("Forbid I2C NOSTART to save flash space")
                .Default(static () => Symbols.False.Raw)
                .Help("NuttX I2C message can be submitted with a flag that indicates\nthat the caller does want that message processed without\nissuing start condition on the BUS (presumably with previous\nmessage set to not issue STOP nor REPEATED START condition.)\n\nSince not many drivers require this, it is possible to exclude\nsupport for this flag from the build. Any I2C device driver\nthat attempt to submit such message will receive EINVAL.\n\nIf you know that your system's drivers do not use I2C_M_NOSTART,\nyou can enable this option to save around 120 bytes of flash space.");
        }
    }
}
