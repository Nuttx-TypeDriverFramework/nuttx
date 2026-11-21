using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx1;

internal sealed class Imx1Menu : Menu
{
    public Imx1IMX1PeripheralSelectionMenu IMX1PeripheralSelection { get; private set; } = null!;
    public Config<Hex> RamNuttxentry { get; private set; } = null!;

    internal Imx1Menu()
    {
        if (Symbols.ArchChipImx1.Value)
        {
            IMX1PeripheralSelection = this.Add(new Imx1IMX1PeripheralSelectionMenu());

            RamNuttxentry = this.Config<Hex>("RAM_NUTTXENTRY")
                .Prompt("NuttX entry point")
                .Default(static () => RuleValue.From("0x01004000"))
                .Help("The virtual address of the NuttX entry point");
        }
    }
}

internal sealed class Imx1IMX1PeripheralSelectionMenu : Menu
{
    public Config<bool> Imx1Uart1 { get; private set; } = null!;
    public Config<bool> Imx1Uart2 { get; private set; } = null!;
    public Config<bool> Imx1Uart3 { get; private set; } = null!;
    public Config<bool> Imx1Spi1 { get; private set; } = null!;
    public Config<bool> Imx1Spi2 { get; private set; } = null!;

    internal Imx1IMX1PeripheralSelectionMenu() : base("iMX.1 Peripheral Selection")
    {
        Imx1Uart1 = this.Config<bool>("IMX1_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Imx1Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }

        Imx1Uart2 = this.Config<bool>("IMX1_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Imx1Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
        }

        Imx1Uart3 = this.Config<bool>("IMX1_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Imx1Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
        }

        Imx1Spi1 = this.Config<bool>("IMX1_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.Imx1Spi1.Value)
        {
            Symbols.Spi.Value = true;
        }

        Imx1Spi2 = this.Config<bool>("IMX1_SPI2")
            .Prompt("SPI2")
            .Default(false);
        if (Symbols.Imx1Spi2.Value)
        {
            Symbols.Spi.Value = true;
        }
    }
}
