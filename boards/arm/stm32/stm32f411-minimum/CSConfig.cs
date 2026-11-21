using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411Minimum;

internal sealed class Stm32f411MinimumMenu : Menu
{
    public enum SelectGpioPortForClockPin { Porta, Portb }
    public enum SelectGpioPortForDataPin { Porta, Portb }
    public Config<int> Stm32f411minimumUsbhostStacksize { get; private set; } = null!;
    public Config<int> Stm32f411minimumUsbhostPrio { get; private set; } = null!;
    public Config<bool> Stm32f411minimumFlash { get; private set; } = null!;
    public Config<int> Stm32f411minimumFlashMinor { get; private set; } = null!;
    public Config<bool> Stm32f411minimumHx711 { get; private set; } = null!;
    public Choice<SelectGpioPortForClockPin> SelectedSelectGpioPortForClockPin { get; private set; } = null!;
    public Config<int> Stm32f411minimumHx711ClkPin { get; private set; } = null!;
    public Choice<SelectGpioPortForDataPin> SelectedSelectGpioPortForDataPin { get; private set; } = null!;
    public Config<int> Stm32f411minimumHx711DataPin { get; private set; } = null!;
    public Config<bool> Stm32f411minimumGpio { get; private set; } = null!;

    internal Stm32f411MinimumMenu()
    {
        if (Symbols.ArchBoardStm32f411Minimum.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Stm32f411minimumUsbhostStacksize = this.Config<int>("STM32F411MINIMUM_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1024);
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f411minimumUsbhostPrio = this.Config<int>("STM32F411MINIMUM_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            Stm32f411minimumFlash = this.Config<bool>("STM32F411MINIMUM_FLASH")
                .Prompt("MTD driver for external 8Mbyte W25Q64FV FLASH on SPI1")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Stm32f411minimumFlash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdW25.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.Stm32Spi1.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (Stm32f411minimumFlash.Value)
            {
                Stm32f411minimumFlashMinor = this.Config<int>("STM32F411MINIMUM_FLASH_MINOR")
                    .Prompt("Minor number for the FLASH /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the FLASH MTD /dev entry");
            }

            Stm32f411minimumHx711 = this.Config<bool>("STM32F411MINIMUM_HX711", isMenu: true)
                .Prompt("Enable hx711 scale sensor")
                .Default(false);
            if (Symbols.Stm32f411minimumHx711.Value)
            {
                Symbols.AdcHx711.Value = true;
            }

            if (Stm32f411minimumHx711.Value)
            {
                SelectedSelectGpioPortForClockPin = this.Choice<SelectGpioPortForClockPin>(choice =>
                {
                    choice.Prompt("Select GPIO port for clock pin");
                    choice.Default(SelectGpioPortForClockPin.Porta);

                    choice.Option(SelectGpioPortForClockPin.Porta, "STM32F411MINIMUM_HX711_CLK_PORTA", "Port A");

                    choice.Option(SelectGpioPortForClockPin.Portb, "STM32F411MINIMUM_HX711_CLK_PORTB", "Port B");
                });

                Stm32f411minimumHx711ClkPin = this.Config<int>("STM32F411MINIMUM_HX711_CLK_PIN")
                    .Prompt("Select GPIO pin number for clock pin")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));

                SelectedSelectGpioPortForDataPin = this.Choice<SelectGpioPortForDataPin>(choice =>
                {
                    choice.Prompt("Select GPIO port for data pin");
                    choice.Default(SelectGpioPortForDataPin.Porta);

                    choice.Option(SelectGpioPortForDataPin.Porta, "STM32F411MINIMUM_HX711_DATA_PORTA", "Port A");

                    choice.Option(SelectGpioPortForDataPin.Portb, "STM32F411MINIMUM_HX711_DATA_PORTB", "Port B");
                });

                Stm32f411minimumHx711DataPin = this.Config<int>("STM32F411MINIMUM_HX711_DATA_PIN")
                    .Prompt("Select GPIO pin number for data pin")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
            }

            Stm32f411minimumGpio = this.Config<bool>("STM32F411MINIMUM_GPIO", isMenu: true)
                .Prompt("enable gpio subsystem");
            if (Symbols.Stm32f411minimumGpio.Value)
            {
                Symbols.DevGpio.Value = true;
            }

            if (Stm32f411minimumGpio.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411Minimum.Stm32f411MinimumGpioMenu>();
            }
        }
    }
}
