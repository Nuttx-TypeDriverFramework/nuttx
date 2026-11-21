using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.K210;

internal sealed class K210Menu : Menu
{
    public K210PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<int> K210CpuFreq { get; private set; } = null!;

    internal K210Menu()
    {
        this.Comment("K210 Configuration Options");

        PeripheralSupport = this.Add(new K210PeripheralSupportMenu());

        if (Symbols.ArchChipK210.Value)
        {
            K210CpuFreq = this.Config<int>("K210_CPU_FREQ")
                .Prompt("K210 CPU target frequency (Hz)")
                .Default(400000000)
                .Range(static () => RuleValue.From("40000000"), static () => RuleValue.From("600000000"))
                .Help("Set the K210 CPU target frequency in Hz.\nDefault is 400000000 (400 MHz).\nValid range: 40000000-600000000 Hz (40-600 MHz).");
        }
    }
}

internal sealed class K210PeripheralSupportMenu : Menu
{
    public Config<bool> K210HaveUart0 { get; private set; } = null!;
    public Config<bool> K210Uart0 { get; private set; } = null!;
    public Config<bool> K210Wdt { get; private set; } = null!;
    public Config<bool> K210Wdt0 { get; private set; } = null!;
    public Config<bool> K210Wdt1 { get; private set; } = null!;

    internal K210PeripheralSupportMenu() : base("K210 Peripheral Support")
    {
        K210HaveUart0 = this.Config<bool>("K210_HAVE_UART0")
            .Default(true);
        if (Symbols.K210HaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        K210Uart0 = this.Config<bool>("K210_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.K210Uart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.K210Uart.Raw = "y";
        }

        K210Wdt = this.Config<bool>("K210_WDT");
        if (Symbols.K210Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        K210Wdt0 = this.Config<bool>("K210_WDT0")
            .Prompt("WDT0")
            .Default(false);
        if (Symbols.K210Wdt0.Value)
        {
            Symbols.K210Wdt.Value = true;
        }

        K210Wdt1 = this.Config<bool>("K210_WDT1")
            .Prompt("WDT1")
            .Default(false);
        if (Symbols.K210Wdt1.Value)
        {
            Symbols.K210Wdt.Value = true;
        }
    }
}
