using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32DacMenu : Menu
{
    public Config<bool> Stm32DacLlOps { get; private set; } = null!;
    public Config<bool> Stm32Dac1Dma { get; private set; } = null!;
    public Config<int> Stm32Dac1Timer { get; private set; } = null!;
    public Config<int> Stm32Dac1TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac1DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac2Dma { get; private set; } = null!;
    public Config<int> Stm32Dac2Timer { get; private set; } = null!;
    public Config<int> Stm32Dac2TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac2DmaBufferSize { get; private set; } = null!;
    public Stm32DacDacConfigurationMenu DacConfiguration { get; private set; } = null!;

    internal Stm32DacMenu()
    {
        Stm32DacLlOps = this.Config<bool>("STM32_DAC_LL_OPS")
            .Prompt("DAC low-level operations")
            .Default(false)
            .Help("Enable low-level DAC ops.");

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dac1.Value)
        {
            Stm32Dac1Dma = this.Config<bool>("STM32_DAC1_DMA")
                .Prompt("DAC1 DMA")
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer.  The DMA transfer could be\nsupported by an EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac1Dma.Value)
        {
            Stm32Dac1Timer = this.Config<int>("STM32_DAC1_TIMER")
                .Prompt("DAC1 timer")
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac1Dma.Value)
        {
            Stm32Dac1TimerFrequency = this.Config<int>("STM32_DAC1_TIMER_FREQUENCY")
                .Prompt("DAC1 timer frequency")
                .Default(100)
                .Help("DAC1 output frequency.  Default:  100Hz");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac1Dma.Value)
        {
            Stm32Dac1DmaBufferSize = this.Config<int>("STM32_DAC1_DMA_BUFFER_SIZE")
                .Prompt("DAC1 DMA buffer size")
                .Default(1);
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dac2.Value)
        {
            Stm32Dac2Dma = this.Config<bool>("STM32_DAC2_DMA")
                .Prompt("DAC2 DMA")
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer.  The DMA transfer could be\nsupported by an EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac2Dma.Value)
        {
            Stm32Dac2Timer = this.Config<int>("STM32_DAC2_TIMER")
                .Prompt("DAC2 timer")
                .Default(0)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac2Dma.Value)
        {
            Stm32Dac2TimerFrequency = this.Config<int>("STM32_DAC2_TIMER_FREQUENCY")
                .Prompt("DAC2 timer frequency")
                .Default(100)
                .Help("DAC2 output frequency.  Default:  100Hz");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Stm32Dac2Dma.Value)
        {
            Stm32Dac2DmaBufferSize = this.Config<int>("STM32_DAC2_DMA_BUFFER_SIZE")
                .Prompt("DAC2 DMA buffer size")
                .Default(1);
        }

        if (Symbols.Stm32Dac1.Value || Symbols.Stm32Dac2.Value || Symbols.Stm32Dac3.Value || Symbols.Stm32Dac4.Value)
        {
            DacConfiguration = this.Add(new Stm32DacDacConfigurationMenu());
        }
    }
}

internal sealed class Stm32DacDacConfigurationMenu : Menu
{
    public Config<int> Stm32Dac1ch1Mode { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch1Dma { get; private set; } = null!;
    public Config<int> Stm32Dac1ch1DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch1DmaExternal { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch1HrtimTrg1 { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch1HrtimTrg2 { get; private set; } = null!;
    public Config<int> Stm32Dac1ch1Timer { get; private set; } = null!;
    public Config<int> Stm32Dac1ch1TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac1ch2Mode { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch2Dma { get; private set; } = null!;
    public Config<int> Stm32Dac1ch2DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch2DmaExternal { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch2HrtimTrg1 { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch2HrtimTrg2 { get; private set; } = null!;
    public Config<int> Stm32Dac1ch2Timer { get; private set; } = null!;
    public Config<int> Stm32Dac1ch2TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac2ch1Mode { get; private set; } = null!;
    public Config<bool> Stm32Dac2ch1Dma { get; private set; } = null!;
    public Config<int> Stm32Dac2ch1DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac2ch1DmaExternal { get; private set; } = null!;
    public Config<bool> Stm32Dac2ch1HrtimTrg3 { get; private set; } = null!;
    public Config<int> Stm32Dac2ch1Timer { get; private set; } = null!;
    public Config<int> Stm32Dac2ch1TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac3ch1Mode { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch1Dma { get; private set; } = null!;
    public Config<int> Stm32Dac3ch1DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch1DmaExternal { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch1HrtimTrg3 { get; private set; } = null!;
    public Config<int> Stm32Dac3ch1Timer { get; private set; } = null!;
    public Config<int> Stm32Dac3ch1TimerFrequency { get; private set; } = null!;
    public Config<int> Stm32Dac3ch2Mode { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch2Dma { get; private set; } = null!;
    public Config<int> Stm32Dac3ch2DmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch2DmaExternal { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch2HrtimTrg3 { get; private set; } = null!;
    public Config<int> Stm32Dac3ch2Timer { get; private set; } = null!;
    public Config<int> Stm32Dac3ch2TimerFrequency { get; private set; } = null!;

    internal Stm32DacDacConfigurationMenu() : base("DAC Configuration")
    {
        if (Symbols.Stm32Dac1ch1.Value && Symbols.Stm32HaveIpDacM3m4V2.Value)
        {
            Stm32Dac1ch1Mode = this.Config<int>("STM32_DAC1CH1_MODE")
                .Prompt("DAC1CH1 channel mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("\u2013 DAC channel in Normal mode\n        0: DAC channel is connected to external pin with Buffer enabled\n        1: DAC channel is connected to external pin and to on chip peripherals with buffer enabled\n        2: DAC channel2 is connected to external pin with buffer disabled\n        3: DAC channel is connected to on chip peripherals with Buffer disabled\n- DAC channel in Sample and hold mode\n        4: DAC channel is connected to external pin with Buffer enabled\n        5: DAC channel is connected to external pin and to on chip peripherals with Buffer enabled\n        6: DAC channel is connected to external pin and to on chip peripherals with Buffer disabled\n        7: DAC channel is connected to on chip peripherals with Buffer disabled");
        }

        if (Symbols.Stm32Dac1ch1.Value)
        {
            Stm32Dac1ch1Dma = this.Config<bool>("STM32_DAC1CH1_DMA")
                .Prompt("DAC1CH1 DMA")
                .Default(false)
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer.  The DMA transfer could be\nsupported by and EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Stm32Dac1ch1Dma.Value)
        {
            Stm32Dac1ch1DmaBufferSize = this.Config<int>("STM32_DAC1CH1_DMA_BUFFER_SIZE")
                .Prompt("DAC1CH1 DMA buffer size")
                .Default(256);

            Stm32Dac1ch1DmaExternal = this.Config<bool>("STM32_DAC1CH1_DMA_EXTERNAL")
                .Prompt("DAC1CH1 DMA External Trigger")
                .Default(false);

            if (Symbols.Stm32HrtimDac.Value)
            {
                Stm32Dac1ch1HrtimTrg1 = this.Config<bool>("STM32_DAC1CH1_HRTIM_TRG1")
                    .Prompt("DAC1CH1 HRTIM Trigger 1")
                    .Default(false);

                Stm32Dac1ch1HrtimTrg2 = this.Config<bool>("STM32_DAC1CH1_HRTIM_TRG2")
                    .Prompt("DAC1CH1 HRTIM Trigger 2")
                    .Default(false);
            }

            if (!Stm32Dac1ch1DmaExternal.Value)
            {
                Stm32Dac1ch1Timer = this.Config<int>("STM32_DAC1CH1_TIMER")
                    .Prompt("DAC1CH1 timer")
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
            }

            if (!Stm32Dac1ch1DmaExternal.Value)
            {
                Stm32Dac1ch1TimerFrequency = this.Config<int>("STM32_DAC1CH1_TIMER_FREQUENCY")
                    .Prompt("DAC1CH1 timer frequency")
                    .Default(0);
            }
        }

        if (Symbols.Stm32Dac1ch2.Value && Symbols.Stm32HaveIpDacM3m4V2.Value)
        {
            Stm32Dac1ch2Mode = this.Config<int>("STM32_DAC1CH2_MODE")
                .Prompt("DAC1CH2 channel mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("\u2013 DAC channel in Normal mode\n        0: DAC channel is connected to external pin with Buffer enabled\n        1: DAC channel is connected to external pin and to on chip peripherals with buffer enabled\n        2: DAC channel2 is connected to external pin with buffer disabled\n        3: DAC channel is connected to on chip peripherals with Buffer disabled\n- DAC channel in Sample and hold mode\n        4: DAC channel is connected to external pin with Buffer enabled\n        5: DAC channel is connected to external pin and to on chip peripherals with Buffer enabled\n        6: DAC channel is connected to external pin and to on chip peripherals with Buffer disabled\n        7: DAC channel is connected to on chip peripherals with Buffer disabled");
        }

        if (Symbols.Stm32Dac1ch2.Value)
        {
            Stm32Dac1ch2Dma = this.Config<bool>("STM32_DAC1CH2_DMA")
                .Prompt("DAC1CH2 DMA")
                .Default(false)
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer.  The DMA transfer could be\nsupported by and EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Stm32Dac1ch2Dma.Value)
        {
            Stm32Dac1ch2DmaBufferSize = this.Config<int>("STM32_DAC1CH2_DMA_BUFFER_SIZE")
                .Prompt("DAC1CH2 DMA buffer size")
                .Default(256);

            Stm32Dac1ch2DmaExternal = this.Config<bool>("STM32_DAC1CH2_DMA_EXTERNAL")
                .Prompt("DAC1CH2 DMA External Trigger")
                .Default(false);

            if (Symbols.Stm32HrtimDac.Value)
            {
                Stm32Dac1ch2HrtimTrg1 = this.Config<bool>("STM32_DAC1CH2_HRTIM_TRG1")
                    .Prompt("DAC1CH2 HRTIM Trigger 1")
                    .Default(false);

                Stm32Dac1ch2HrtimTrg2 = this.Config<bool>("STM32_DAC1CH2_HRTIM_TRG2")
                    .Prompt("DAC1CH2 HRTIM Trigger 2")
                    .Default(false);
            }

            if (!Stm32Dac1ch2DmaExternal.Value)
            {
                Stm32Dac1ch2Timer = this.Config<int>("STM32_DAC1CH2_TIMER")
                    .Prompt("DAC1CH2 timer")
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
            }

            if (!Stm32Dac1ch2DmaExternal.Value)
            {
                Stm32Dac1ch2TimerFrequency = this.Config<int>("STM32_DAC1CH2_TIMER_FREQUENCY")
                    .Prompt("DAC1CH2 timer frequency")
                    .Default(0);
            }
        }

        if (Symbols.Stm32Dac2ch1.Value && Symbols.Stm32HaveIpDacM3m4V2.Value)
        {
            Stm32Dac2ch1Mode = this.Config<int>("STM32_DAC2CH1_MODE")
                .Prompt("DAC2CH1 channel mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("\u2013 DAC channel in Normal mode\n        0: DAC channel is connected to external pin with Buffer enabled\n        1: DAC channel is connected to external pin and to on chip peripherals with buffer enabled\n        2: DAC channel2 is connected to external pin with buffer disabled\n        3: DAC channel is connected to on chip peripherals with Buffer disabled\n- DAC channel in Sample and hold mode\n        4: DAC channel is connected to external pin with Buffer enabled\n        5: DAC channel is connected to external pin and to on chip peripherals with Buffer enabled\n        6: DAC channel is connected to external pin and to on chip peripherals with Buffer disabled\n        7: DAC channel is connected to on chip peripherals with Buffer disabled");
        }

        if (Symbols.Stm32Dac2ch1.Value)
        {
            Stm32Dac2ch1Dma = this.Config<bool>("STM32_DAC2CH1_DMA")
                .Prompt("DAC2CH1 DMA")
                .Default(false)
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer.  The DMA transfer could be\nsupported by and EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Stm32Dac2ch1Dma.Value)
        {
            Stm32Dac2ch1DmaBufferSize = this.Config<int>("STM32_DAC2CH1_DMA_BUFFER_SIZE")
                .Prompt("DAC2CH1 DMA buffer size")
                .Default(256);

            Stm32Dac2ch1DmaExternal = this.Config<bool>("STM32_DAC2CH1_DMA_EXTERNAL")
                .Prompt("DAC2CH1 DMA External Trigger")
                .Default(false);

            if (Symbols.Stm32HrtimDac.Value)
            {
                Stm32Dac2ch1HrtimTrg3 = this.Config<bool>("STM32_DAC2CH1_HRTIM_TRG3")
                    .Prompt("DAC2CH1 HRTIM Trigger 3")
                    .Default(false);
            }

            if (!Stm32Dac2ch1DmaExternal.Value)
            {
                Stm32Dac2ch1Timer = this.Config<int>("STM32_DAC2CH1_TIMER")
                    .Prompt("DAC2CH1 timer")
                    .Default(0)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
            }

            if (!Stm32Dac2ch1DmaExternal.Value)
            {
                Stm32Dac2ch1TimerFrequency = this.Config<int>("STM32_DAC2CH1_TIMER_FREQUENCY")
                    .Prompt("DAC2CH1 timer frequency")
                    .Default(0);
            }
        }

        if (Symbols.Stm32Dac3ch1.Value && Symbols.Stm32HaveIpDacM3m4V2.Value)
        {
            Stm32Dac3ch1Mode = this.Config<int>("STM32_DAC3CH1_MODE")
                .Prompt("DAC3CH1 channel mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("\u2013 DAC channel in Normal mode\n        0: DAC channel is connected to external pin with Buffer enabled\n        1: DAC channel is connected to external pin and to on chip peripherals with buffer enabled\n        2: DAC channel is connected to external pin with buffer disabled\n        3: DAC channel is connected to on chip peripherals with Buffer disabled\n- DAC channel in Sample and hold mode\n        4: DAC channel is connected to external pin with Buffer enabled\n        5: DAC channel is connected to external pin and to on chip peripherals with Buffer enabled\n        6: DAC channel is connected to external pin and to on chip peripherals with Buffer disabled\n        7: DAC channel is connected to on chip peripherals with Buffer disabled");
        }

        if (Symbols.Stm32Dac3ch1.Value)
        {
            Stm32Dac3ch1Dma = this.Config<bool>("STM32_DAC3CH1_DMA")
                .Prompt("DAC3CH1 DMA")
                .Default(false)
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer. The DMA transfer could be\nsupported by an EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Stm32Dac3ch1Dma.Value)
        {
            Stm32Dac3ch1DmaBufferSize = this.Config<int>("STM32_DAC3CH1_DMA_BUFFER_SIZE")
                .Prompt("DAC3CH1 DMA buffer size")
                .Default(256);

            Stm32Dac3ch1DmaExternal = this.Config<bool>("STM32_DAC3CH1_DMA_EXTERNAL")
                .Prompt("DAC3CH1 DMA External Trigger")
                .Default(false);

            if (Symbols.Stm32HrtimDac.Value)
            {
                Stm32Dac3ch1HrtimTrg3 = this.Config<bool>("STM32_DAC3CH1_HRTIM_TRG3")
                    .Prompt("DAC3CH1 HRTIM Trigger 3")
                    .Default(false);
            }

            if (!Stm32Dac3ch1DmaExternal.Value)
            {
                Stm32Dac3ch1Timer = this.Config<int>("STM32_DAC3CH1_TIMER")
                    .Prompt("DAC3CH1 timer")
                    .Default(0)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
            }

            if (!Stm32Dac3ch1DmaExternal.Value)
            {
                Stm32Dac3ch1TimerFrequency = this.Config<int>("STM32_DAC3CH1_TIMER_FREQUENCY")
                    .Prompt("DAC3CH1 timer frequency")
                    .Default(0);
            }
        }

        if (Symbols.Stm32Dac3ch2.Value && Symbols.Stm32HaveIpDacM3m4V2.Value)
        {
            Stm32Dac3ch2Mode = this.Config<int>("STM32_DAC3CH2_MODE")
                .Prompt("DAC3CH2 channel mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("\u2013 DAC channel in Normal mode\n        0: DAC channel is connected to external pin with Buffer enabled\n        1: DAC channel is connected to external pin and to on chip peripherals with buffer enabled\n        2: DAC channel2 is connected to external pin with buffer disabled\n        3: DAC channel is connected to on chip peripherals with Buffer disabled\n- DAC channel in Sample and hold mode\n        4: DAC channel is connected to external pin with Buffer enabled\n        5: DAC channel is connected to external pin and to on chip peripherals with Buffer enabled\n        6: DAC channel is connected to external pin and to on chip peripherals with Buffer disabled\n        7: DAC channel is connected to on chip peripherals with Buffer disabled");
        }

        if (Symbols.Stm32Dac3ch2.Value)
        {
            Stm32Dac3ch2Dma = this.Config<bool>("STM32_DAC3CH2_DMA")
                .Prompt("DAC3CH2 DMA")
                .Default(false)
                .Help("If DMA is selected, then a timer and output frequency must also be\nprovided to support the DMA transfer. The DMA transfer could be\nsupported by an EXTI trigger, but this feature is not currently\nsupported by the driver.");
        }

        if (Stm32Dac3ch2Dma.Value)
        {
            Stm32Dac3ch2DmaBufferSize = this.Config<int>("STM32_DAC3CH2_DMA_BUFFER_SIZE")
                .Prompt("DAC3CH2 DMA buffer size")
                .Default(256);

            Stm32Dac3ch2DmaExternal = this.Config<bool>("STM32_DAC3CH2_DMA_EXTERNAL")
                .Prompt("DAC3CH1 DMA External Trigger")
                .Default(false);

            if (Symbols.Stm32HrtimDac.Value)
            {
                Stm32Dac3ch2HrtimTrg3 = this.Config<bool>("STM32_DAC3CH2_HRTIM_TRG3")
                    .Prompt("DAC3CH2 HRTIM Trigger 3")
                    .Default(false);
            }

            if (!Stm32Dac3ch2DmaExternal.Value)
            {
                Stm32Dac3ch2Timer = this.Config<int>("STM32_DAC3CH2_TIMER")
                    .Prompt("DAC3CH2 timer")
                    .Default(0)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("8"));
            }

            if (!Stm32Dac3ch2DmaExternal.Value)
            {
                Stm32Dac3ch2TimerFrequency = this.Config<int>("STM32_DAC3CH2_TIMER_FREQUENCY")
                    .Prompt("DAC3CH2 timer frequency")
                    .Default(0);
            }
        }
    }
}
