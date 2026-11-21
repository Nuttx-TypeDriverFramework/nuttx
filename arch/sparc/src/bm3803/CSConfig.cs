using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.Bm3803;

internal sealed class Bm3803Menu : Menu
{
    public Bm3803PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> Bm3803Gpioirq { get; private set; } = null!;
    public Config<bool> Bm3803GpioirqPort4 { get; private set; } = null!;
    public Config<bool> Bm3803GpioirqPort5 { get; private set; } = null!;
    public Config<bool> Bm3803GpioirqPort6 { get; private set; } = null!;
    public Config<bool> Bm3803GpioirqPort7 { get; private set; } = null!;
    public Bm3803TimerConfigurationMenu TimerConfiguration { get; private set; } = null!;

    internal Bm3803Menu()
    {
        if (Symbols.ArchChipBm3803.Value)
        {
            this.Comment("BM3803 Configuration Options");

            PeripheralSupport = this.Add(new Bm3803PeripheralSupportMenu());

            Bm3803Gpioirq = this.Config<bool>("BM3803_GPIOIRQ", isMenu: true)
                .Prompt("GPIO Interrupt Support")
                .Default(false)
                .Help("Build in support for interrupts based on GPIO inputs from IOPorts");

            if (Bm3803Gpioirq.Value)
            {
                Bm3803GpioirqPort4 = this.Config<bool>("BM3803_GPIOIRQ_PORT4")
                    .Prompt("I/O PORT4 Interrupt Support")
                    .Default(false);

                Bm3803GpioirqPort5 = this.Config<bool>("BM3803_GPIOIRQ_PORT5")
                    .Prompt("I/O PORT5 Interrupt Support")
                    .Default(false);

                Bm3803GpioirqPort6 = this.Config<bool>("BM3803_GPIOIRQ_PORT6")
                    .Prompt("I/O PORT6 Interrupt Support")
                    .Default(false);

                Bm3803GpioirqPort7 = this.Config<bool>("BM3803_GPIOIRQ_PORT7")
                    .Prompt("I/O PORT7 Interrupt Support")
                    .Default(false);
            }

            TimerConfiguration = this.Add(new Bm3803TimerConfigurationMenu());
        }
    }
}

internal sealed class Bm3803PeripheralSupportMenu : Menu
{
    public Config<bool> Bm3803Wdg { get; private set; } = null!;
    public Config<bool> Bm3803Tim1 { get; private set; } = null!;
    public Config<bool> Bm3803Tim2 { get; private set; } = null!;
    public Config<bool> Bm3803Uart1 { get; private set; } = null!;
    public Config<bool> Bm3803Uart2 { get; private set; } = null!;
    public Config<bool> Bm3803Uart3 { get; private set; } = null!;

    internal Bm3803PeripheralSupportMenu() : base("BM3803 Peripheral Support")
    {
        Bm3803Wdg = this.Config<bool>("BM3803_WDG")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);
        if (Symbols.Bm3803Wdg.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        Bm3803Tim1 = this.Config<bool>("BM3803_TIM1")
            .Prompt("Timer 1 (T1)")
            .Default(false);

        Bm3803Tim2 = this.Config<bool>("BM3803_TIM2")
            .Prompt("Timer 2 (T2)")
            .Default(false);

        Bm3803Uart1 = this.Config<bool>("BM3803_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Bm3803Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bm3803Uart2 = this.Config<bool>("BM3803_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Bm3803Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bm3803Uart3 = this.Config<bool>("BM3803_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Bm3803Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}

internal sealed class Bm3803TimerConfigurationMenu : Menu
{
    public Config<bool> Bm3803Oneshot { get; private set; } = null!;
    public Config<bool> Bm3803Freerun { get; private set; } = null!;
    public Config<int> Bm3803TicklessOneshot { get; private set; } = null!;
    public Config<int> Bm3803TicklessFreerun { get; private set; } = null!;
    public Config<bool> Bm3803Oneshot2 { get; private set; } = null!;
    public Config<bool> Bm3803Freerun2 { get; private set; } = null!;

    internal Bm3803TimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.SchedTickless.Value)
        {
            Bm3803Oneshot = this.Config<bool>("BM3803_ONESHOT")
                .Default(true);

            Bm3803Freerun = this.Config<bool>("BM3803_FREERUN")
                .Default(true);

            if (Symbols.Bm3803Oneshot.Value)
            {
                Bm3803TicklessOneshot = this.Config<int>("BM3803_TICKLESS_ONESHOT")
                    .Prompt("Tickless one-shot timer channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the one-shot timer needed by the OS.");
            }

            if (Symbols.Bm3803Freerun.Value)
            {
                Bm3803TicklessFreerun = this.Config<int>("BM3803_TICKLESS_FREERUN")
                    .Prompt("Tickless free-running timer channel")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the free-running timer needed by the OS.");
            }
        }

        if (!Symbols.SchedTickless.Value)
        {
            Bm3803Oneshot2 = this.Config<bool>("BM3803_ONESHOT")
                .Prompt("TIM one-shot wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

            Bm3803Freerun2 = this.Config<bool>("BM3803_FREERUN")
                .Prompt("TIM free-running wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
        }
    }
}
