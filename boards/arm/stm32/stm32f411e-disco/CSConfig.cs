using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f411eDisco;

internal sealed class Stm32f411eDiscoMenu : Menu
{
    public Config<int> Stm32f411discoUsbhostStacksize { get; private set; } = null!;
    public Config<int> Stm32f411discoUsbhostPrio { get; private set; } = null!;

    internal Stm32f411eDiscoMenu()
    {
        if (Symbols.ArchBoardStm32f411eDisco.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Stm32f411discoUsbhostStacksize = this.Config<int>("STM32F411DISCO_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1024);
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f411discoUsbhostPrio = this.Config<int>("STM32F411DISCO_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }
        }
    }
}
