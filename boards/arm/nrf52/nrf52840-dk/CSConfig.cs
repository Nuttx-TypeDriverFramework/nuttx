using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Nrf52.Nrf52840Dk;

internal sealed class Nrf52840DkMenu : Menu
{
    public Config<bool> Nrf52840dkHighpri { get; private set; } = null!;
    public Config<bool> Nrf52840dkBtnledsGpio { get; private set; } = null!;

    internal Nrf52840DkMenu()
    {
        if (Symbols.ArchBoardNrf52840Dk.Value)
        {
            Nrf52840dkHighpri = this.Config<bool>("NRF52840DK_HIGHPRI")
                .Prompt("High priority interrupt test")
                .Default(false);

            if (!Symbols.ArchLeds.Value && !Symbols.ArchButtons.Value && Symbols.GpioLowerHalf.Value && Symbols.DevGpio.Value)
            {
                Nrf52840dkBtnledsGpio = this.Config<bool>("NRF52840DK_BTNLEDS_GPIO")
                    .Prompt("Export board LEDS and BUTTONS as GPIO")
                    .Default(false)
                    .Help("Export board LEDS and buttons as GPIOs.");
            }
        }
    }
}
