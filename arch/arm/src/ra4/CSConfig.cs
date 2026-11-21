using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Ra4;

internal sealed class Ra4Menu : Menu
{
    public enum RaChipSelection { R7FA4M1ABxxFP, R7FA4M1ABxxFM, R7FA4M1ABxxFL }
    public Choice<RaChipSelection> SelectedRaChipSelection { get; private set; } = null!;
    public Config<bool> Ra4m1Family { get; private set; } = null!;
    public Ra4m1PeripheralSupportMenu m1PeripheralSupport { get; private set; } = null!;

    internal Ra4Menu()
    {
        this.Comment("RA Configuration Options");

        if (Symbols.ArchChipRa4.Value)
        {
            SelectedRaChipSelection = this.Choice<RaChipSelection>(choice =>
            {
                choice.Prompt("RA Chip Selection");
                choice.Default(RaChipSelection.R7FA4M1ABxxFM);

                choice.Option(RaChipSelection.R7FA4M1ABxxFP, "ARCH_CHIP_R7FA4M1ABxxFP", "R7FA4M1ABxxFP");
                if (choice.Is(RaChipSelection.R7FA4M1ABxxFP))
                {
                    Symbols.RaHaveSci0Uart.Value = true;
                    Symbols.RaHaveSci1Uart.Value = true;
                    Symbols.RaHaveSci2Uart.Value = true;
                    Symbols.RaHaveSci9Uart.Value = true;
                    Symbols.RaHaveGpt0.Value = true;
                    Symbols.RaHaveGpt1.Value = true;
                    Symbols.RaHaveGpt2.Value = true;
                    Symbols.RaHaveGpt3.Value = true;
                    Symbols.RaHaveGpt4.Value = true;
                    Symbols.RaHaveGpt5.Value = true;
                    Symbols.RaHaveGpt6.Value = true;
                    Symbols.RaHaveGpt7.Value = true;
                    Symbols.Ra4m1Family.Value = true;
                }

                choice.Option(RaChipSelection.R7FA4M1ABxxFM, "ARCH_CHIP_R7FA4M1ABxxFM", "R7FA4M1ABxxFM");
                if (choice.Is(RaChipSelection.R7FA4M1ABxxFM))
                {
                    Symbols.RaHaveSci0Uart.Value = true;
                    Symbols.RaHaveSci1Uart.Value = true;
                    Symbols.RaHaveSci2Uart.Value = true;
                    Symbols.RaHaveSci9Uart.Value = true;
                    Symbols.RaHaveGpt0.Value = true;
                    Symbols.RaHaveGpt1.Value = true;
                    Symbols.RaHaveGpt2.Value = true;
                    Symbols.RaHaveGpt3.Value = true;
                    Symbols.RaHaveGpt4.Value = true;
                    Symbols.RaHaveGpt5.Value = true;
                    Symbols.Ra4m1Family.Value = true;
                }

                choice.Option(RaChipSelection.R7FA4M1ABxxFL, "ARCH_CHIP_R7FA4M1ABxxFL", "R7FA4M1ABxxFL");
                if (choice.Is(RaChipSelection.R7FA4M1ABxxFL))
                {
                    Symbols.RaHaveSci0Uart.Value = true;
                    Symbols.RaHaveSci1Uart.Value = true;
                    Symbols.RaHaveSci2Uart.Value = true;
                    Symbols.RaHaveSci9Uart.Value = true;
                    Symbols.RaHaveGpt0.Value = true;
                    Symbols.RaHaveGpt1.Value = true;
                    Symbols.RaHaveGpt2.Value = true;
                    Symbols.RaHaveGpt3.Value = true;
                    Symbols.RaHaveGpt4.Value = true;
                    Symbols.RaHaveGpt5.Value = true;
                    Symbols.Ra4m1Family.Value = true;
                }
            });
        }

        Ra4m1Family = this.Config<bool>("RA4M1_FAMILY")
            .Default(false);
        if (Symbols.Ra4m1Family.Value)
        {
            Symbols.ArchCortexm4.Value = true;
        }

        m1PeripheralSupport = this.Add(new Ra4m1PeripheralSupportMenu());
    }
}

internal sealed class Ra4m1PeripheralSupportMenu : Menu
{
    public Config<bool> RaHaveSci0Uart { get; private set; } = null!;
    public Config<bool> RaHaveSci1Uart { get; private set; } = null!;
    public Config<bool> RaHaveSci2Uart { get; private set; } = null!;
    public Config<bool> RaHaveSci9Uart { get; private set; } = null!;
    public Config<bool> RaHaveGpt0 { get; private set; } = null!;
    public Config<bool> RaHaveGpt1 { get; private set; } = null!;
    public Config<bool> RaHaveGpt2 { get; private set; } = null!;
    public Config<bool> RaHaveGpt3 { get; private set; } = null!;
    public Config<bool> RaHaveGpt4 { get; private set; } = null!;
    public Config<bool> RaHaveGpt5 { get; private set; } = null!;
    public Config<bool> RaHaveGpt6 { get; private set; } = null!;
    public Config<bool> RaHaveGpt7 { get; private set; } = null!;
    public Config<bool> RaGpt { get; private set; } = null!;
    public Config<bool> RaSci0Uart { get; private set; } = null!;
    public Config<bool> RaSci1Uart { get; private set; } = null!;
    public Config<bool> RaSci2Uart { get; private set; } = null!;
    public Config<bool> RaSci9Uart { get; private set; } = null!;
    public Config<bool> RaGpt0 { get; private set; } = null!;
    public Config<bool> RaGpt1 { get; private set; } = null!;
    public Config<bool> RaGpt2 { get; private set; } = null!;
    public Config<bool> RaGpt3 { get; private set; } = null!;
    public Config<bool> RaGpt4 { get; private set; } = null!;
    public Config<bool> RaGpt5 { get; private set; } = null!;
    public Config<bool> RaGpt6 { get; private set; } = null!;
    public Config<bool> RaGpt7 { get; private set; } = null!;
    public Config<bool> RaPwm { get; private set; } = null!;
    public Ra4TimerConfigurationMenu TimerConfiguration { get; private set; } = null!;

    internal Ra4m1PeripheralSupportMenu() : base("RA4M1 Peripheral Support")
    {
        RaHaveSci0Uart = this.Config<bool>("RA_HAVE_SCI0_UART")
            .Default(false);

        RaHaveSci1Uart = this.Config<bool>("RA_HAVE_SCI1_UART")
            .Default(false);

        RaHaveSci2Uart = this.Config<bool>("RA_HAVE_SCI2_UART")
            .Default(false);

        RaHaveSci9Uart = this.Config<bool>("RA_HAVE_SCI9_UART")
            .Default(false);

        RaHaveGpt0 = this.Config<bool>("RA_HAVE_GPT0")
            .Default(false);

        RaHaveGpt1 = this.Config<bool>("RA_HAVE_GPT1")
            .Default(false);

        RaHaveGpt2 = this.Config<bool>("RA_HAVE_GPT2")
            .Default(false);

        RaHaveGpt3 = this.Config<bool>("RA_HAVE_GPT3")
            .Default(false);

        RaHaveGpt4 = this.Config<bool>("RA_HAVE_GPT4")
            .Default(false);

        RaHaveGpt5 = this.Config<bool>("RA_HAVE_GPT5")
            .Default(false);

        RaHaveGpt6 = this.Config<bool>("RA_HAVE_GPT6")
            .Default(false);

        RaHaveGpt7 = this.Config<bool>("RA_HAVE_GPT7")
            .Default(false);

        RaGpt = this.Config<bool>("RA_GPT")
            .Default(false);

        if (RaHaveSci0Uart.Value)
        {
            RaSci0Uart = this.Config<bool>("RA_SCI0_UART")
                .Prompt("UART 0")
                .Default(false);
            if (Symbols.RaSci0Uart.Value)
            {
                Symbols.Sci0Serialdriver.Value = true;
            }
        }

        if (RaHaveSci1Uart.Value)
        {
            RaSci1Uart = this.Config<bool>("RA_SCI1_UART")
                .Prompt("UART 1")
                .Default(false);
            if (Symbols.RaSci1Uart.Value)
            {
                Symbols.Sci1Serialdriver.Value = true;
            }
        }

        if (RaHaveSci2Uart.Value)
        {
            RaSci2Uart = this.Config<bool>("RA_SCI2_UART")
                .Prompt("UART 2")
                .Default(true);
            if (Symbols.RaSci2Uart.Value)
            {
                Symbols.Sci2Serialdriver.Value = true;
            }
        }

        if (RaHaveSci9Uart.Value)
        {
            RaSci9Uart = this.Config<bool>("RA_SCI9_UART")
                .Prompt("UART 9")
                .Default(false);
            if (Symbols.RaSci9Uart.Value)
            {
                Symbols.Sci9Serialdriver.Value = true;
            }
        }

        if (RaHaveGpt0.Value)
        {
            RaGpt0 = this.Config<bool>("RA_GPT0")
                .Prompt("GPT 0")
                .Default(false);
            if (Symbols.RaGpt0.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt1.Value)
        {
            RaGpt1 = this.Config<bool>("RA_GPT1")
                .Prompt("GPT 1")
                .Default(false);
            if (Symbols.RaGpt1.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt2.Value)
        {
            RaGpt2 = this.Config<bool>("RA_GPT2")
                .Prompt("GPT 2")
                .Default(false);
            if (Symbols.RaGpt2.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt3.Value)
        {
            RaGpt3 = this.Config<bool>("RA_GPT3")
                .Prompt("GPT 3")
                .Default(false);
            if (Symbols.RaGpt3.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt4.Value)
        {
            RaGpt4 = this.Config<bool>("RA_GPT4")
                .Prompt("GPT 4")
                .Default(false);
            if (Symbols.RaGpt4.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt5.Value)
        {
            RaGpt5 = this.Config<bool>("RA_GPT5")
                .Prompt("GPT 5")
                .Default(false);
            if (Symbols.RaGpt5.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt6.Value)
        {
            RaGpt6 = this.Config<bool>("RA_GPT6")
                .Prompt("GPT 6")
                .Default(false);
            if (Symbols.RaGpt6.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        if (RaHaveGpt7.Value)
        {
            RaGpt7 = this.Config<bool>("RA_GPT7")
                .Prompt("GPT 7")
                .Default(false);
            if (Symbols.RaGpt7.Value)
            {
                Symbols.RaGpt.Value = true;
            }
        }

        RaPwm = this.Config<bool>("RA_PWM")
            .Default(false);
        if (Symbols.RaPwm.Value)
        {
            Symbols.Pwm.Value = true;
        }

        if (RaGpt.Value)
        {
            TimerConfiguration = this.Add(new Ra4TimerConfigurationMenu());
        }
    }
}

internal sealed class Ra4TimerConfigurationMenu : Menu
{
    public Config<bool> RaGpt0Pwm { get; private set; } = null!;
    public Config<bool> RaGpt0Outputa { get; private set; } = null!;
    public Config<bool> RaGpt0Outputb { get; private set; } = null!;
    public Config<int> RaGpt0Mode { get; private set; } = null!;
    public Config<bool> RaGpt1Pwm { get; private set; } = null!;
    public Config<bool> RaGpt1Outputa { get; private set; } = null!;
    public Config<bool> RaGpt1Outputb { get; private set; } = null!;
    public Config<int> RaGpt1Mode { get; private set; } = null!;
    public Config<bool> RaGpt2Pwm { get; private set; } = null!;
    public Config<bool> RaGpt2Outputa { get; private set; } = null!;
    public Config<bool> RaGpt2Outputb { get; private set; } = null!;
    public Config<int> RaGpt2Mode { get; private set; } = null!;
    public Config<bool> RaGpt3Pwm { get; private set; } = null!;
    public Config<bool> RaGpt3Outputa { get; private set; } = null!;
    public Config<bool> RaGpt3Outputb { get; private set; } = null!;
    public Config<int> RaGpt3Mode { get; private set; } = null!;
    public Config<bool> RaGpt4Pwm { get; private set; } = null!;
    public Config<bool> RaGpt4Outputa { get; private set; } = null!;
    public Config<bool> RaGpt4Outputb { get; private set; } = null!;
    public Config<int> RaGpt4Mode { get; private set; } = null!;
    public Config<bool> RaGpt5Pwm { get; private set; } = null!;
    public Config<bool> RaGpt5Outputa { get; private set; } = null!;
    public Config<bool> RaGpt5Outputb { get; private set; } = null!;
    public Config<int> RaGpt5Mode { get; private set; } = null!;
    public Config<bool> RaGpt6Pwm { get; private set; } = null!;
    public Config<bool> RaGpt6Outputa { get; private set; } = null!;
    public Config<bool> RaGpt6Outputb { get; private set; } = null!;
    public Config<int> RaGpt6Mode { get; private set; } = null!;
    public Config<bool> RaGpt7Pwm { get; private set; } = null!;
    public Config<bool> RaGpt7Outputa { get; private set; } = null!;
    public Config<bool> RaGpt7Outputb { get; private set; } = null!;
    public Config<int> RaGpt7Mode { get; private set; } = null!;

    internal Ra4TimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.RaGpt0.Value)
        {
            RaGpt0Pwm = this.Config<bool>("RA_GPT0_PWM")
                .Prompt("GPT0 PWM")
                .Default(false)
                .Help("Reserve GPT 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT0\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt0Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt0.Value)
        {
            RaGpt0Outputa = this.Config<bool>("RA_GPT0_OUTPUTA")
                .Prompt("GPT0 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt0.Value)
        {
            RaGpt0Outputb = this.Config<bool>("RA_GPT0_OUTPUTB")
                .Prompt("GPT0 OUTPUTB")
                .Default(false);
        }

        if (RaGpt0Pwm.Value)
        {
            RaGpt0Mode = this.Config<int>("RA_GPT0_MODE")
                .Prompt("GPT0 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt1.Value)
        {
            RaGpt1Pwm = this.Config<bool>("RA_GPT1_PWM")
                .Prompt("GPT1 PWM")
                .Default(false)
                .Help("Reserve GPT 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt1Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt1.Value)
        {
            RaGpt1Outputa = this.Config<bool>("RA_GPT1_OUTPUTA")
                .Prompt("GPT1 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt1.Value)
        {
            RaGpt1Outputb = this.Config<bool>("RA_GPT1_OUTPUTB")
                .Prompt("GPT1 OUTPUTB")
                .Default(false);
        }

        if (RaGpt1Pwm.Value)
        {
            RaGpt1Mode = this.Config<int>("RA_GPT1_MODE")
                .Prompt("GPT1 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt2.Value)
        {
            RaGpt2Pwm = this.Config<bool>("RA_GPT2_PWM")
                .Prompt("GPT2 PWM")
                .Default(false)
                .Help("Reserve GPT 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt2Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt2.Value)
        {
            RaGpt2Outputa = this.Config<bool>("RA_GPT2_OUTPUTA")
                .Prompt("GPT2 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt2.Value)
        {
            RaGpt2Outputb = this.Config<bool>("RA_GPT2_OUTPUTB")
                .Prompt("GPT2 OUTPUTB")
                .Default(false);
        }

        if (RaGpt2Pwm.Value)
        {
            RaGpt2Mode = this.Config<int>("RA_GPT2_MODE")
                .Prompt("GPT2 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt3.Value)
        {
            RaGpt3Pwm = this.Config<bool>("RA_GPT3_PWM")
                .Prompt("GPT3 PWM")
                .Default(false)
                .Help("Reserve GPT 3 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT3\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt3Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt3.Value)
        {
            RaGpt3Outputa = this.Config<bool>("RA_GPT3_OUTPUTA")
                .Prompt("GPT3 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt3.Value)
        {
            RaGpt3Outputb = this.Config<bool>("RA_GPT3_OUTPUTB")
                .Prompt("GPT3 OUTPUTB")
                .Default(false);
        }

        if (RaGpt3Pwm.Value)
        {
            RaGpt3Mode = this.Config<int>("RA_GPT3_MODE")
                .Prompt("GPT3 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt4.Value)
        {
            RaGpt4Pwm = this.Config<bool>("RA_GPT4_PWM")
                .Prompt("GPT4 PWM")
                .Default(false)
                .Help("Reserve GPT 4 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT4\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt4Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt4.Value)
        {
            RaGpt4Outputa = this.Config<bool>("RA_GPT4_OUTPUTA")
                .Prompt("GPT4 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt4.Value)
        {
            RaGpt4Outputb = this.Config<bool>("RA_GPT4_OUTPUTB")
                .Prompt("GPT4 OUTPUTB")
                .Default(false);
        }

        if (RaGpt4Pwm.Value)
        {
            RaGpt4Mode = this.Config<int>("RA_GPT4_MODE")
                .Prompt("GPT4 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt5.Value)
        {
            RaGpt5Pwm = this.Config<bool>("RA_GPT5_PWM")
                .Prompt("GPT5 PWM")
                .Default(false)
                .Help("Reserve GPT 5 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT5\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt5Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt5.Value)
        {
            RaGpt5Outputa = this.Config<bool>("RA_GPT5_OUTPUTA")
                .Prompt("GPT5 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt5.Value)
        {
            RaGpt5Outputb = this.Config<bool>("RA_GPT5_OUTPUTB")
                .Prompt("GPT5 OUTPUTB")
                .Default(false);
        }

        if (RaGpt5Pwm.Value)
        {
            RaGpt5Mode = this.Config<int>("RA_GPT5_MODE")
                .Prompt("GPT5 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt6.Value)
        {
            RaGpt6Pwm = this.Config<bool>("RA_GPT6_PWM")
                .Prompt("GPT6 PWM")
                .Default(false)
                .Help("Reserve GPT 6 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT6\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt6Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt6.Value)
        {
            RaGpt6Outputa = this.Config<bool>("RA_GPT6_OUTPUTA")
                .Prompt("GPT6 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt6.Value)
        {
            RaGpt6Outputb = this.Config<bool>("RA_GPT6_OUTPUTB")
                .Prompt("GPT6 OUTPUTB")
                .Default(false);
        }

        if (RaGpt6Pwm.Value)
        {
            RaGpt6Mode = this.Config<int>("RA_GPT6_MODE")
                .Prompt("GPT6 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Symbols.RaGpt7.Value)
        {
            RaGpt7Pwm = this.Config<bool>("RA_GPT7_PWM")
                .Prompt("GPT7 PWM")
                .Default(false)
                .Help("Reserve GPT 7 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If RA_GPT7\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.RaGpt7Pwm.Value)
            {
                Symbols.RaPwm.Value = true;
            }
        }

        if (Symbols.RaGpt7.Value)
        {
            RaGpt7Outputa = this.Config<bool>("RA_GPT7_OUTPUTA")
                .Prompt("GPT7 OUTPUTA")
                .Default(false);
        }

        if (Symbols.RaGpt7.Value)
        {
            RaGpt7Outputb = this.Config<bool>("RA_GPT7_OUTPUTB")
                .Prompt("GPT7 OUTPUTB")
                .Default(false);
        }

        if (RaGpt7Pwm.Value)
        {
            RaGpt7Mode = this.Config<int>("RA_GPT7_MODE")
                .Prompt("GPT7 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }
    }
}
