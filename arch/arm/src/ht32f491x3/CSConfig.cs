using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Ht32f491x3;

internal sealed class Ht32f491x3Menu : Menu
{
    public enum HT32F491x3ChipSelection { Ht32f49153, Ht32f49163 }
    public Choice<HT32F491x3ChipSelection> SelectedHT32F491x3ChipSelection { get; private set; } = null!;
    public Config<int> Ht32f491x3SysclkFrequency { get; private set; } = null!;
    public Config<int> Ht32f491x3Pclk1Frequency { get; private set; } = null!;
    public Config<int> Ht32f491x3Pclk2Frequency { get; private set; } = null!;
    public Ht32f491x3PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Ht32f491x3Menu()
    {
        this.Comment("HT32F491x3 Configuration Options");

        if (Symbols.ArchChipHt32f491x3.Value)
        {
            SelectedHT32F491x3ChipSelection = this.Choice<HT32F491x3ChipSelection>(choice =>
            {
                choice.Prompt("HT32F491x3 Chip Selection");
                choice.Default(HT32F491x3ChipSelection.Ht32f49163);

                choice.Option(HT32F491x3ChipSelection.Ht32f49153, "ARCH_CHIP_HT32F49153", "HT32F49153")
                    .Help("128 KiB FLASH, 48 KiB SRAM.");
                if (choice.Is(HT32F491x3ChipSelection.Ht32f49153))
                {
                    Symbols.ArchHaveCustomVectors.Value = true;
                }

                choice.Option(HT32F491x3ChipSelection.Ht32f49163, "ARCH_CHIP_HT32F49163", "HT32F49163")
                    .Help("256 KiB FLASH, 48 KiB SRAM.");
                if (choice.Is(HT32F491x3ChipSelection.Ht32f49163))
                {
                    Symbols.ArchHaveCustomVectors.Value = true;
                }
            });
        }

        if (Symbols.ArchChipHt32f491x3.Value)
        {
            Ht32f491x3SysclkFrequency = this.Config<int>("HT32F491X3_SYSCLK_FREQUENCY")
                .Prompt("System clock frequency")
                .Default(8000000)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("150000000"))
                .Help("The reset clock tree runs from the 8 MHz HICK oscillator. Adjust\nthis if board-specific CRM/PLL setup changes SYSCLK before the\ngeneric timer or serial logic runs.");
        }

        if (Symbols.ArchChipHt32f491x3.Value)
        {
            Ht32f491x3Pclk1Frequency = this.Config<int>("HT32F491X3_PCLK1_FREQUENCY")
                .Prompt("APB1 clock frequency")
                .Default(static () => Symbols.Ht32f491x3SysclkFrequency.Raw)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("150000000"))
                .Help("APB1 clock used by USART2 and USART3. The default matches the reset\nconfiguration where APB1DIV does not divide HCLK.");
        }

        if (Symbols.ArchChipHt32f491x3.Value)
        {
            Ht32f491x3Pclk2Frequency = this.Config<int>("HT32F491X3_PCLK2_FREQUENCY")
                .Prompt("APB2 clock frequency")
                .Default(static () => Symbols.Ht32f491x3SysclkFrequency.Raw)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("150000000"))
                .Help("APB2 clock used by USART1. The default matches the reset\nconfiguration where APB2DIV does not divide HCLK.");
        }

        PeripheralSupport = this.Add(new Ht32f491x3PeripheralSupportMenu());
    }
}

internal sealed class Ht32f491x3PeripheralSupportMenu : Menu
{
    public Config<bool> Ht32f491x3Tmr1 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr1Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr1Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr2 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr2Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr2Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr3 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr3Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr3Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr4 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr4Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr4Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr6 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr7 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr9 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr9Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr9Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr10 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr10Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr10Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr11 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr11Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr11Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr12 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr12Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr12Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr13 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr13Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr13Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr14 { get; private set; } = null!;
    public Config<bool> Ht32f491x3Tmr14Pwm { get; private set; } = null!;
    public Config<int> Ht32f491x3Tmr14Channel { get; private set; } = null!;
    public Config<bool> Ht32f491x3Usart1Serialdriver { get; private set; } = null!;

    internal Ht32f491x3PeripheralSupportMenu() : base("Peripheral Support")
    {
        Ht32f491x3Tmr1 = this.Config<bool>("HT32F491X3_TMR1")
            .Prompt("TMR1")
            .Default(false)
            .Help("Enable support for the TMR1 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr1.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr1Pwm = this.Config<bool>("HT32F491X3_TMR1_PWM")
                .Prompt("TMR1 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR1.");
        }

        if (Ht32f491x3Tmr1Pwm.Value)
        {
            Ht32f491x3Tmr1Channel = this.Config<int>("HT32F491X3_TMR1_CHANNEL")
                .Prompt("TMR1 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Select which TMR1 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr2 = this.Config<bool>("HT32F491X3_TMR2")
            .Prompt("TMR2")
            .Default(false)
            .Help("Enable support for the TMR2 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr2.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr2Pwm = this.Config<bool>("HT32F491X3_TMR2_PWM")
                .Prompt("TMR2 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR2.");
        }

        if (Ht32f491x3Tmr2Pwm.Value)
        {
            Ht32f491x3Tmr2Channel = this.Config<int>("HT32F491X3_TMR2_CHANNEL")
                .Prompt("TMR2 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Select which TMR2 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr3 = this.Config<bool>("HT32F491X3_TMR3")
            .Prompt("TMR3")
            .Default(false)
            .Help("Enable support for the TMR3 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr3.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr3Pwm = this.Config<bool>("HT32F491X3_TMR3_PWM")
                .Prompt("TMR3 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR3.");
        }

        if (Ht32f491x3Tmr3Pwm.Value)
        {
            Ht32f491x3Tmr3Channel = this.Config<int>("HT32F491X3_TMR3_CHANNEL")
                .Prompt("TMR3 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Select which TMR3 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr4 = this.Config<bool>("HT32F491X3_TMR4")
            .Prompt("TMR4")
            .Default(false)
            .Help("Enable support for the TMR4 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr4.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr4Pwm = this.Config<bool>("HT32F491X3_TMR4_PWM")
                .Prompt("TMR4 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR4.");
        }

        if (Ht32f491x3Tmr4Pwm.Value)
        {
            Ht32f491x3Tmr4Channel = this.Config<int>("HT32F491X3_TMR4_CHANNEL")
                .Prompt("TMR4 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Select which TMR4 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr6 = this.Config<bool>("HT32F491X3_TMR6")
            .Prompt("TMR6")
            .Default(false)
            .Help("Enable support for the TMR6 peripheral. TMR6 is a basic timer and\ndoes not provide PWM output channels.");

        Ht32f491x3Tmr7 = this.Config<bool>("HT32F491X3_TMR7")
            .Prompt("TMR7")
            .Default(false)
            .Help("Enable support for the TMR7 peripheral. TMR7 is a basic timer and\ndoes not provide PWM output channels.");

        Ht32f491x3Tmr9 = this.Config<bool>("HT32F491X3_TMR9")
            .Prompt("TMR9")
            .Default(false)
            .Help("Enable support for the TMR9 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr9.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr9Pwm = this.Config<bool>("HT32F491X3_TMR9_PWM")
                .Prompt("TMR9 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR9.");
        }

        if (Ht32f491x3Tmr9Pwm.Value)
        {
            Ht32f491x3Tmr9Channel = this.Config<int>("HT32F491X3_TMR9_CHANNEL")
                .Prompt("TMR9 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("Select which TMR9 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr10 = this.Config<bool>("HT32F491X3_TMR10")
            .Prompt("TMR10")
            .Default(false)
            .Help("Enable support for the TMR10 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr10.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr10Pwm = this.Config<bool>("HT32F491X3_TMR10_PWM")
                .Prompt("TMR10 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR10.");
        }

        if (Ht32f491x3Tmr10Pwm.Value)
        {
            Ht32f491x3Tmr10Channel = this.Config<int>("HT32F491X3_TMR10_CHANNEL")
                .Prompt("TMR10 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("TMR10 exposes a single PWM channel.");
        }

        Ht32f491x3Tmr11 = this.Config<bool>("HT32F491X3_TMR11")
            .Prompt("TMR11")
            .Default(false)
            .Help("Enable support for the TMR11 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr11.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr11Pwm = this.Config<bool>("HT32F491X3_TMR11_PWM")
                .Prompt("TMR11 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR11.");
        }

        if (Ht32f491x3Tmr11Pwm.Value)
        {
            Ht32f491x3Tmr11Channel = this.Config<int>("HT32F491X3_TMR11_CHANNEL")
                .Prompt("TMR11 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("TMR11 exposes a single PWM channel.");
        }

        Ht32f491x3Tmr12 = this.Config<bool>("HT32F491X3_TMR12")
            .Prompt("TMR12")
            .Default(false)
            .Help("Enable support for the TMR12 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr12.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr12Pwm = this.Config<bool>("HT32F491X3_TMR12_PWM")
                .Prompt("TMR12 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR12.");
        }

        if (Ht32f491x3Tmr12Pwm.Value)
        {
            Ht32f491x3Tmr12Channel = this.Config<int>("HT32F491X3_TMR12_CHANNEL")
                .Prompt("TMR12 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("Select which TMR12 channel is exposed through the lower-half PWM\ndriver.");
        }

        Ht32f491x3Tmr13 = this.Config<bool>("HT32F491X3_TMR13")
            .Prompt("TMR13")
            .Default(false)
            .Help("Enable support for the TMR13 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr13.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr13Pwm = this.Config<bool>("HT32F491X3_TMR13_PWM")
                .Prompt("TMR13 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR13.");
        }

        if (Ht32f491x3Tmr13Pwm.Value)
        {
            Ht32f491x3Tmr13Channel = this.Config<int>("HT32F491X3_TMR13_CHANNEL")
                .Prompt("TMR13 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("TMR13 exposes a single PWM channel.");
        }

        Ht32f491x3Tmr14 = this.Config<bool>("HT32F491X3_TMR14")
            .Prompt("TMR14")
            .Default(false)
            .Help("Enable support for the TMR14 peripheral.");

        if ((RuleValue)(Ht32f491x3Tmr14.Value && Symbols.Pwm.Value) & Symbols.PwmNchannels.Raw == RuleValue.From("1"))
        {
            Ht32f491x3Tmr14Pwm = this.Config<bool>("HT32F491X3_TMR14_PWM")
                .Prompt("TMR14 PWM output")
                .Default(false)
                .Help("Enable lower-half PWM support on TMR14.");
        }

        if (Ht32f491x3Tmr14Pwm.Value)
        {
            Ht32f491x3Tmr14Channel = this.Config<int>("HT32F491X3_TMR14_CHANNEL")
                .Prompt("TMR14 PWM channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("TMR14 exposes a single PWM channel.");
        }

        Ht32f491x3Usart1Serialdriver = this.Config<bool>("HT32F491X3_USART1_SERIALDRIVER")
            .Prompt("USART1")
            .Default(true)
            .Help("Enable the standard lower-half driver for USART1.");
        if (Symbols.Ht32f491x3Usart1Serialdriver.Value)
        {
            Symbols.Usart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        this.Comment("In this current version, USART1 is the only serial peripheral exposed by the esk32 board support.");

        this.Comment("HT32F491x3 PWM-capable timers are TMR1-4 and TMR9-14; TMR6-7 are basic timers.");

        this.Comment("esk32 routes TMR3 channels PA6/PA7/PB0/PB1 to /dev/pwm0.");
    }
}
