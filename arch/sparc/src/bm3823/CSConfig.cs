using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.Bm3823;

internal sealed class Bm3823Menu : Menu
{
    public Bm3823PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Bm3823Menu()
    {
        if (Symbols.ArchChipBm3823.Value)
        {
            this.Comment("BM3823 Configuration Options");

            PeripheralSupport = this.Add(new Bm3823PeripheralSupportMenu());
        }
    }
}

internal sealed class Bm3823PeripheralSupportMenu : Menu
{
    public Config<bool> Bm3823Wdt { get; private set; } = null!;
    public Config<bool> Bm3823T1 { get; private set; } = null!;
    public Config<bool> Bm3823T2 { get; private set; } = null!;
    public Config<bool> Bm3823Uart1 { get; private set; } = null!;
    public Config<bool> Bm3823Uart2 { get; private set; } = null!;
    public Config<bool> Bm3823Uart3 { get; private set; } = null!;

    internal Bm3823PeripheralSupportMenu() : base("BM3823 Peripheral Support")
    {
        Bm3823Wdt = this.Config<bool>("BM3823_WDT")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);

        Bm3823T1 = this.Config<bool>("BM3823_T1")
            .Prompt("Timer 1 (T1)")
            .Default(false);

        Bm3823T2 = this.Config<bool>("BM3823_T2")
            .Prompt("Timer 2 (T2)")
            .Default(false);

        Bm3823Uart1 = this.Config<bool>("BM3823_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Bm3823Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bm3823Uart2 = this.Config<bool>("BM3823_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Bm3823Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bm3823Uart3 = this.Config<bool>("BM3823_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Bm3823Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}
