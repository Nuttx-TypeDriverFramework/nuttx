using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.At32uc3;

internal sealed class At32uc3Menu : Menu
{
    public enum At32u3ProcessorSelection { At32uc3a0512, At32uc3b064, At32uc3b0128, At32uc3b0256, At32uc3b0512, At32uc3b164, At32uc3b1128, At32uc3b1256, At32uc3b1512 }
    public enum Usart0Function { Irda, Iso786, Man, Modem, Rs232, Rs485, Spi }
    public enum Usart1Function { Irda, Iso786, Man, Modem, Rs232, Rs485, Spi }
    public enum Usart2Function { Irda, Iso786, Man, Modem, Rs232, Rs485, Spi }
    public Choice<At32u3ProcessorSelection> SelectedAt32u3ProcessorSelection { get; private set; } = null!;
    public Config<bool> ArchChipAt32uc3a { get; private set; } = null!;
    public Config<bool> ArchChipAt32uc3b { get; private set; } = null!;
    public Config<bool> ArchChipAt32uc3b0 { get; private set; } = null!;
    public Config<bool> ArchChipAt32uc3b1 { get; private set; } = null!;
    public At32uc3At32u3PeripheralSelectionsMenu At32u3PeripheralSelections { get; private set; } = null!;
    public Choice<Usart0Function> SelectedUsart0Function { get; private set; } = null!;
    public Choice<Usart1Function> SelectedUsart1Function { get; private set; } = null!;
    public Choice<Usart2Function> SelectedUsart2Function { get; private set; } = null!;
    public Config<bool> Avr32Gpioirq { get; private set; } = null!;
    public Config<Hex> Avr32Gpioirqseta { get; private set; } = null!;
    public Config<Hex> Avr32Gpioirqsetb { get; private set; } = null!;

    internal At32uc3Menu()
    {
        if (Symbols.ArchChipAt32uc3.Value)
        {
            this.Comment("AT32U3 Configuration Options");

            SelectedAt32u3ProcessorSelection = this.Choice<At32u3ProcessorSelection>(choice =>
            {
                choice.Prompt("AT32U3 Processor Selection");
                choice.Default(At32u3ProcessorSelection.At32uc3b0256);

                choice.Option(At32u3ProcessorSelection.At32uc3a0512, "ARCH_CHIP_AT32UC3A0512", "AT32UC3A0512");
                if (choice.Is(At32u3ProcessorSelection.At32uc3a0512))
                {
                    Symbols.ArchChipAt32uc3a.Value = true;
                    Symbols.ArchChipAt32uc3a0.Raw = "y";
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b064, "ARCH_CHIP_AT32UC3B064", "AT32UC3B064");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b064))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b0.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b0128, "ARCH_CHIP_AT32UC3B0128", "AT32UC3B0128");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b0128))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b0.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b0256, "ARCH_CHIP_AT32UC3B0256", "AT32UC3B0256");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b0256))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b0.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b0512, "ARCH_CHIP_AT32UC3B0512", "AT32UC3B0512");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b0512))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b0.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b164, "ARCH_CHIP_AT32UC3B164", "AT32UC3B164");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b164))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b1.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b1128, "ARCH_CHIP_AT32UC3B1128", "AT32UC3B1128");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b1128))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b1.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b1256, "ARCH_CHIP_AT32UC3B1256", "AT32UC3B1256");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b1256))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b1.Value = true;
                }

                choice.Option(At32u3ProcessorSelection.At32uc3b1512, "ARCH_CHIP_AT32UC3B1512", "AT32UC3B1512");
                if (choice.Is(At32u3ProcessorSelection.At32uc3b1512))
                {
                    Symbols.ArchChipAt32uc3b.Value = true;
                    Symbols.ArchChipAt32uc3b1.Value = true;
                }
            });

            ArchChipAt32uc3a = this.Config<bool>("ARCH_CHIP_AT32UC3A")
                .Default(false);

            ArchChipAt32uc3b = this.Config<bool>("ARCH_CHIP_AT32UC3B")
                .Default(false);

            ArchChipAt32uc3b0 = this.Config<bool>("ARCH_CHIP_AT32UC3B0")
                .Default(false);

            ArchChipAt32uc3b1 = this.Config<bool>("ARCH_CHIP_AT32UC3B1")
                .Default(false);

            At32u3PeripheralSelections = this.Add(new At32uc3At32u3PeripheralSelectionsMenu());

            if (Symbols.Avr32Usart0.Value)
            {
                SelectedUsart0Function = this.Choice<Usart0Function>(choice =>
                {
                    choice.Prompt("USART0 Function");
                    choice.Default(Usart0Function.Rs232);

                    choice.Option(Usart0Function.Irda, "AVR32_USART0_IRDA", "USART0 is IRDA");

                    choice.Option(Usart0Function.Iso786, "AVR32_USART0_ISO786", "USART0 is ISO786");

                    choice.Option(Usart0Function.Man, "AVR32_USART0_MAN", "USART0 is Manchester");

                    choice.Option(Usart0Function.Modem, "AVR32_USART0_MODEM", "USART0 is Modem");

                    choice.Option(Usart0Function.Rs232, "AVR32_USART0_RS232", "USART0 is RS-232");
                    if (choice.Is(Usart0Function.Rs232))
                    {
                        Symbols.Usart0Serialdriver.Value = true;
                    }

                    choice.Option(Usart0Function.Rs485, "AVR32_USART0_RS485", "USART0 is RS-485");

                    choice.Option(Usart0Function.Spi, "AVR32_USART0_SPI", "USART0 is SPI");
                    if (choice.Is(Usart0Function.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });
            }

            if (Symbols.Avr32Usart1.Value)
            {
                SelectedUsart1Function = this.Choice<Usart1Function>(choice =>
                {
                    choice.Prompt("USART1 Function");
                    choice.Default(Usart1Function.Rs232);

                    choice.Option(Usart1Function.Irda, "AVR32_USART1_IRDA", "USART1 is IRDA");

                    choice.Option(Usart1Function.Iso786, "AVR32_USART1_ISO786", "USART1 is ISO786");

                    choice.Option(Usart1Function.Man, "AVR32_USART1_MAN", "USART1 is Manchester");

                    choice.Option(Usart1Function.Modem, "AVR32_USART1_MODEM", "USART1 is Modem");

                    choice.Option(Usart1Function.Rs232, "AVR32_USART1_RS232", "USART1 is RS-232");
                    if (choice.Is(Usart1Function.Rs232))
                    {
                        Symbols.Usart1Serialdriver.Value = true;
                    }

                    choice.Option(Usart1Function.Rs485, "AVR32_USART1_RS485", "USART1 is RS-485");

                    choice.Option(Usart1Function.Spi, "AVR32_USART1_SPI", "USART1 is SPI");
                    if (choice.Is(Usart1Function.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });
            }

            if (Symbols.Avr32Usart2.Value)
            {
                SelectedUsart2Function = this.Choice<Usart2Function>(choice =>
                {
                    choice.Prompt("USART2 Function");
                    choice.Default(Usart2Function.Rs232);

                    choice.Option(Usart2Function.Irda, "AVR32_USART2_IRDA", "USART2 is IRDA");

                    choice.Option(Usart2Function.Iso786, "AVR32_USART2_ISO786", "USART2 is ISO786");

                    choice.Option(Usart2Function.Man, "AVR32_USART2_MAN", "USART2 is Manchester");

                    choice.Option(Usart2Function.Modem, "AVR32_USART2_MODEM", "USART2 is Modem");

                    choice.Option(Usart2Function.Rs232, "AVR32_USART2_RS232", "USART2 is RS-232");
                    if (choice.Is(Usart2Function.Rs232))
                    {
                        Symbols.Usart2Serialdriver.Value = true;
                    }

                    choice.Option(Usart2Function.Rs485, "AVR32_USART2_RS485", "USART2 is RS-485");

                    choice.Option(Usart2Function.Spi, "AVR32_USART2_SPI", "USART2 is SPI");
                    if (choice.Is(Usart2Function.Spi))
                    {
                        Symbols.Spi.Value = true;
                    }
                });
            }

            Avr32Gpioirq = this.Config<bool>("AVR32_GPIOIRQ")
                .Prompt("GPIO IRQ support")
                .Default(false);

            if (Avr32Gpioirq.Value)
            {
                Avr32Gpioirqseta = this.Config<Hex>("AVR32_GPIOIRQSETA")
                    .Prompt("GPIO IRQ set A")
                    .Default(static () => RuleValue.From("0x0"));

                Avr32Gpioirqsetb = this.Config<Hex>("AVR32_GPIOIRQSETB")
                    .Prompt("GPIO IRQ set B")
                    .Default(static () => RuleValue.From("0x0"));
            }
        }
    }
}

internal sealed class At32uc3At32u3PeripheralSelectionsMenu : Menu
{
    public Config<bool> Avr32Usart0 { get; private set; } = null!;
    public Config<bool> Avr32Usart1 { get; private set; } = null!;
    public Config<bool> Avr32Usart2 { get; private set; } = null!;

    internal At32uc3At32u3PeripheralSelectionsMenu() : base("AT32U3 Peripheral Selections")
    {
        Avr32Usart0 = this.Config<bool>("AVR32_USART0")
            .Prompt("USART0")
            .Default(false);

        Avr32Usart1 = this.Config<bool>("AVR32_USART1")
            .Prompt("USART1")
            .Default(false);

        if (Symbols.ArchChipAt32uc3b0.Value)
        {
            Avr32Usart2 = this.Config<bool>("AVR32_USART2")
                .Prompt("USART2")
                .Default(false);
        }
    }
}
