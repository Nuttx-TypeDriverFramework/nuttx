using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.A64;

internal sealed class A64Menu : Menu
{
    public A64AllwinnerA64PeripheralSelectionMenu AllwinnerA64PeripheralSelection { get; private set; } = null!;

    internal A64Menu()
    {
        if (Symbols.ArchChipA64.Value)
        {
            AllwinnerA64PeripheralSelection = this.Add(new A64AllwinnerA64PeripheralSelectionMenu());
        }
    }
}

internal sealed class A64AllwinnerA64PeripheralSelectionMenu : Menu
{
    public Config<bool> A64De { get; private set; } = null!;
    public Config<bool> A64MipiDsi { get; private set; } = null!;
    public Config<bool> A64Rsb { get; private set; } = null!;
    public Config<bool> A64Tcon0 { get; private set; } = null!;
    public Config<bool> A64Rtwi { get; private set; } = null!;
    public Config<bool> A64Twi0 { get; private set; } = null!;
    public Config<bool> A64Twi1 { get; private set; } = null!;
    public Config<bool> A64Twi2 { get; private set; } = null!;
    public Config<bool> A64Uart { get; private set; } = null!;
    public Config<bool> A64Uart1 { get; private set; } = null!;
    public Config<bool> A64Uart2 { get; private set; } = null!;
    public Config<bool> A64Uart3 { get; private set; } = null!;
    public Config<bool> A64Uart4 { get; private set; } = null!;

    internal A64AllwinnerA64PeripheralSelectionMenu() : base("Allwinner A64 Peripheral Selection")
    {
        A64De = this.Config<bool>("A64_DE")
            .Prompt("DE")
            .Default(false)
            .Help("Select to enable support for Display Engine 2.0.");
        if (Symbols.A64De.Value)
        {
            Symbols.A64Tcon0.Value = true;
        }

        A64MipiDsi = this.Config<bool>("A64_MIPI_DSI")
            .Prompt("MIPI DSI")
            .Default(false)
            .Help("Select to enable support for MIPI Display Serial Interface (DSI)\nand MIPI Display Physical Layer (D-PHY).");

        A64Rsb = this.Config<bool>("A64_RSB")
            .Prompt("RSB")
            .Default(false)
            .Help("Select to enable support for Reduced Serial Bus.");

        A64Tcon0 = this.Config<bool>("A64_TCON0")
            .Prompt("TCON0")
            .Default(false)
            .Help("Select to enable support for Timing Controller TCON0.");
        if (Symbols.A64Tcon0.Value)
        {
            Symbols.A64MipiDsi.Value = true;
        }

        A64Rtwi = this.Config<bool>("A64_RTWI")
            .Prompt("Two-wire Master Controller R")
            .Default(false)
            .Help("Select to enable support for R_TWI.");

        A64Twi0 = this.Config<bool>("A64_TWI0")
            .Prompt("Two-wire Master Controller 0")
            .Default(false)
            .Help("Select to enable support for TWI0.");

        A64Twi1 = this.Config<bool>("A64_TWI1")
            .Prompt("Two-wire Master Controller 1")
            .Default(false)
            .Help("Select to enable support for TWI1.");

        A64Twi2 = this.Config<bool>("A64_TWI2")
            .Prompt("Two-wire Master Controller 2")
            .Default(false)
            .Help("Select to enable support for TWI2.");

        A64Uart = this.Config<bool>("A64_UART")
            .Prompt("UART 0")
            .Default(false)
            .Help("Select to enable support for UART0.");
        if (Symbols.A64Uart.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A64Uart1 = this.Config<bool>("A64_UART1")
            .Prompt("UART 1")
            .Default(false)
            .Help("Select to enable support for UART1.");
        if (Symbols.A64Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A64Uart2 = this.Config<bool>("A64_UART2")
            .Prompt("UART 2")
            .Default(false)
            .Help("Select to enable support for UART2.");
        if (Symbols.A64Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A64Uart3 = this.Config<bool>("A64_UART3")
            .Prompt("UART 3")
            .Default(false)
            .Help("Select to enable support for UART3.");
        if (Symbols.A64Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A64Uart4 = this.Config<bool>("A64_UART4")
            .Prompt("UART 4")
            .Default(false)
            .Help("Select to enable support for UART4.");
        if (Symbols.A64Uart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
