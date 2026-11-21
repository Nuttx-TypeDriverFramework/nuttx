using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Rk3399;

internal sealed class Rk3399Menu : Menu
{
    public Rk3399RockchipRk3399PeripheralSelectionMenu RockchipRk3399PeripheralSelection { get; private set; } = null!;

    internal Rk3399Menu()
    {
        if (Symbols.ArchChipRk3399.Value)
        {
            RockchipRk3399PeripheralSelection = this.Add(new Rk3399RockchipRk3399PeripheralSelectionMenu());
        }
    }
}

internal sealed class Rk3399RockchipRk3399PeripheralSelectionMenu : Menu
{
    public Config<bool> Rk3399Uart { get; private set; } = null!;
    public Config<bool> Rk3399Uart1 { get; private set; } = null!;
    public Config<bool> Rk3399Uart2 { get; private set; } = null!;
    public Config<bool> Rk3399Uart3 { get; private set; } = null!;
    public Config<bool> Rk3399Uart4 { get; private set; } = null!;

    internal Rk3399RockchipRk3399PeripheralSelectionMenu() : base("Rockchip RK3399 Peripheral Selection")
    {
        Rk3399Uart = this.Config<bool>("RK3399_UART")
            .Prompt("UART 0")
            .Default(false)
            .Help("Select to enable support for UART0.");
        if (Symbols.Rk3399Uart.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rk3399Uart1 = this.Config<bool>("RK3399_UART1")
            .Prompt("UART 1")
            .Default(false)
            .Help("Select to enable support for UART1.");
        if (Symbols.Rk3399Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rk3399Uart2 = this.Config<bool>("RK3399_UART2")
            .Prompt("UART 2")
            .Default(true)
            .Help("Select to enable support for UART2.");
        if (Symbols.Rk3399Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rk3399Uart3 = this.Config<bool>("RK3399_UART3")
            .Prompt("UART 3")
            .Default(false)
            .Help("Select to enable support for UART3.");
        if (Symbols.Rk3399Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Rk3399Uart4 = this.Config<bool>("RK3399_UART4")
            .Prompt("UART 4")
            .Default(false)
            .Help("Select to enable support for UART4.");
        if (Symbols.Rk3399Uart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
