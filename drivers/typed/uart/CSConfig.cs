using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Uart;

internal sealed class UartMenu : Menu
{
    public Config<bool> OsUart { get; private set; } = null!;

    internal UartMenu()
    {
        OsUart = this.Config<bool>("OS_UART")
            .Default(false);
    }
}
