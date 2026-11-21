using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Atmega;

internal sealed class AtmegaMenu : Menu
{
    public enum AtmelATmegaChipSelection { Atmega128, Atmega1284p, Atmega2560 }
    public Choice<AtmelATmegaChipSelection> SelectedAtmelATmegaChipSelection { get; private set; } = null!;
    public AtmegaATMegaPeripheralSelectionsMenu ATMegaPeripheralSelections { get; private set; } = null!;

    internal AtmegaMenu()
    {
        if (Symbols.ArchChipAtmega.Value)
        {
            this.Comment("ATMega Configuration Options");

            SelectedAtmelATmegaChipSelection = this.Choice<AtmelATmegaChipSelection>(choice =>
            {
                choice.Prompt("Atmel ATmega chip selection");
                choice.Default(AtmelATmegaChipSelection.Atmega128);

                choice.Option(AtmelATmegaChipSelection.Atmega128, "ARCH_CHIP_ATMEGA128", "ATMega128")
                    .Help("Atmel ATMega128 8-bit AVR.");
                if (choice.Is(AtmelATmegaChipSelection.Atmega128))
                {
                    Symbols.AvrHasRampz.Value = true;
                }

                choice.Option(AtmelATmegaChipSelection.Atmega1284p, "ARCH_CHIP_ATMEGA1284P", "ATMega1284P")
                    .Help("Atmel ATMega1284P 8-bit AVR.");
                if (choice.Is(AtmelATmegaChipSelection.Atmega1284p))
                {
                    Symbols.AvrHasRampz.Value = true;
                }

                choice.Option(AtmelATmegaChipSelection.Atmega2560, "ARCH_CHIP_ATMEGA2560", "ATMega2560")
                    .Help("Atmel ATMega2560 8-bit AVR.");
                if (choice.Is(AtmelATmegaChipSelection.Atmega2560))
                {
                    Symbols.AvrHasRampz.Value = true;
                }
            });

            ATMegaPeripheralSelections = this.Add(new AtmegaATMegaPeripheralSelectionsMenu());
        }
    }
}

internal sealed class AtmegaATMegaPeripheralSelectionsMenu : Menu
{
    public Config<bool> AvrUsart0 { get; private set; } = null!;
    public Config<bool> AvrUsart1 { get; private set; } = null!;

    internal AtmegaATMegaPeripheralSelectionsMenu() : base("ATMega Peripheral Selections")
    {
        AvrUsart0 = this.Config<bool>("AVR_USART0")
            .Prompt("USART0");
        if (Symbols.AvrUsart0.Value)
        {
            Symbols.Usart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        AvrUsart1 = this.Config<bool>("AVR_USART1")
            .Prompt("USART1");
        if (Symbols.AvrUsart1.Value)
        {
            Symbols.Usart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
