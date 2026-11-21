using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.OlimexStm32P407;

internal sealed class OlimexStm32P407Menu : Menu
{
    public Config<int> Stm32Olimexp407Stacksize { get; private set; } = null!;
    public Config<int> Stm32Olimexp407Prio { get; private set; } = null!;
    public Config<bool> Stm32Olimexp407UextUsart3 { get; private set; } = null!;

    internal OlimexStm32P407Menu()
    {
        if (Symbols.ArchBoardOlimexStm32p407.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Stm32Olimexp407Stacksize = this.Config<int>("STM32_OLIMEXP407_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1024);
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32Olimexp407Prio = this.Config<int>("STM32_OLIMEXP407_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            Stm32Olimexp407UextUsart3 = this.Config<bool>("STM32_OLIMEXP407_UEXT_USART3")
                .Prompt("Enable UEXT USART3")
                .Default(false);
        }
    }
}
