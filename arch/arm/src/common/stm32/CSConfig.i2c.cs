using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32I2cMenu : Menu
{
    public Config<bool> Stm32I2cSlave { get; private set; } = null!;
    public Stm32I2cI2cConfigurationH5SpecificMenu I2cConfigurationH5Specific { get; private set; } = null!;
    public Config<bool> Stm32I2cDyntimeo { get; private set; } = null!;
    public Config<int> Stm32I2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> Stm32I2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> Stm32I2ctimeosec { get; private set; } = null!;
    public Config<int> Stm32I2ctimeoms { get; private set; } = null!;
    public Config<int> Stm32I2ctimeoticks { get; private set; } = null!;
    public Config<bool> Stm32I2cAlt { get; private set; } = null!;
    public Config<bool> Stm32I2cDuty169 { get; private set; } = null!;
    public Config<bool> Stm32I2cDma { get; private set; } = null!;
    public Stm32I2cI2cSlaveConfigurationMenu I2cSlaveConfiguration { get; private set; } = null!;

    internal Stm32I2cMenu()
    {
        Stm32I2cSlave = this.Config<bool>("STM32_I2C_SLAVE")
            .Default(false);

        if (Symbols.Stm32HaveI2cH5.Value)
        {
            I2cConfigurationH5Specific = this.Add(new Stm32I2cI2cConfigurationH5SpecificMenu());
        }

        if (!Symbols.Stm32HaveI2cH5.Value)
        {
            if (Symbols.Stm32I2c.Value)
            {
                Stm32I2cDyntimeo = this.Config<bool>("STM32_I2C_DYNTIMEO")
                    .Prompt("Use dynamic timeouts");
            }

            if (Symbols.Stm32I2c.Value && Stm32I2cDyntimeo.Value)
            {
                Stm32I2cDyntimeoUsecperbyte = this.Config<int>("STM32_I2C_DYNTIMEO_USECPERBYTE")
                    .Prompt("Timeout Microseconds per Byte")
                    .Default(500);
            }

            if (Symbols.Stm32I2c.Value && Stm32I2cDyntimeo.Value)
            {
                Stm32I2cDyntimeoStartstop = this.Config<int>("STM32_I2C_DYNTIMEO_STARTSTOP")
                    .Prompt("Timeout for Start/Stop (Milliseconds)")
                    .Default(1000);
            }

            if (Symbols.Stm32I2c.Value)
            {
                Stm32I2ctimeosec = this.Config<int>("STM32_I2CTIMEOSEC")
                    .Prompt("Timeout seconds")
                    .Default(0);
            }

            if (Symbols.Stm32I2c.Value && !Stm32I2cDyntimeo.Value)
            {
                Stm32I2ctimeoms = this.Config<int>("STM32_I2CTIMEOMS")
                    .Prompt("Timeout Milliseconds")
                    .Default(500);
            }

            if (Symbols.Stm32I2c.Value && !Stm32I2cDyntimeo.Value)
            {
                Stm32I2ctimeoticks = this.Config<int>("STM32_I2CTIMEOTICKS")
                    .Prompt("Timeout for Done and Stop (ticks)")
                    .Default(500);
            }

            if (!Symbols.Stm32Stm32f30xx.Value && Symbols.Stm32CommonLegacy.Value)
            {
                Stm32I2cAlt = this.Config<bool>("STM32_I2C_ALT")
                    .Prompt("Alternate I2C implementation")
                    .Default(static () => Symbols.Stm32f1Performanceline.Raw)
                    .Help("This selection enables an alternative I2C driver.  This alternate\ndriver implements some rather complex workarounds for errata against\nthe STM32 F103 \"Performance Line\".  This selection is an option\nbecause: (1) It has not yet been fully verified and (2) It is not\ncertain that he scope of this workaround is needed only for the F103.");
            }

            if (Symbols.Stm32I2c.Value && Symbols.Stm32CommonLegacy.Value)
            {
                Stm32I2cDuty169 = this.Config<bool>("STM32_I2C_DUTY16_9")
                    .Prompt("Frequency with Tlow/Thigh = 16/9")
                    .Default(false);
            }

            if (Symbols.Stm32I2c.Value && Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value && !Symbols.I2cPolled.Value)
            {
                Stm32I2cDma = this.Config<bool>("STM32_I2C_DMA")
                    .Prompt("I2C DMA Support")
                    .Default(false)
                    .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value for the\nI2C dma streams, else the default priority level is set to medium.");
            }

            if (Stm32I2cSlave.Value)
            {
                I2cSlaveConfiguration = this.Add(new Stm32I2cI2cSlaveConfigurationMenu());
            }
        }
    }
}

internal sealed class Stm32I2cI2cConfigurationH5SpecificMenu : Menu
{
    public Stm32I2cClockSelectionMenu ClockSelection { get; private set; } = null!;
    public Stm32I2cRiseFallOverrideMenu RiseFallOverride { get; private set; } = null!;
    public Stm32I2cFilteringMenu Filtering { get; private set; } = null!;

    internal Stm32I2cI2cConfigurationH5SpecificMenu() : base("I2C Configuration H5-specific")
    {
        ClockSelection = this.Add(new Stm32I2cClockSelectionMenu());

        RiseFallOverride = this.Add(new Stm32I2cRiseFallOverrideMenu());

        Filtering = this.Add(new Stm32I2cFilteringMenu());
    }
}

internal sealed class Stm32I2cI2cSlaveConfigurationMenu : Menu
{
    public Config<Hex> Stm32I2cSlaveDefaultTx { get; private set; } = null!;
    public Config<bool> Stm32I2cSlaveUsewq { get; private set; } = null!;
    public Config<bool> Stm32I2cSlaveRetransfer { get; private set; } = null!;

    internal Stm32I2cI2cSlaveConfigurationMenu() : base("I2C Slave Configuration")
    {
        Stm32I2cSlaveDefaultTx = this.Config<Hex>("STM32_I2C_SLAVE_DEFAULT_TX")
            .Prompt("Default TX byte to be sent when the TX buffer is empty")
            .Default(static () => RuleValue.From("0xFF"));

        Stm32I2cSlaveUsewq = this.Config<bool>("STM32_I2C_SLAVE_USEWQ")
            .Prompt("Use work queue to delegate the isr completion status")
            .Default(false)
            .Help("With the current upperhalf I2C slave driver implementation, the user\nshould delegate the callback completion status using a work queue.\nHowever, work queues introduce a delay, so in certain scenarios\nit is better to use a custom driver without using a work queue.");

        Stm32I2cSlaveRetransfer = this.Config<bool>("STM32_I2C_SLAVE_RETRANSFER")
            .Prompt("The frame is retransferred when stop is issued beforehand")
            .Default(false)
            .Help("If stop is issued before the whole frame is transferred,\nthe tx pointer is reset to 0.");
    }
}

internal sealed class Stm32I2cClockSelectionMenu : Menu
{
    public enum I2c1InputClockSelection { Csi, Hsi, Pclk1, Pll3r }
    public enum I2c2InputClockSelection { Csi, Hsi, Pclk1, Pll3r }
    public enum I2c3InputClockSelection { Csi, Hsi, Pclk3, Pll3r }
    public enum I2c4InputClockSelection { Csi, Hsi, Pclk3, Pll3r }
    public Choice<I2c1InputClockSelection> SelectedI2c1InputClockSelection { get; private set; } = null!;
    public Choice<I2c2InputClockSelection> SelectedI2c2InputClockSelection { get; private set; } = null!;
    public Choice<I2c3InputClockSelection> SelectedI2c3InputClockSelection { get; private set; } = null!;
    public Choice<I2c4InputClockSelection> SelectedI2c4InputClockSelection { get; private set; } = null!;

    internal Stm32I2cClockSelectionMenu() : base("Clock Selection")
    {
        if (Symbols.Stm32I2c1.Value)
        {
            SelectedI2c1InputClockSelection = this.Choice<I2c1InputClockSelection>(choice =>
            {
                choice.Prompt("I2C1 Input Clock Selection");
                choice.Default(I2c1InputClockSelection.Pclk1);

                choice.Option(I2c1InputClockSelection.Csi, "STM32_I2C1_CLK_CSI", "CSI");

                choice.Option(I2c1InputClockSelection.Hsi, "STM32_I2C1_CLK_HSI", "HSI");

                choice.Option(I2c1InputClockSelection.Pclk1, "STM32_I2C1_CLK_PCLK1", "PCLK1");

                choice.Option(I2c1InputClockSelection.Pll3r, "STM32_I2C1_CLK_PLL3R", "PLL3R");
            });
        }

        if (Symbols.Stm32I2c2.Value)
        {
            SelectedI2c2InputClockSelection = this.Choice<I2c2InputClockSelection>(choice =>
            {
                choice.Prompt("I2C2 Input Clock Selection");
                choice.Default(I2c2InputClockSelection.Pclk1);

                choice.Option(I2c2InputClockSelection.Csi, "STM32_I2C2_CLK_CSI", "CSI");

                choice.Option(I2c2InputClockSelection.Hsi, "STM32_I2C2_CLK_HSI", "HSI");

                choice.Option(I2c2InputClockSelection.Pclk1, "STM32_I2C2_CLK_PCLK1", "PCLK1");

                choice.Option(I2c2InputClockSelection.Pll3r, "STM32_I2C2_CLK_PLL3R", "PLL3R");
            });
        }

        if (Symbols.Stm32I2c3.Value)
        {
            SelectedI2c3InputClockSelection = this.Choice<I2c3InputClockSelection>(choice =>
            {
                choice.Prompt("I2C3 Input Clock Selection");
                choice.Default(I2c3InputClockSelection.Pclk3);

                choice.Option(I2c3InputClockSelection.Csi, "STM32_I2C3_CLK_CSI", "CSI");

                choice.Option(I2c3InputClockSelection.Hsi, "STM32_I2C3_CLK_HSI", "HSI");

                choice.Option(I2c3InputClockSelection.Pclk3, "STM32_I2C3_CLK_PCLK3", "PCLK3");

                choice.Option(I2c3InputClockSelection.Pll3r, "STM32_I2C3_CLK_PLL3R", "PLL3R");
            });
        }

        if (Symbols.Stm32I2c4.Value)
        {
            SelectedI2c4InputClockSelection = this.Choice<I2c4InputClockSelection>(choice =>
            {
                choice.Prompt("I2C4 Input Clock Selection");
                choice.Default(I2c4InputClockSelection.Pclk3);

                choice.Option(I2c4InputClockSelection.Csi, "STM32_I2C4_CLK_CSI", "CSI");

                choice.Option(I2c4InputClockSelection.Hsi, "STM32_I2C4_CLK_HSI", "HSI");

                choice.Option(I2c4InputClockSelection.Pclk3, "STM32_I2C4_CLK_PCLK3", "PCLK3");

                choice.Option(I2c4InputClockSelection.Pll3r, "STM32_I2C4_CLK_PLL3R", "PLL3R");
            });
        }
    }
}

internal sealed class Stm32I2cRiseFallOverrideMenu : Menu
{
    public Config<bool> Stm32I2c1RfOverride { get; private set; } = null!;
    public Config<bool> Stm32I2c2RfOverride { get; private set; } = null!;
    public Config<bool> Stm32I2c3RfOverride { get; private set; } = null!;
    public Config<bool> Stm32I2c4RfOverride { get; private set; } = null!;
    public Stm32I2cRiseFallValuesMenu RiseFallValues { get; private set; } = null!;

    internal Stm32I2cRiseFallOverrideMenu() : base("Rise/Fall Override")
    {
        if (Symbols.Stm32I2c1.Value)
        {
            Stm32I2c1RfOverride = this.Config<bool>("STM32_I2C1_RF_OVERRIDE")
                .Prompt("I2C1")
                .Default(false);
        }

        if (Symbols.Stm32I2c2.Value)
        {
            Stm32I2c2RfOverride = this.Config<bool>("STM32_I2C2_RF_OVERRIDE")
                .Prompt("I2C2")
                .Default(false);
        }

        if (Symbols.Stm32I2c3.Value)
        {
            Stm32I2c3RfOverride = this.Config<bool>("STM32_I2C3_RF_OVERRIDE")
                .Prompt("I2C3")
                .Default(false);
        }

        if (Symbols.Stm32I2c4.Value)
        {
            Stm32I2c4RfOverride = this.Config<bool>("STM32_I2C4_RF_OVERRIDE")
                .Prompt("I2C4")
                .Default(false);
        }

        RiseFallValues = this.Add(new Stm32I2cRiseFallValuesMenu());
    }
}

internal sealed class Stm32I2cFilteringMenu : Menu
{
    public Stm32I2cDigitalFiltersMenu DigitalFilters { get; private set; } = null!;
    public Stm32I2cAnalogFiltersMenu AnalogFilters { get; private set; } = null!;

    internal Stm32I2cFilteringMenu() : base("Filtering")
    {
        DigitalFilters = this.Add(new Stm32I2cDigitalFiltersMenu());

        AnalogFilters = this.Add(new Stm32I2cAnalogFiltersMenu());
    }
}

internal sealed class Stm32I2cRiseFallValuesMenu : Menu
{
    public Config<int> Stm32I2c1Rise { get; private set; } = null!;
    public Config<int> Stm32I2c1Fall { get; private set; } = null!;
    public Config<int> Stm32I2c2Rise { get; private set; } = null!;
    public Config<int> Stm32I2c2Fall { get; private set; } = null!;
    public Config<int> Stm32I2c3Rise { get; private set; } = null!;
    public Config<int> Stm32I2c3Fall { get; private set; } = null!;
    public Config<int> Stm32I2c4Rise { get; private set; } = null!;
    public Config<int> Stm32I2c4Fall { get; private set; } = null!;

    internal Stm32I2cRiseFallValuesMenu() : base("Rise/Fall Values")
    {
        if (Symbols.Stm32I2c1RfOverride.Value)
        {
            Stm32I2c1Rise = this.Config<int>("STM32_I2C1_RISE")
                .Prompt("I2C1 Rise Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000"))
                .Default(20);
        }

        if (Symbols.Stm32I2c1RfOverride.Value)
        {
            Stm32I2c1Fall = this.Config<int>("STM32_I2C1_FALL")
                .Prompt("I2C1 Fall Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("300"))
                .Default(20);
        }

        if (Symbols.Stm32I2c2RfOverride.Value)
        {
            Stm32I2c2Rise = this.Config<int>("STM32_I2C2_RISE")
                .Prompt("I2C2 Rise Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000"))
                .Default(20);
        }

        if (Symbols.Stm32I2c2RfOverride.Value)
        {
            Stm32I2c2Fall = this.Config<int>("STM32_I2C2_FALL")
                .Prompt("I2C2 Fall Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("300"))
                .Default(20);
        }

        if (Symbols.Stm32I2c3RfOverride.Value)
        {
            Stm32I2c3Rise = this.Config<int>("STM32_I2C3_RISE")
                .Prompt("I2C3 Rise Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000"))
                .Default(20);
        }

        if (Symbols.Stm32I2c3RfOverride.Value)
        {
            Stm32I2c3Fall = this.Config<int>("STM32_I2C3_FALL")
                .Prompt("I2C3 Fall Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("300"))
                .Default(20);
        }

        if (Symbols.Stm32I2c4RfOverride.Value)
        {
            Stm32I2c4Rise = this.Config<int>("STM32_I2C4_RISE")
                .Prompt("I2C4 Rise Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000"))
                .Default(20);
        }

        if (Symbols.Stm32I2c4RfOverride.Value)
        {
            Stm32I2c4Fall = this.Config<int>("STM32_I2C4_FALL")
                .Prompt("I2C4 Fall Time (ns)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("300"))
                .Default(20);
        }
    }
}

internal sealed class Stm32I2cDigitalFiltersMenu : Menu
{
    public Config<int> Stm32I2c1Dnf { get; private set; } = null!;
    public Config<int> Stm32I2c2Dnf { get; private set; } = null!;
    public Config<int> Stm32I2c3Dnf { get; private set; } = null!;
    public Config<int> Stm32I2c4Dnf { get; private set; } = null!;

    internal Stm32I2cDigitalFiltersMenu() : base("Digital Filters")
    {
        if (Symbols.Stm32I2c1.Value)
        {
            Stm32I2c1Dnf = this.Config<int>("STM32_I2C1_DNF")
                .Prompt("I2C1 Digital Noise Filter")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Default(0);
        }

        if (Symbols.Stm32I2c2.Value)
        {
            Stm32I2c2Dnf = this.Config<int>("STM32_I2C2_DNF")
                .Prompt("I2C2 Digital Noise Filter")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Default(0);
        }

        if (Symbols.Stm32I2c3.Value)
        {
            Stm32I2c3Dnf = this.Config<int>("STM32_I2C3_DNF")
                .Prompt("I2C3 Digital Noise Filter")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Default(0);
        }

        if (Symbols.Stm32I2c4.Value)
        {
            Stm32I2c4Dnf = this.Config<int>("STM32_I2C4_DNF")
                .Prompt("I2C4 Digital Noise Filter")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                .Default(0);
        }
    }
}

internal sealed class Stm32I2cAnalogFiltersMenu : Menu
{
    public Config<int> Stm32I2c1Anfoff { get; private set; } = null!;
    public Config<int> Stm32I2c2Anfoff { get; private set; } = null!;
    public Config<int> Stm32I2c3Anfoff { get; private set; } = null!;
    public Config<int> Stm32I2c4Anfoff { get; private set; } = null!;

    internal Stm32I2cAnalogFiltersMenu() : base("Analog Filters")
    {
        if (Symbols.Stm32I2c1.Value)
        {
            Stm32I2c1Anfoff = this.Config<int>("STM32_I2C1_ANFOFF")
                .Prompt("Turn off I2C1 Analog Filter (0=on, 1=off)")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.Stm32I2c2.Value)
        {
            Stm32I2c2Anfoff = this.Config<int>("STM32_I2C2_ANFOFF")
                .Prompt("Turn off I2C2 Analog Filter (0=on, 1=off)")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.Stm32I2c3.Value)
        {
            Stm32I2c3Anfoff = this.Config<int>("STM32_I2C3_ANFOFF")
                .Prompt("Turn off I2C3 Analog Filter (0=on, 1=off)")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.Stm32I2c4.Value)
        {
            Stm32I2c4Anfoff = this.Config<int>("STM32_I2C4_ANFOFF")
                .Prompt("Turn off I2C4 Analog Filter (0=on, 1=off)")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }
    }
}
