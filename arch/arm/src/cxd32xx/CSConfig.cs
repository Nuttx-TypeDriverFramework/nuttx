using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Cxd32xx;

internal sealed class Cxd32xxMenu : Menu
{
    public Cxd32xxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Cxd32xxMenu()
    {
        PeripheralSupport = this.Add(new Cxd32xxPeripheralSupportMenu());
    }
}

internal sealed class Cxd32xxPeripheralSupportMenu : Menu
{
    public Config<bool> Cxd32Uart0 { get; private set; } = null!;

    internal Cxd32xxPeripheralSupportMenu() : base("Peripheral Support")
    {
        Cxd32Uart0 = this.Config<bool>("CXD32_UART0")
            .Prompt("UART0")
            .Default(true)
            .Help("UART0 must be used as console device at CXD32xx.");
        if (Symbols.Cxd32Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
