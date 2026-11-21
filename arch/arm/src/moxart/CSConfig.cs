using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Moxart;

internal sealed class MoxartMenu : Menu
{
    public Config<Hex> UartMoxaModeReg { get; private set; } = null!;
    public Config<Hex> UartMoxaIrqStatusReg { get; private set; } = null!;
    public Config<int> UartMoxaSharedIrq { get; private set; } = null!;

    internal MoxartMenu()
    {
        this.Comment("MoxART Configuration Options");

        UartMoxaModeReg = this.Config<Hex>("UART_MOXA_MODE_REG")
            .Prompt("16550 UART mode register address")
            .Default(static () => RuleValue.From("0x982000E0"));

        UartMoxaIrqStatusReg = this.Config<Hex>("UART_MOXA_IRQ_STATUS_REG")
            .Prompt("16550 UART shared IRQ status register address")
            .Default(static () => RuleValue.From("0x982000C0"));

        UartMoxaSharedIrq = this.Config<int>("UART_MOXA_SHARED_IRQ")
            .Prompt("16550 UART shared IRQ number")
            .Default(31);
    }
}
