using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr;

internal sealed class AvrMenu : Menu
{
    public enum AtmelAvrChipSelection { Atmega, At90usb, Avrdx, At32uc3, AvrCustom }
    public Choice<AtmelAvrChipSelection> SelectedAtmelAvrChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyAvr { get; private set; } = null!;
    public Config<bool> ArchFamilyAvr32 { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal AvrMenu()
    {
        if (Symbols.ArchAvr.Value)
        {
            SelectedAtmelAvrChipSelection = this.Choice<AtmelAvrChipSelection>(choice =>
            {
                choice.Prompt("Atmel AVR chip selection");
                choice.Default(AtmelAvrChipSelection.At32uc3);

                choice.Option(AtmelAvrChipSelection.Atmega, "ARCH_CHIP_ATMEGA", "ATMega family")
                    .Help("Atmel ATMega family of 8-bit AVRs.");
                if (choice.Is(AtmelAvrChipSelection.Atmega))
                {
                    Symbols.ArchFamilyAvr.Value = true;
                    Symbols.MmSmall.Value = true;
                }

                choice.Option(AtmelAvrChipSelection.At90usb, "ARCH_CHIP_AT90USB", "AT90USB family")
                    .Help("Atmel AT90USB family of 8-bit AVRs.");
                if (choice.Is(AtmelAvrChipSelection.At90usb))
                {
                    Symbols.ArchFamilyAvr.Value = true;
                    Symbols.MmSmall.Value = true;
                }

                choice.Option(AtmelAvrChipSelection.Avrdx, "ARCH_CHIP_AVRDX", "AVR 32/64/128 DA/DB core")
                    .Help("Atmel/Microchip AVR 32/64/128 DA/DB core family.");
                if (choice.Is(AtmelAvrChipSelection.Avrdx))
                {
                    Symbols.ArchFamilyAvr.Value = true;
                    Symbols.MmSmall.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.AvrHaveFlmap.Value = true;
                }

                choice.Option(AtmelAvrChipSelection.At32uc3, "ARCH_CHIP_AT32UC3", "AVR32 AT32UC3* family")
                    .Help("Atmel AT32UC3A/B/C family of 32-bit AVR32s.");
                if (choice.Is(AtmelAvrChipSelection.At32uc3))
                {
                    Symbols.ArchFamilyAvr32.Value = true;
                }

                choice.Option(AtmelAvrChipSelection.AvrCustom, "ARCH_CHIP_AVR_CUSTOM", "Custom AVR chip")
                    .Help("Select this option if there is no directory for the chip under arch/avr/src/.");
                if (choice.Is(AtmelAvrChipSelection.AvrCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchFamilyAvr = this.Config<bool>("ARCH_FAMILY_AVR")
                .Default(false);
            if (Symbols.ArchFamilyAvr.Value)
            {
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchLdst16BitNotAtomic.Value = true;
            }

            ArchFamilyAvr32 = this.Config<bool>("ARCH_FAMILY_AVR32")
                .Default(false);

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("avr", when: () => ArchFamilyAvr.Value)
                .Default("avr32", when: () => ArchFamilyAvr32.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("atmega", when: () => SelectedAtmelAvrChipSelection.Is(AtmelAvrChipSelection.Atmega))
                .Default("avrdx", when: () => SelectedAtmelAvrChipSelection.Is(AtmelAvrChipSelection.Avrdx))
                .Default("at90usb", when: () => SelectedAtmelAvrChipSelection.Is(AtmelAvrChipSelection.At90usb))
                .Default("at32uc3", when: () => SelectedAtmelAvrChipSelection.Is(AtmelAvrChipSelection.At32uc3));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Common.CommonMenu>();

            if (ArchFamilyAvr.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avr.AvrMenu>();

                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.At90usb.At90usbMenu>();

                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Atmega.AtmegaMenu>();

                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avrdx.AvrdxMenu>();
            }

            if (ArchFamilyAvr32.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.Avr32.Avr32Menu>();

                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.At32uc3.At32uc3Menu>();
            }
        }
    }
}
