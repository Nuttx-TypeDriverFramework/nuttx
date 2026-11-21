using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Str71x;

internal sealed class Str71xMenu : Menu
{
    public Str71xSTR71xPeripheralSelectionsMenu STR71xPeripheralSelections { get; private set; } = null!;
    public Config<bool> Str71xDisablePeriphinit { get; private set; } = null!;
    public Str71xSTR71xEmiConfigurationMenu STR71xEmiConfiguration { get; private set; } = null!;

    internal Str71xMenu()
    {
        this.Comment("STR71x Configuration Options");

        STR71xPeripheralSelections = this.Add(new Str71xSTR71xPeripheralSelectionsMenu());

        Str71xDisablePeriphinit = this.Config<bool>("STR71X_DISABLE_PERIPHINIT")
            .Prompt("Disable peripheral interrupts")
            .Default(false);

        STR71xEmiConfiguration = this.Add(new Str71xSTR71xEmiConfigurationMenu());
    }
}

internal sealed class Str71xSTR71xPeripheralSelectionsMenu : Menu
{
    public Config<bool> Str71xAdc12 { get; private set; } = null!;
    public Config<bool> Str71xBspi0 { get; private set; } = null!;
    public Config<bool> Str71xBspi1 { get; private set; } = null!;
    public Config<bool> Str71xCan { get; private set; } = null!;
    public Config<bool> Str71xCkout { get; private set; } = null!;
    public Config<bool> Str71xGpio0 { get; private set; } = null!;
    public Config<bool> Str71xGpio1 { get; private set; } = null!;
    public Config<bool> Str71xGpio2 { get; private set; } = null!;
    public Config<bool> Str71xHdlc { get; private set; } = null!;
    public Config<bool> Str71xI2c0 { get; private set; } = null!;
    public Config<bool> Str71xI2c1 { get; private set; } = null!;
    public Config<bool> Str71xRtc { get; private set; } = null!;
    public Config<bool> Str71xTim1 { get; private set; } = null!;
    public Config<bool> Str71xTim2 { get; private set; } = null!;
    public Config<bool> Str71xTim3 { get; private set; } = null!;
    public Config<bool> Str71xUart0 { get; private set; } = null!;
    public Config<bool> Str71xUart1 { get; private set; } = null!;
    public Config<bool> Str71xUart2 { get; private set; } = null!;
    public Config<bool> Str71xUart3 { get; private set; } = null!;
    public Config<bool> Str71xUsb { get; private set; } = null!;
    public Config<bool> Str71xXti { get; private set; } = null!;

    internal Str71xSTR71xPeripheralSelectionsMenu() : base("STR71x Peripheral Selections")
    {
        Str71xAdc12 = this.Config<bool>("STR71X_ADC12")
            .Prompt("ADC12")
            .Default(false);
        if (Symbols.Str71xAdc12.Value)
        {
            Symbols.Adc.Value = true;
        }

        Str71xBspi0 = this.Config<bool>("STR71X_BSPI0")
            .Prompt("BSPI0")
            .Default(false);
        if (Symbols.Str71xBspi0.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Spi.Value = true;
        }

        Str71xBspi1 = this.Config<bool>("STR71X_BSPI1")
            .Prompt("BSPI1")
            .Default(false);
        if (Symbols.Str71xBspi1.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Spi.Value = true;
        }

        Str71xCan = this.Config<bool>("STR71X_CAN")
            .Prompt("CAN")
            .Default(false);
        if (Symbols.Str71xCan.Value)
        {
            Symbols.Can.Value = true;
        }

        Str71xCkout = this.Config<bool>("STR71X_CKOUT")
            .Prompt("CKOUT")
            .Default(false);

        Str71xGpio0 = this.Config<bool>("STR71X_GPIO0")
            .Prompt("GPIO0")
            .Default(true);

        Str71xGpio1 = this.Config<bool>("STR71X_GPIO1")
            .Prompt("GPIO1")
            .Default(false);

        Str71xGpio2 = this.Config<bool>("STR71X_GPIO2")
            .Prompt("GPIO2")
            .Default(false);

        Str71xHdlc = this.Config<bool>("STR71X_HDLC")
            .Prompt("HDLC")
            .Default(false);

        Str71xI2c0 = this.Config<bool>("STR71X_I2C0")
            .Prompt("I2C0")
            .Default(false);
        if (Symbols.Str71xI2c0.Value)
        {
            Symbols.I2c.Value = true;
        }

        Str71xI2c1 = this.Config<bool>("STR71X_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.Str71xI2c1.Value)
        {
            Symbols.I2c.Value = true;
        }

        Str71xRtc = this.Config<bool>("STR71X_RTC")
            .Prompt("RTC")
            .Default(false);
        if (Symbols.Str71xRtc.Value)
        {
            Symbols.Rtc.Value = true;
        }

        Str71xTim1 = this.Config<bool>("STR71X_TIM1")
            .Prompt("TIM1")
            .Default(false);

        Str71xTim2 = this.Config<bool>("STR71X_TIM2")
            .Prompt("TIM2")
            .Default(false);

        Str71xTim3 = this.Config<bool>("STR71X_TIM3")
            .Prompt("TIM3")
            .Default(false);

        Str71xUart0 = this.Config<bool>("STR71X_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Str71xUart0.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
        }

        Str71xUart1 = this.Config<bool>("STR71X_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Str71xUart1.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
        }

        Str71xUart2 = this.Config<bool>("STR71X_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Str71xUart2.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Uart2Serialdriver.Value = true;
        }

        Str71xUart3 = this.Config<bool>("STR71X_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Str71xUart3.Value)
        {
            Symbols.Str71xGpio0.Value = true;
            Symbols.Uart3Serialdriver.Value = true;
        }

        Str71xUsb = this.Config<bool>("STR71X_USB")
            .Prompt("USB")
            .Default(false);
        if (Symbols.Str71xUsb.Value)
        {
            Symbols.Usbdev.Value = true;
        }

        Str71xXti = this.Config<bool>("STR71X_XTI")
            .Prompt("XTI");
    }
}

internal sealed class Str71xSTR71xEmiConfigurationMenu : Menu
{
    public Config<bool> Str71xBank0 { get; private set; } = null!;
    public Config<int> Str71xBank0Size { get; private set; } = null!;
    public Config<int> Str71xBank0Waitstates { get; private set; } = null!;
    public Config<bool> Str71xBank1 { get; private set; } = null!;
    public Config<int> Str71xBank1Size { get; private set; } = null!;
    public Config<int> Str71xBank1Waitstates { get; private set; } = null!;
    public Config<bool> Str71xBank2 { get; private set; } = null!;
    public Config<int> Str71xBank2Size { get; private set; } = null!;
    public Config<int> Str71xBank2Waitstates { get; private set; } = null!;
    public Config<bool> Str71xBank3 { get; private set; } = null!;
    public Config<int> Str71xBank3Size { get; private set; } = null!;
    public Config<int> Str71xBank3Waitstates { get; private set; } = null!;
    public Config<bool> Str71xHaveExtmem { get; private set; } = null!;
    public Config<bool> Str71xBigextmem { get; private set; } = null!;

    internal Str71xSTR71xEmiConfigurationMenu() : base("STR71x EMI Configuration")
    {
        Str71xBank0 = this.Config<bool>("STR71X_BANK0")
            .Prompt("Bank 0")
            .Default(false);
        if (Symbols.Str71xBank0.Value)
        {
            Symbols.Str71xHaveExtmem.Value = true;
        }

        if (Str71xBank0.Value)
        {
            Str71xBank0Size = this.Config<int>("STR71X_BANK0_SIZE")
                .Prompt("Bank 0 size")
                .Default(16)
                .Help("The only valid options are 8 and 16");

            Str71xBank0Waitstates = this.Config<int>("STR71X_BANK0_WAITSTATES")
                .Prompt("Bank 0 wait states")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        Str71xBank1 = this.Config<bool>("STR71X_BANK1")
            .Prompt("Bank 1")
            .Default(false);
        if (Symbols.Str71xBank1.Value)
        {
            Symbols.Str71xHaveExtmem.Value = true;
        }

        if (Str71xBank1.Value)
        {
            Str71xBank1Size = this.Config<int>("STR71X_BANK1_SIZE")
                .Prompt("Bank 1 size")
                .Default(16)
                .Help("The only valid options are 8 and 16");

            Str71xBank1Waitstates = this.Config<int>("STR71X_BANK1_WAITSTATES")
                .Prompt("Bank 1 wait states")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        Str71xBank2 = this.Config<bool>("STR71X_BANK2")
            .Prompt("Bank 2")
            .Default(false);
        if (Symbols.Str71xBank2.Value)
        {
            Symbols.Str71xHaveExtmem.Value = true;
        }

        if (Str71xBank2.Value)
        {
            Str71xBank2Size = this.Config<int>("STR71X_BANK2_SIZE")
                .Prompt("Bank 2 size")
                .Default(16)
                .Help("The only valid options are 8 and 16");

            Str71xBank2Waitstates = this.Config<int>("STR71X_BANK2_WAITSTATES")
                .Prompt("Bank 2 wait states")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        Str71xBank3 = this.Config<bool>("STR71X_BANK3")
            .Prompt("Bank 3")
            .Default(false);
        if (Symbols.Str71xBank3.Value)
        {
            Symbols.Str71xHaveExtmem.Value = true;
        }

        if (Str71xBank3.Value)
        {
            Str71xBank3Size = this.Config<int>("STR71X_BANK3_SIZE")
                .Prompt("Bank 3 size")
                .Default(16)
                .Help("The only valid options are 8 and 16");

            Str71xBank3Waitstates = this.Config<int>("STR71X_BANK3_WAITSTATES")
                .Prompt("Bank 3 wait states")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        Str71xHaveExtmem = this.Config<bool>("STR71X_HAVE_EXTMEM")
            .Default(false);

        if (Str71xHaveExtmem.Value)
        {
            Str71xBigextmem = this.Config<bool>("STR71X_BIGEXTMEM")
                .Prompt("Big external memory")
                .Default(false)
                .Help("Needed if the address space is > 1MB");
        }
    }
}
