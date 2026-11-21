using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.Src.At90usb;

internal sealed class At90usbMenu : Menu
{
    public enum AtmelATmegaChipSelection { At90usb646, At90usb647, At90usb1286, At90usb1287 }
    public Choice<AtmelATmegaChipSelection> SelectedAtmelATmegaChipSelection { get; private set; } = null!;
    public At90usbPeripheralSelectionsMenu PeripheralSelections { get; private set; } = null!;
    public Config<bool> AvrGpioirq { get; private set; } = null!;

    internal At90usbMenu()
    {
        if (Symbols.ArchChipAt90usb.Value)
        {
            this.Comment("AT90USB Configuration Options");

            SelectedAtmelATmegaChipSelection = this.Choice<AtmelATmegaChipSelection>(choice =>
            {
                choice.Prompt("Atmel ATmega chip selection");
                choice.Default(AtmelATmegaChipSelection.At90usb646);

                choice.Option(AtmelATmegaChipSelection.At90usb646, "ARCH_CHIP_AT90USB646", "AT90USB646")
                    .Help("Atmel AT90USB646 8-bit AVR.");

                choice.Option(AtmelATmegaChipSelection.At90usb647, "ARCH_CHIP_AT90USB647", "AT90USB647")
                    .Help("Atmel AT90USB647 8-bit AVR.");

                choice.Option(AtmelATmegaChipSelection.At90usb1286, "ARCH_CHIP_AT90USB1286", "AT90USB1286")
                    .Help("Atmel AT90USB1286 8-bit AVR.");

                choice.Option(AtmelATmegaChipSelection.At90usb1287, "ARCH_CHIP_AT90USB1287", "AT90USB1287")
                    .Help("Atmel AT90USB1287 8-bit AVR.");
            });

            PeripheralSelections = this.Add(new At90usbPeripheralSelectionsMenu());

            AvrGpioirq = this.Config<bool>("AVR_GPIOIRQ")
                .Prompt("GPIO pin interrupts")
                .Default(false)
                .Help("Enable support for interrupting GPIO pins");
        }
    }
}

internal sealed class At90usbPeripheralSelectionsMenu : Menu
{
    public Config<bool> AvrSpi { get; private set; } = null!;
    public Config<bool> AvrUsart1 { get; private set; } = null!;
    public Config<bool> AvrUsbdev { get; private set; } = null!;
    public Config<bool> AvrWdt { get; private set; } = null!;

    internal At90usbPeripheralSelectionsMenu() : base("AT90USB Peripheral Selections")
    {
        AvrSpi = this.Config<bool>("AVR_SPI")
            .Prompt("SPI")
            .Default(false);

        AvrUsart1 = this.Config<bool>("AVR_USART1")
            .Prompt("USART1")
            .Default(false);
        if (Symbols.AvrUsart1.Value)
        {
            Symbols.Usart1Serialdriver.Value = true;
        }

        AvrUsbdev = this.Config<bool>("AVR_USBDEV")
            .Prompt("USB device")
            .Default(false);

        AvrWdt = this.Config<bool>("AVR_WDT")
            .Prompt("Watchdog")
            .Default(false);
    }
}
