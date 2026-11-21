using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.S698pm;

internal sealed class S698pmMenu : Menu
{
    public S698pmPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> S698pmGpioirq { get; private set; } = null!;
    public Config<bool> S698pmGpioirqPort4 { get; private set; } = null!;
    public Config<bool> S698pmGpioirqPort5 { get; private set; } = null!;
    public Config<bool> S698pmGpioirqPort6 { get; private set; } = null!;
    public Config<bool> S698pmGpioirqPort7 { get; private set; } = null!;
    public S698pmTimerConfigurationMenu TimerConfiguration { get; private set; } = null!;

    internal S698pmMenu()
    {
        if (Symbols.ArchChipS698pm.Value)
        {
            this.Comment("S698PM Configuration Options");

            PeripheralSupport = this.Add(new S698pmPeripheralSupportMenu());

            S698pmGpioirq = this.Config<bool>("S698PM_GPIOIRQ", isMenu: true)
                .Prompt("GPIO Interrupt Support")
                .Default(false)
                .Help("Build in support for interrupts based on GPIO inputs from IOPorts");

            if (S698pmGpioirq.Value)
            {
                S698pmGpioirqPort4 = this.Config<bool>("S698PM_GPIOIRQ_PORT4")
                    .Prompt("I/O PORT4 Interrupt Support")
                    .Default(false);

                S698pmGpioirqPort5 = this.Config<bool>("S698PM_GPIOIRQ_PORT5")
                    .Prompt("I/O PORT5 Interrupt Support")
                    .Default(false);

                S698pmGpioirqPort6 = this.Config<bool>("S698PM_GPIOIRQ_PORT6")
                    .Prompt("I/O PORT6 Interrupt Support")
                    .Default(false);

                S698pmGpioirqPort7 = this.Config<bool>("S698PM_GPIOIRQ_PORT7")
                    .Prompt("I/O PORT7 Interrupt Support")
                    .Default(false);
            }

            TimerConfiguration = this.Add(new S698pmTimerConfigurationMenu());
        }
    }
}

internal sealed class S698pmPeripheralSupportMenu : Menu
{
    public Config<bool> S698pmWdg { get; private set; } = null!;
    public Config<bool> S698pmTim1 { get; private set; } = null!;
    public Config<bool> S698pmTim2 { get; private set; } = null!;
    public Config<bool> S698pmTim3 { get; private set; } = null!;
    public Config<bool> S698pmTim4 { get; private set; } = null!;
    public Config<bool> S698pmUart1 { get; private set; } = null!;
    public Config<bool> S698pmUart2 { get; private set; } = null!;
    public Config<bool> S698pmUart3 { get; private set; } = null!;
    public Config<bool> S698pmUart4 { get; private set; } = null!;

    internal S698pmPeripheralSupportMenu() : base("S698PM Peripheral Support")
    {
        S698pmWdg = this.Config<bool>("S698PM_WDG")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);
        if (Symbols.S698pmWdg.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        S698pmTim1 = this.Config<bool>("S698PM_TIM1")
            .Prompt("Timer 1 (T1)")
            .Default(false);

        S698pmTim2 = this.Config<bool>("S698PM_TIM2")
            .Prompt("Timer 2 (T2)")
            .Default(false);

        S698pmTim3 = this.Config<bool>("S698PM_TIM3")
            .Prompt("Timer 3 (T3)")
            .Default(false);

        S698pmTim4 = this.Config<bool>("S698PM_TIM4")
            .Prompt("Timer 4 (T4)")
            .Default(false);

        S698pmUart1 = this.Config<bool>("S698PM_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.S698pmUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S698pmUart2 = this.Config<bool>("S698PM_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.S698pmUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S698pmUart3 = this.Config<bool>("S698PM_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.S698pmUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        S698pmUart4 = this.Config<bool>("S698PM_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.S698pmUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }
    }
}

internal sealed class S698pmTimerConfigurationMenu : Menu
{
    public Config<bool> S698pmOneshot { get; private set; } = null!;
    public Config<bool> S698pmFreerun { get; private set; } = null!;
    public Config<int> S698pmTicklessOneshot { get; private set; } = null!;
    public Config<int> S698pmTicklessFreerun { get; private set; } = null!;
    public Config<bool> S698pmOneshot2 { get; private set; } = null!;
    public Config<bool> S698pmFreerun2 { get; private set; } = null!;

    internal S698pmTimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.SchedTickless.Value)
        {
            S698pmOneshot = this.Config<bool>("S698PM_ONESHOT")
                .Default(true);

            S698pmFreerun = this.Config<bool>("S698PM_FREERUN")
                .Default(true);

            if (Symbols.S698pmOneshot.Value)
            {
                S698pmTicklessOneshot = this.Config<int>("S698PM_TICKLESS_ONESHOT")
                    .Prompt("Tickless one-shot timer channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the one-shot timer needed by the OS.");
            }

            if (Symbols.S698pmFreerun.Value)
            {
                S698pmTicklessFreerun = this.Config<int>("S698PM_TICKLESS_FREERUN")
                    .Prompt("Tickless free-running timer channel")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the free-running timer needed by the OS.");
            }
        }

        if (!Symbols.SchedTickless.Value)
        {
            S698pmOneshot2 = this.Config<bool>("S698PM_ONESHOT")
                .Prompt("TIM one-shot wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

            S698pmFreerun2 = this.Config<bool>("S698PM_FREERUN")
                .Prompt("TIM free-running wrapper")
                .Default(false)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
        }
    }
}
