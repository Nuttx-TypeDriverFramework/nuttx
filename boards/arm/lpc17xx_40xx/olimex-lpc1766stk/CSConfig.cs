using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.OlimexLpc1766stk;

internal sealed class OlimexLpc1766stkMenu : Menu
{
    public Config<int> Lpc1766stkUsbhostStacksize { get; private set; } = null!;
    public Config<int> Lpc1766stkUsbhostPrio { get; private set; } = null!;

    internal OlimexLpc1766stkMenu()
    {
        if (Symbols.ArchBoardLpc1766stk.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Lpc1766stkUsbhostStacksize = this.Config<int>("LPC1766STK_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1536, when: static () => Symbols.UsbhostHub.Value)
                    .Default(1024, when: static () => !Symbols.UsbhostHub.Value);
            }

            if (Symbols.Usbhost.Value)
            {
                Lpc1766stkUsbhostPrio = this.Config<int>("LPC1766STK_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }
        }
    }
}
