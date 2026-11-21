using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32GpioMenu : Menu
{
    public Config<bool> Stm32GpioHavePortd { get; private set; } = null!;
    public Config<bool> Stm32GpioHavePorte { get; private set; } = null!;

    internal Stm32GpioMenu()
    {
        Stm32GpioHavePortd = this.Config<bool>("STM32_GPIO_HAVE_PORTD");

        Stm32GpioHavePorte = this.Config<bool>("STM32_GPIO_HAVE_PORTE");
    }
}
