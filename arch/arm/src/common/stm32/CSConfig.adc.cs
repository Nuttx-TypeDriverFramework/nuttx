using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32AdcMenu : Menu
{
    public Config<bool> Stm32Adc1HaveTimerFreq { get; private set; } = null!;
    public Config<bool> Stm32Adc1HaveTimtrig { get; private set; } = null!;
    public Config<bool> Stm32Adc2HaveTimerFreq { get; private set; } = null!;
    public Config<bool> Stm32Adc2HaveTimtrig { get; private set; } = null!;
    public Config<bool> Stm32Adc3HaveTimtrig { get; private set; } = null!;
    public Config<bool> Stm32Adc1HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Adc2HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Adc3HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Adc4HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Adc5HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Adc4HaveTimer { get; private set; } = null!;
    public Config<bool> Stm32Adc5HaveTimer { get; private set; } = null!;
    public Config<bool> Stm32Adc1HaveOutputDfsdm { get; private set; } = null!;
    public Config<bool> Stm32Adc2HaveOutputDfsdm { get; private set; } = null!;
    public Config<bool> Stm32Adc3HaveOutputDfsdm { get; private set; } = null!;
    public Config<bool> Stm32Adc1HaveTimer { get; private set; } = null!;
    public Config<bool> Stm32Adc2HaveTimer { get; private set; } = null!;
    public Config<bool> Stm32Adc3HaveTimer { get; private set; } = null!;
    public Stm32AdcStm32l4AdcConfigurationMenu Stm32l4AdcConfiguration { get; private set; } = null!;
    public Stm32AdcAdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Config<int> Stm32Adc1SampleFrequency { get; private set; } = null!;
    public Config<int> Stm32Adc1Timtrig { get; private set; } = null!;
    public Config<int> Stm32Adc2SampleFrequency { get; private set; } = null!;
    public Config<int> Stm32Adc2Timtrig { get; private set; } = null!;
    public Config<int> Stm32Adc3SampleFrequency { get; private set; } = null!;
    public Config<int> Stm32Adc3Timtrig { get; private set; } = null!;
    public Config<int> Stm32Adc1Resolution { get; private set; } = null!;
    public Config<int> Stm32Adc2Resolution { get; private set; } = null!;
    public Config<int> Stm32Adc3Resolution { get; private set; } = null!;
    public Config<int> Stm32AdcMaxSamples { get; private set; } = null!;
    public Config<bool> Stm32AdcNoStartupConv { get; private set; } = null!;
    public Config<bool> Stm32AdcNoirq { get; private set; } = null!;
    public Config<bool> Stm32AdcLlOps { get; private set; } = null!;
    public Config<bool> Stm32AdcChangeSampletime { get; private set; } = null!;
    public Config<bool> Stm32AdcOversample { get; private set; } = null!;
    public Config<bool> Stm32AdcTovs { get; private set; } = null!;
    public Config<int> Stm32AdcOvsr { get; private set; } = null!;
    public Config<int> Stm32AdcOvss { get; private set; } = null!;
    public Config<bool> Stm32Adc1Dma { get; private set; } = null!;
    public Config<bool> Stm32Adc1Scan { get; private set; } = null!;
    public Config<int> Stm32Adc1DmaCfg { get; private set; } = null!;
    public Config<int> Stm32Adc1DmaBatch { get; private set; } = null!;
    public Config<int> Stm32Adc1AniocTrigger { get; private set; } = null!;
    public Config<bool> Stm32Adc2Dma { get; private set; } = null!;
    public Config<bool> Stm32Adc2Scan { get; private set; } = null!;
    public Config<int> Stm32Adc2DmaCfg { get; private set; } = null!;
    public Config<int> Stm32Adc2DmaBatch { get; private set; } = null!;
    public Config<int> Stm32Adc2AniocTrigger { get; private set; } = null!;
    public Config<bool> Stm32Adc3Dma { get; private set; } = null!;
    public Config<bool> Stm32Adc3Scan { get; private set; } = null!;
    public Config<int> Stm32Adc3DmaCfg { get; private set; } = null!;
    public Config<int> Stm32Adc3DmaBatch { get; private set; } = null!;
    public Config<int> Stm32Adc3AniocTrigger { get; private set; } = null!;
    public Config<int> Stm32Adc1InjectedChan { get; private set; } = null!;
    public Config<int> Stm32Adc2InjectedChan { get; private set; } = null!;
    public Config<int> Stm32Adc3InjectedChan { get; private set; } = null!;
    public Config<bool> Stm32Adc1Extsel { get; private set; } = null!;
    public Config<bool> Stm32Adc2Extsel { get; private set; } = null!;
    public Config<bool> Stm32Adc3Extsel { get; private set; } = null!;
    public Config<bool> Stm32Adc1Jextsel { get; private set; } = null!;
    public Config<bool> Stm32Adc2Jextsel { get; private set; } = null!;
    public Config<bool> Stm32Adc3Jextsel { get; private set; } = null!;
    public Config<bool> Stm32Dac1OutputAdc { get; private set; } = null!;
    public Config<bool> Stm32Dac2OutputAdc { get; private set; } = null!;
    public Config<bool> Stm32Adc1OutputDfsdm { get; private set; } = null!;
    public Config<bool> Stm32Adc2OutputDfsdm { get; private set; } = null!;
    public Config<bool> Stm32Adc3OutputDfsdm { get; private set; } = null!;
    public Config<int> Stm32Adc4Resolution { get; private set; } = null!;
    public Config<int> Stm32Adc5Resolution { get; private set; } = null!;
    public Config<bool> Stm32Adc4Dma { get; private set; } = null!;
    public Config<int> Stm32Adc4DmaCfg { get; private set; } = null!;
    public Config<int> Stm32Adc4DmaBatch { get; private set; } = null!;
    public Config<int> Stm32Adc4AniocTrigger { get; private set; } = null!;
    public Config<bool> Stm32Adc5Dma { get; private set; } = null!;
    public Config<int> Stm32Adc5DmaCfg { get; private set; } = null!;
    public Config<int> Stm32Adc5DmaBatch { get; private set; } = null!;
    public Config<int> Stm32Adc4InjectedChan { get; private set; } = null!;
    public Config<int> Stm32Adc5InjectedChan { get; private set; } = null!;
    public Config<bool> Stm32Adc4Extsel { get; private set; } = null!;
    public Config<bool> Stm32Adc5Extsel { get; private set; } = null!;
    public Config<bool> Stm32Adc4Jextsel { get; private set; } = null!;
    public Config<bool> Stm32Adc5Jextsel { get; private set; } = null!;
    public Config<bool> Stm32Adc1Continuous { get; private set; } = null!;

    internal Stm32AdcMenu()
    {
        Stm32Adc1HaveTimerFreq = this.Config<bool>("STM32_ADC1_HAVE_TIMER_FREQ")
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Tim.Value && Symbols.Stm32Adc1HaveTimer.Value)
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL4H5L5U5.Value) && Symbols.Stm32Adc1HaveTimer.Value);

        Stm32Adc1HaveTimtrig = this.Config<bool>("STM32_ADC1_HAVE_TIMTRIG")
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Tim.Value && Symbols.Stm32Adc1HaveTimer.Value)
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.Stm32CommonF7H7.Value) && Symbols.Stm32Adc1HaveTimer.Value)
            .Default(true, when: static () => (Symbols.ArchChipStm32h5.Value || Symbols.Stm32CommonL5U5.Value) && Symbols.Stm32Adc1HaveTimer.Value);

        Stm32Adc2HaveTimerFreq = this.Config<bool>("STM32_ADC2_HAVE_TIMER_FREQ")
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Tim.Value && Symbols.Stm32Adc2HaveTimer.Value)
            .Default(true, when: static () => (Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL4H5L5U5.Value) && Symbols.Stm32Adc2HaveTimer.Value);

        Stm32Adc2HaveTimtrig = this.Config<bool>("STM32_ADC2_HAVE_TIMTRIG")
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Tim.Value && Symbols.Stm32Adc2HaveTimer.Value)
            .Default(true, when: static () => Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Adc2HaveTimer.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Adc2HaveTimer.Value);

        Stm32Adc3HaveTimtrig = this.Config<bool>("STM32_ADC3_HAVE_TIMTRIG")
            .Default(true, when: static () => (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Tim.Value && Symbols.Stm32Adc3HaveTimer.Value)
            .Default(true, when: static () => (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32Adc3HaveTimer.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Adc3HaveTimer.Value);

        Stm32Adc1HaveDma = this.Config<bool>("STM32_ADC1_HAVE_DMA");

        Stm32Adc2HaveDma = this.Config<bool>("STM32_ADC2_HAVE_DMA");

        Stm32Adc3HaveDma = this.Config<bool>("STM32_ADC3_HAVE_DMA");

        Stm32Adc4HaveDma = this.Config<bool>("STM32_ADC4_HAVE_DMA");

        Stm32Adc5HaveDma = this.Config<bool>("STM32_ADC5_HAVE_DMA");

        Stm32Adc4HaveTimer = this.Config<bool>("STM32_ADC4_HAVE_TIMER");

        Stm32Adc5HaveTimer = this.Config<bool>("STM32_ADC5_HAVE_TIMER");

        Stm32Adc1HaveOutputDfsdm = this.Config<bool>("STM32_ADC1_HAVE_OUTPUT_DFSDM");

        Stm32Adc2HaveOutputDfsdm = this.Config<bool>("STM32_ADC2_HAVE_OUTPUT_DFSDM");

        Stm32Adc3HaveOutputDfsdm = this.Config<bool>("STM32_ADC3_HAVE_OUTPUT_DFSDM");

        Stm32Adc1HaveTimer = this.Config<bool>("STM32_ADC1_HAVE_TIMER");

        Stm32Adc2HaveTimer = this.Config<bool>("STM32_ADC2_HAVE_TIMER");

        Stm32Adc3HaveTimer = this.Config<bool>("STM32_ADC3_HAVE_TIMER");

        if (Symbols.Stm32HaveAdcL4.Value && Symbols.Stm32Adc.Value)
        {
            Stm32l4AdcConfiguration = this.Add(new Stm32AdcStm32l4AdcConfigurationMenu());
        }

        if (Symbols.Stm32HaveAdcH5.Value && Symbols.Stm32Adc.Value)
        {
            AdcConfiguration = this.Add(new Stm32AdcAdcConfigurationMenu());
        }

        if (Stm32Adc1HaveTimerFreq.Value)
        {
            Stm32Adc1SampleFrequency = this.Config<int>("STM32_ADC1_SAMPLE_FREQUENCY")
                .Prompt("ADC1 Sampling Frequency")
                .Default(100)
                .Help("ADC1 sampling frequency.  Default:  100Hz");
        }

        if (Stm32Adc1HaveTimtrig.Value)
        {
            Stm32Adc1Timtrig = this.Config<int>("STM32_ADC1_TIMTRIG")
                .Prompt("ADC1 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo.Value)
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO 5:TRGO2");
        }

        if (Stm32Adc2HaveTimerFreq.Value)
        {
            Stm32Adc2SampleFrequency = this.Config<int>("STM32_ADC2_SAMPLE_FREQUENCY")
                .Prompt("ADC2 Sampling Frequency")
                .Default(100)
                .Help("ADC2 sampling frequency.  Default:  100Hz");
        }

        if (Stm32Adc2HaveTimtrig.Value)
        {
            Stm32Adc2Timtrig = this.Config<int>("STM32_ADC2_TIMTRIG")
                .Prompt("ADC2 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo.Value)
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO 5:TRGO2");
        }

        if (Stm32Adc3HaveTimtrig.Value)
        {
            Stm32Adc3SampleFrequency = this.Config<int>("STM32_ADC3_SAMPLE_FREQUENCY")
                .Prompt("ADC3 Sampling Frequency")
                .Default(100)
                .Help("ADC3 sampling frequency.  Default:  100Hz");
        }

        if (Stm32Adc3HaveTimtrig.Value && !Symbols.ArchChipStm32l4.Value)
        {
            Stm32Adc3Timtrig = this.Config<int>("STM32_ADC3_TIMTRIG")
                .Prompt("ADC3 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveAdcTimtrigTrgo.Value)
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO 5:TRGO2");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Resolution = this.Config<int>("STM32_ADC1_RESOLUTION")
                .Prompt("ADC1 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC1 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Resolution = this.Config<int>("STM32_ADC2_RESOLUTION")
                .Prompt("ADC2 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC2 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3Resolution = this.Config<int>("STM32_ADC3_RESOLUTION")
                .Prompt("ADC3 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC3 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.Stm32Adc.Value)
        {
            Stm32AdcMaxSamples = this.Config<int>("STM32_ADC_MAX_SAMPLES")
                .Prompt("The maximum number of channels that can be sampled")
                .Default(1, when: static () => Symbols.Stm32HaveIpAdcM0V1.Value && !Symbols.Stm32Adc1Dma.Value)
                .Default(16)
                .Help("The maximum number of samples which can be handled without\noverrun depends on various factors. This is the user's\nresponsibility to correctly select this value.\nSince the interface to update the sampling time is available\nfor all supported devices, the user can change the default\nvalues in the board initialization logic and avoid ADC overrun.");
        }

        if (Symbols.Stm32Adc.Value)
        {
            Stm32AdcNoStartupConv = this.Config<bool>("STM32_ADC_NO_STARTUP_CONV")
                .Prompt("Do not start conversion when opening ADC device")
                .Help("Do not start conversion when opening ADC device.");
        }

        if (Symbols.Stm32Adc.Value)
        {
            Stm32AdcNoirq = this.Config<bool>("STM32_ADC_NOIRQ")
                .Prompt("Do not use default ADC interrupts")
                .Help("Do not use default ADC interrupts handlers.");
        }

        if (Symbols.Stm32Adc.Value)
        {
            Stm32AdcLlOps = this.Config<bool>("STM32_ADC_LL_OPS")
                .Prompt("ADC low-level operations")
                .Help("Enable low-level ADC ops.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.ArchChipStm32f7.Value) && Stm32AdcLlOps.Value)
        {
            Stm32AdcChangeSampletime = this.Config<bool>("STM32_ADC_CHANGE_SAMPLETIME")
                .Prompt("ADC sample time configuration")
                .Help("Enable ADC sample time configuration (SMPRx registers).");
        }

        if (Symbols.Stm32Adc1.Value && Symbols.Stm32HaveAdcOversample.Value)
        {
            Stm32AdcOversample = this.Config<bool>("STM32_ADC_OVERSAMPLE")
                .Prompt("Enable ADC hardware oversampling support")
                .Help("Enable the on-chip ADC oversampling/accumulation block (CFGR2.OVSE).\nOnly STM32G0 and STM32L0 series include this hardware block.");
        }

        if (Stm32AdcOversample.Value)
        {
            Stm32AdcTovs = this.Config<bool>("STM32_ADC_TOVS")
                .Prompt("Enable triggered oversampling (CFGR2.TOVS)")
                .Help("If set, oversampling will only occur when a trigger event occurs.\nIf not set, oversampling occurs continuously (TOVS=0).");

            Stm32AdcOvsr = this.Config<int>("STM32_ADC_OVSR")
                .Prompt("Oversampling ratio (CFGR2.OVSR)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Sets the oversampling ratio as 2^(OVSR+1). For example:\n0 -> 2x\n1 -> 4x\n2 -> 8x\n...\n7 -> 256x");

            Stm32AdcOvss = this.Config<int>("STM32_ADC_OVSS")
                .Prompt("Oversampling right-shift bits (CFGR2.OVSS)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("Sets how many bits the accumulated result is right-shifted.\nMax of 8-bits.");
        }

        if ((RuleValue)((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && Stm32Adc1HaveDma.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Adc.Raw & Symbols.Stm32Adc1.Raw & Symbols.Experimental.Raw | (RuleValue)(Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value) | (RuleValue)(Symbols.ArchChipStm32h5.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && Symbols.Stm32Dma.Value))
        {
            Stm32Adc1Dma = this.Config<bool>("STM32_ADC1_DMA")
                .Prompt("ADC1 DMA")
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Scan = this.Config<bool>("STM32_ADC1_SCAN")
                .Prompt("ADC1 scan mode")
                .Default(() => Stm32Adc1Dma.Value);
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value) && Symbols.Stm32Adc.Value && Stm32Adc1Dma.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Adc.Value && Stm32Adc1Dma.Value)
        {
            Stm32Adc1DmaCfg = this.Config<int>("STM32_ADC1_DMA_CFG")
                .Prompt("ADC1 DMA configuration")
                .Default(1, when: static () => Symbols.ArchChipStm32l4.Value)
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("0 - ADC1 DMA in One Shot Mode, 1 - ADC1 DMA in Circular Mode");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && Stm32Adc1Dma.Value)
        {
            Stm32Adc1DmaBatch = this.Config<int>("STM32_ADC1_DMA_BATCH")
                .Prompt("ADC1 DMA number of conversions")
                .Default(1)
                .Help("This option allows you to select the number of regular group conversions\nthat will trigger a DMA callback transerring data to the upper-half driver.\nBy default, this value is 1, which means that data is transferred after\neach group conversion.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1AniocTrigger = this.Config<int>("STM32_ADC1_ANIOC_TRIGGER")
                .Prompt("ADC1 software trigger (ANIOC_TRIGGER) configuration")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if ((RuleValue)((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && Stm32Adc2HaveDma.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Adc.Raw & Symbols.Stm32Adc2.Raw & Symbols.Experimental.Raw | (RuleValue)(Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value) | (RuleValue)(Symbols.ArchChipStm32h5.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && Symbols.Stm32Dma.Value))
        {
            Stm32Adc2Dma = this.Config<bool>("STM32_ADC2_DMA")
                .Prompt("ADC2 DMA")
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Scan = this.Config<bool>("STM32_ADC2_SCAN")
                .Prompt("ADC2 scan mode")
                .Default(() => Stm32Adc2Dma.Value);
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Stm32Adc2Dma.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32Adc.Value && Stm32Adc2Dma.Value || Symbols.ArchChipStm32h5.Value && Symbols.Stm32Adc.Value && Stm32Adc2Dma.Value && Symbols.Stm32Dma.Value)
        {
            Stm32Adc2DmaCfg = this.Config<int>("STM32_ADC2_DMA_CFG")
                .Prompt("ADC2 DMA configuration")
                .Default(1, when: static () => Symbols.ArchChipStm32l4.Value)
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("0 - ADC2 DMA in One Shot Mode, 1 - ADC2 DMA in Circular Mode");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && Stm32Adc2Dma.Value)
        {
            Stm32Adc2DmaBatch = this.Config<int>("STM32_ADC2_DMA_BATCH")
                .Prompt("ADC2 DMA number of conversions")
                .Default(1)
                .Help("This option allows you to select the number of regular group conversions\nthat will trigger a DMA callback transerring data to the upper-half driver.\nBy default, this value is 1, which means that data is transferred after\neach group conversion.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2AniocTrigger = this.Config<int>("STM32_ADC2_ANIOC_TRIGGER")
                .Prompt("ADC2 software trigger (ANIOC_TRIGGER) configuration")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if ((RuleValue)((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value && Stm32Adc3HaveDma.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Adc.Raw & Symbols.Stm32Adc3.Raw & Symbols.Experimental.Raw | (RuleValue)(Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value))
        {
            Stm32Adc3Dma = this.Config<bool>("STM32_ADC3_DMA")
                .Prompt("ADC3 DMA")
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value && Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3Scan = this.Config<bool>("STM32_ADC3_SCAN")
                .Prompt("ADC3 scan mode")
                .Default(() => Stm32Adc3Dma.Value);
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32Adc.Value && Stm32Adc3Dma.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32Adc.Value && Stm32Adc3Dma.Value)
        {
            Stm32Adc3DmaCfg = this.Config<int>("STM32_ADC3_DMA_CFG")
                .Prompt("ADC3 DMA configuration")
                .Default(1, when: static () => Symbols.ArchChipStm32l4.Value)
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("0 - ADC3 DMA in One Shot Mode, 1 - ADC3 DMA in Circular Mode");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value && Stm32Adc3Dma.Value)
        {
            Stm32Adc3DmaBatch = this.Config<int>("STM32_ADC3_DMA_BATCH")
                .Prompt("ADC3 DMA number of conversions")
                .Default(1)
                .Help("This option allows you to select the number of regular group conversions\nthat will trigger a DMA callback transerring data to the upper-half driver.\nBy default, this value is 1, which means that data is transferred after\neach group conversion.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3AniocTrigger = this.Config<int>("STM32_ADC3_ANIOC_TRIGGER")
                .Prompt("ADC3 software trigger (ANIOC_TRIGGER) configuration")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1InjectedChan = this.Config<int>("STM32_ADC1_INJECTED_CHAN")
                .Prompt("ADC1 injected channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Support for ADC1 injected channels.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2InjectedChan = this.Config<int>("STM32_ADC2_INJECTED_CHAN")
                .Prompt("ADC2 injected channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Support for ADC2 injected channels.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3InjectedChan = this.Config<int>("STM32_ADC3_INJECTED_CHAN")
                .Prompt("ADC3 injected channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Support for ADC3 injected channels.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value && !Stm32Adc1HaveTimer.Value)
        {
            Stm32Adc1Extsel = this.Config<bool>("STM32_ADC1_EXTSEL")
                .Prompt("ADC1 external trigger for regular group")
                .Help("Enable EXTSEL for ADC1.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value && !Stm32Adc2HaveTimer.Value)
        {
            Stm32Adc2Extsel = this.Config<bool>("STM32_ADC2_EXTSEL")
                .Prompt("ADC2 external trigger for regular group")
                .Help("Enable EXTSEL for ADC2.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value && !Stm32Adc3HaveTimer.Value)
        {
            Stm32Adc3Extsel = this.Config<bool>("STM32_ADC3_EXTSEL")
                .Prompt("ADC3 external trigger for regular group")
                .Help("Enable EXTSEL for ADC3.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Jextsel = this.Config<bool>("STM32_ADC1_JEXTSEL")
                .Prompt("ADC1 external trigger for injected group")
                .Help("Enable JEXTSEL for ADC1.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Jextsel = this.Config<bool>("STM32_ADC2_JEXTSEL")
                .Prompt("ADC2 external trigger for injected group")
                .Help("Enable JEXTSEL for ADC2.");
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value) && Symbols.Stm32Adc.Value && Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3Jextsel = this.Config<bool>("STM32_ADC3_JEXTSEL")
                .Prompt("ADC3 external trigger for injected group")
                .Help("Enable JEXTSEL for ADC3.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dac.Value && Symbols.Stm32Dac1.Value)
        {
            Stm32Dac1OutputAdc = this.Config<bool>("STM32_DAC1_OUTPUT_ADC")
                .Prompt("DAC1 output to ADC")
                .Help("Route DAC1 output to ADC input instead of external pin.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dac.Value && Symbols.Stm32Dac2.Value)
        {
            Stm32Dac2OutputAdc = this.Config<bool>("STM32_DAC2_OUTPUT_ADC")
                .Prompt("DAC2 output to ADC")
                .Help("Route DAC2 output to ADC input instead of external pin.");
        }

        if (Stm32Adc1HaveOutputDfsdm.Value && Symbols.Stm32Adc1.Value && Symbols.Stm32Dfsdm1.Value)
        {
            Stm32Adc1OutputDfsdm = this.Config<bool>("STM32_ADC1_OUTPUT_DFSDM")
                .Prompt("ADC1 output to DFSDM")
                .Help("Route ADC1 output directly to DFSDM parallel inputs.");
        }

        if (Stm32Adc2HaveOutputDfsdm.Value && Symbols.Stm32Adc2.Value && Symbols.Stm32Dfsdm1.Value)
        {
            Stm32Adc2OutputDfsdm = this.Config<bool>("STM32_ADC2_OUTPUT_DFSDM")
                .Prompt("ADC2 output to DFSDM")
                .Help("Route ADC2 output directly to DFSDM parallel inputs.");
        }

        if (Stm32Adc3HaveOutputDfsdm.Value && Symbols.Stm32Adc3.Value && Symbols.Stm32Dfsdm1.Value)
        {
            Stm32Adc3OutputDfsdm = this.Config<bool>("STM32_ADC3_OUTPUT_DFSDM")
                .Prompt("ADC3 output to DFSDM")
                .Help("Route ADC3 output directly to DFSDM parallel inputs.");
        }

        if (Symbols.Stm32Adc4.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value)
        {
            Stm32Adc4Resolution = this.Config<int>("STM32_ADC4_RESOLUTION")
                .Prompt("ADC4 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC4 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.Stm32Adc5.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value)
        {
            Stm32Adc5Resolution = this.Config<int>("STM32_ADC5_RESOLUTION")
                .Prompt("ADC5 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC5 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.Stm32Adc4.Value && Stm32Adc4HaveDma.Value)
        {
            Stm32Adc4Dma = this.Config<bool>("STM32_ADC4_DMA")
                .Prompt("ADC4 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Stm32Adc4Dma.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value)
        {
            Stm32Adc4DmaCfg = this.Config<int>("STM32_ADC4_DMA_CFG")
                .Prompt("ADC4 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC4 DMA in One Shot Mode, 1 - ADC4 DMA in Circular Mode");
        }

        if (Symbols.Stm32Adc4.Value && Stm32Adc4Dma.Value)
        {
            Stm32Adc4DmaBatch = this.Config<int>("STM32_ADC4_DMA_BATCH")
                .Prompt("ADC4 DMA number of conversions")
                .Default(1)
                .Help("This option allows you to select the number of regular group conversions\nthat will trigger a DMA callback transerring data to the upper-half driver.\nBy default, this value is 1, which means that data is transferred after\neach group conversion.");
        }

        if (Symbols.Stm32Adc4.Value)
        {
            Stm32Adc4AniocTrigger = this.Config<int>("STM32_ADC4_ANIOC_TRIGGER")
                .Prompt("ADC4 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if (Symbols.Stm32Adc5.Value && Stm32Adc5HaveDma.Value)
        {
            Stm32Adc5Dma = this.Config<bool>("STM32_ADC5_DMA")
                .Prompt("ADC5 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Stm32Adc5Dma.Value && !Symbols.Stm32HaveIpAdcM3m4V1Basic.Value)
        {
            Stm32Adc5DmaCfg = this.Config<int>("STM32_ADC5_DMA_CFG")
                .Prompt("ADC5 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC5 DMA in One Shot Mode, 1 - ADC5 DMA in Circular Mode");
        }

        if (Symbols.Stm32Adc5.Value && Stm32Adc5Dma.Value)
        {
            Stm32Adc5DmaBatch = this.Config<int>("STM32_ADC5_DMA_BATCH")
                .Prompt("ADC5 DMA number of conversions")
                .Default(1)
                .Help("This option allows you to select the number of regular group conversions\nthat will trigger a DMA callback transerring data to the upper-half driver.\nBy default, this value is 1, which means that data is transferred after\neach group conversion.");
        }

        if (Symbols.Stm32Adc4.Value)
        {
            Stm32Adc4InjectedChan = this.Config<int>("STM32_ADC4_INJECTED_CHAN")
                .Prompt("ADC4 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC4 injected channels.");
        }

        if (Symbols.Stm32Adc5.Value)
        {
            Stm32Adc5InjectedChan = this.Config<int>("STM32_ADC5_INJECTED_CHAN")
                .Prompt("ADC5 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC5 injected channels.");
        }

        if (Symbols.Stm32Adc4.Value && !Stm32Adc4HaveTimer.Value)
        {
            Stm32Adc4Extsel = this.Config<bool>("STM32_ADC4_EXTSEL")
                .Prompt("ADC4 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC4.");
        }

        if (Symbols.Stm32Adc5.Value && !Stm32Adc5HaveTimer.Value)
        {
            Stm32Adc5Extsel = this.Config<bool>("STM32_ADC5_EXTSEL")
                .Prompt("ADC5 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC5.");
        }

        if (Symbols.Stm32Adc4.Value)
        {
            Stm32Adc4Jextsel = this.Config<bool>("STM32_ADC4_JEXTSEL")
                .Prompt("ADC4 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC4.");
        }

        if (Symbols.Stm32Adc5.Value)
        {
            Stm32Adc5Jextsel = this.Config<bool>("STM32_ADC5_JEXTSEL")
                .Prompt("ADC5 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC5.");
        }

        if (Symbols.Stm32Adc1.Value && Symbols.Stm32HaveIpAdcM0V1.Value)
        {
            Stm32Adc1Continuous = this.Config<bool>("STM32_ADC1_CONTINUOUS")
                .Prompt("Enable ADC1 Continuous Conversion Mode")
                .Default(false)
                .Help("If enabled, the ADC will operate in continuous conversion mode.\nOtherwise, it will perform single conversions.\nNote: Continuous and discontinuous mode cannot be defined at\n      the same time");
        }
    }
}

internal sealed class Stm32AdcStm32l4AdcConfigurationMenu : Menu
{
    public Config<int> Stm32AdcSmpr { get; private set; } = null!;
    public Config<int> Stm32Adc1InjChan { get; private set; } = null!;
    public Config<int> Stm32Adc2InjChan { get; private set; } = null!;
    public Config<int> Stm32Adc3InjChan { get; private set; } = null!;
    public Stm32AdcStm32l4ADCxTriggeringConfigurationMenu Stm32l4ADCxTriggeringConfiguration { get; private set; } = null!;

    internal Stm32AdcStm32l4AdcConfigurationMenu() : base("STM32L4 ADC Configuration")
    {
        Stm32AdcSmpr = this.Config<int>("STM32_ADC_SMPR")
            .Prompt("ADC sample time")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
            .Help("ADC sample time\n  0 -   2.5 ADC clock cycles\n        1 -   6.5 ADC clock cycles\n        2 -  12.5 ADC clock cycles\n        3 -  24.5 ADC clock cycles\n        4 -  47.5 ADC clock cycles\n        5 -  92.5 ADC clock cycles\n        6 - 247.5 ADC clock cycles\n        7 - 640.5 ADC clock cycles");

        if (Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1InjChan = this.Config<int>("STM32_ADC1_INJ_CHAN")
                .Prompt("ADC1 configured injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Number of configured ADC1 injected channels.");
        }

        if (Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2InjChan = this.Config<int>("STM32_ADC2_INJ_CHAN")
                .Prompt("ADC2 configured injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Number of configured ADC2 injected channels.");
        }

        if (Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3InjChan = this.Config<int>("STM32_ADC3_INJ_CHAN")
                .Prompt("ADC3 configured injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Number of configured ADC3 injected channels.");
        }

        Stm32l4ADCxTriggeringConfiguration = this.Add(new Stm32AdcStm32l4ADCxTriggeringConfigurationMenu());
    }
}

internal sealed class Stm32AdcAdcConfigurationMenu : Menu
{
    public Config<bool> Stm32Adc1Oversample { get; private set; } = null!;
    public Config<bool> Stm32Adc1Trovs { get; private set; } = null!;
    public Config<int> Stm32Adc1Ovsr { get; private set; } = null!;
    public Config<int> Stm32Adc1Ovss { get; private set; } = null!;
    public Config<bool> Stm32Adc1Wdg1 { get; private set; } = null!;
    public Config<int> Stm32Adc1Wdg1Flt { get; private set; } = null!;
    public Config<int> Stm32Adc1Wdg1Lowthresh { get; private set; } = null!;
    public Config<int> Stm32Adc1Wdg1Highthresh { get; private set; } = null!;
    public Config<bool> Stm32Adc1Wdg1Sgl { get; private set; } = null!;
    public Config<int> Stm32Adc1Wdg1Chan { get; private set; } = null!;
    public Config<bool> Stm32Adc2Oversample { get; private set; } = null!;
    public Config<bool> Stm32Adc2Trovs { get; private set; } = null!;
    public Config<int> Stm32Adc2Ovsr { get; private set; } = null!;
    public Config<int> Stm32Adc2Ovss { get; private set; } = null!;
    public Config<bool> Stm32Adc2Wdg1 { get; private set; } = null!;
    public Config<int> Stm32Adc2Wdg1Flt { get; private set; } = null!;
    public Config<int> Stm32Adc2Wdg1Lowthresh { get; private set; } = null!;
    public Config<int> Stm32Adc2Wdg1Highthresh { get; private set; } = null!;
    public Config<bool> Stm32Adc2Wdg1Sgl { get; private set; } = null!;
    public Config<int> Stm32Adc2Wdg1Chan { get; private set; } = null!;

    internal Stm32AdcAdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Oversample = this.Config<bool>("STM32_ADC1_OVERSAMPLE")
                .Prompt("Enable ADC1 hardware oversampling support")
                .Default(false)
                .Help("Enable the on-chip ADC oversampling/accumulation block (CFGR2.OVSE).\nOnly STM32G0 and STM32L0 series include this hardware block.");
        }

        if (Stm32Adc1Oversample.Value)
        {
            Stm32Adc1Trovs = this.Config<bool>("STM32_ADC1_TROVS")
                .Prompt("Enable triggered oversampling (CFGR2.TROVS)")
                .Default(false)
                .Help("If set, oversampling will only occur when a trigger event occurs.\nIf not set, oversampling occurs continuously (TOVS=0).");

            Stm32Adc1Ovsr = this.Config<int>("STM32_ADC1_OVSR")
                .Prompt("Oversampling ratio (CFGR2.OVSR)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Sets the oversampling ratio as 2^(OVSR+1). For example:\n0 -> 2\u00d7\n1 -> 4\u00d7\n2 -> 8\u00d7\n...\n7 -> 256\u00d7");

            Stm32Adc1Ovss = this.Config<int>("STM32_ADC1_OVSS")
                .Prompt("Oversampling right-shift bits (CFGR2.OVSS)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("Sets how many bits the accumulated result is right-shifted.\nMax of 8-bits.");
        }

        if (Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Wdg1 = this.Config<bool>("STM32_ADC1_WDG1")
                .Prompt("Enable STM32H5 ADC1 Watchdog 1")
                .Default(false)
                .Help("Enable STM32H5 ADC1 Watchdog 1.");
        }

        if (Stm32Adc1Wdg1.Value)
        {
            Stm32Adc1Wdg1Flt = this.Config<int>("STM32_ADC1_WDG1_FLT")
                .Prompt("Set ADC1 Watchdog 1 Filter")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("N+1 watchdog events generates an interrupt.\nDefault: 0.");
        }

        if (Stm32Adc1Wdg1.Value)
        {
            Stm32Adc1Wdg1Lowthresh = this.Config<int>("STM32_ADC1_WDG1_LOWTHRESH")
                .Prompt("Set ADC1 Watchdog 1 Low Threshold")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4095"))
                .Help("Set the ADC1 Watchdog 1 low threshold value.\nDefault: 0.");
        }

        if (Stm32Adc1Wdg1.Value)
        {
            Stm32Adc1Wdg1Highthresh = this.Config<int>("STM32_ADC1_WDG1_HIGHTHRESH")
                .Prompt("Set ADC1 Watchdog 1 High Threshold")
                .Default(4095)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4095"))
                .Help("Set the ADC1 Watchdog 1 high threshold value.\nDefault: 4095.");
        }

        if (Stm32Adc1Wdg1.Value)
        {
            Stm32Adc1Wdg1Sgl = this.Config<bool>("STM32_ADC1_WDG1_SGL")
                .Prompt("Enable STM32H5 ADC1 Watchdog 1 on a single channel")
                .Default(false)
                .Help("This option determines if ADC1 Watchdog 1 is enabled on all\nchannels or just a single channel.");
        }

        if (Stm32Adc1Wdg1Sgl.Value)
        {
            Stm32Adc1Wdg1Chan = this.Config<int>("STM32_ADC1_WDG1_CHAN")
                .Prompt("STM32H5 ADC1 Watchdog 1 Channel Selection")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("19"))
                .Help("Select the channel to enable for ADC1 Watchdog 1.");
        }

        if (Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Oversample = this.Config<bool>("STM32_ADC2_OVERSAMPLE")
                .Prompt("Enable ADC2 hardware oversampling support")
                .Default(false)
                .Help("Enable the on-chip ADC oversampling/accumulation block (CFGR2.OVSE).\nOnly STM32G0 and STM32L0 series include this hardware block.");
        }

        if (Stm32Adc2Oversample.Value)
        {
            Stm32Adc2Trovs = this.Config<bool>("STM32_ADC2_TROVS")
                .Prompt("Enable triggered oversampling (CFGR2.TROVS)")
                .Default(false)
                .Help("If set, oversampling will only occur when a trigger event occurs.\nIf not set, oversampling occurs continuously (TOVS=0).");

            Stm32Adc2Ovsr = this.Config<int>("STM32_ADC2_OVSR")
                .Prompt("Oversampling ratio (CFGR2.OVSR)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("Sets the oversampling ratio as 2^(OVSR+1). For example:\n0 -> 2\u00d7\n1 -> 4\u00d7\n2 -> 8\u00d7\n...\n7 -> 256\u00d7");

            Stm32Adc2Ovss = this.Config<int>("STM32_ADC2_OVSS")
                .Prompt("Oversampling right-shift bits (CFGR2.OVSS)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("Sets how many bits the accumulated result is right-shifted.\nMax of 8-bits.");
        }

        if (Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Wdg1 = this.Config<bool>("STM32_ADC2_WDG1")
                .Prompt("Enable STM32H5 ADC2 Watchdog 1")
                .Default(false)
                .Help("Enable STM32H5 ADC2 Watchdog 1.");
        }

        if (Stm32Adc2Wdg1.Value)
        {
            Stm32Adc2Wdg1Flt = this.Config<int>("STM32_ADC2_WDG1_FLT")
                .Prompt("Set ADC2 Watchdog 1 Filter")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("N+1 watchdog events generates an interrupt.\nDefault: 0.");
        }

        if (Stm32Adc2Wdg1.Value)
        {
            Stm32Adc2Wdg1Lowthresh = this.Config<int>("STM32_ADC2_WDG1_LOWTHRESH")
                .Prompt("Set ADC2 Watchdog 1 Low Threshold")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4095"))
                .Help("Set the ADC2 Watchdog 1 low threshold value.\nDefault: 0.");
        }

        if (Stm32Adc2Wdg1.Value)
        {
            Stm32Adc2Wdg1Highthresh = this.Config<int>("STM32_ADC2_WDG1_HIGHTHRESH")
                .Prompt("Set ADC2 Watchdog 1 High Threshold")
                .Default(4095)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4095"))
                .Help("Set the ADC2 Watchdog 1 high threshold value.\nDefault: 4095.");
        }

        if (Stm32Adc2Wdg1.Value)
        {
            Stm32Adc2Wdg1Sgl = this.Config<bool>("STM32_ADC2_WDG1_SGL")
                .Prompt("Enable STM32H5 ADC2 Watchdog 1 on a single channel")
                .Default(false)
                .Help("This option determines if ADC2 Watchdog 1 is enabled on all\nchannels or just a single channel.");
        }

        if (Stm32Adc2Wdg1Sgl.Value)
        {
            Stm32Adc2Wdg1Chan = this.Config<int>("STM32_ADC2_WDG1_CHAN")
                .Prompt("STM32H5 ADC2 Watchdog 1 Channel Selection")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("19"))
                .Help("Select the channel to enable for ADC2 Watchdog 1.");
        }
    }
}

internal sealed class Stm32AdcStm32l4ADCxTriggeringConfigurationMenu : Menu
{
    public Config<int> Stm32Adc1Exttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc1Extsel { get; private set; } = null!;
    public Config<int> Stm32Adc2Exttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc2Extsel { get; private set; } = null!;
    public Config<int> Stm32Adc3Exttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc3Extsel { get; private set; } = null!;
    public Config<int> Stm32Adc1Jexttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc1Jextsel { get; private set; } = null!;
    public Config<int> Stm32Adc2Jexttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc2Jextsel { get; private set; } = null!;
    public Config<int> Stm32Adc3Jexttrig { get; private set; } = null!;
    public Config<int> Stm32AdcL4Adc3Jextsel { get; private set; } = null!;

    internal Stm32AdcStm32l4ADCxTriggeringConfigurationMenu() : base("STM32L4 ADCx triggering Configuration")
    {
        if (Symbols.Stm32Adc1.Value)
        {
            Stm32Adc1Exttrig = this.Config<int>("STM32_ADC1_EXTTRIG")
                .Prompt("ADC1 External trigger configuration for regular channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0: Hardware trigger detection disabled\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
        }

        if (Symbols.Stm32Adc1Exttrig.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc1.Value)
            {
                Stm32AdcL4Adc1Extsel = this.Config<int>("STM32_ADC_L4_ADC1_EXTSEL")
                    .Prompt("ADC1 External trigger selection for regular group")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                    .Help("Select the external event used to trigger the start of conversion of\na regular group. See Reference Manual for more information.");
            }
        }

        if (Symbols.Stm32Adc2.Value)
        {
            Stm32Adc2Exttrig = this.Config<int>("STM32_ADC2_EXTTRIG")
                .Prompt("ADC2 External trigger configuration for regular channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0: Hardware trigger detection disabled\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
        }

        if (Symbols.Stm32Adc2Exttrig.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc2.Value)
            {
                Stm32AdcL4Adc2Extsel = this.Config<int>("STM32_ADC_L4_ADC2_EXTSEL")
                    .Prompt("ADC2 External trigger selection for regular group")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                    .Help("Select the external event used to trigger the start of conversion of\na regular group. See Reference Manual for more information.");
            }
        }

        if (Symbols.Stm32Adc3.Value)
        {
            Stm32Adc3Exttrig = this.Config<int>("STM32_ADC3_EXTTRIG")
                .Prompt("ADC3 External trigger configuration for regular channels")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0: Hardware trigger detection disabled\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
        }

        if (Symbols.Stm32Adc3Exttrig.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc3.Value)
            {
                Stm32AdcL4Adc3Extsel = this.Config<int>("STM32_ADC_L4_ADC3_EXTSEL")
                    .Prompt("ADC3 External trigger selection for regular group")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                    .Help("Select the external event used to trigger the start of conversion of\na regular group. See Reference Manual for more information.");
            }
        }

        if (Symbols.Stm32Adc1InjChan.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc1.Value)
            {
                Stm32Adc1Jexttrig = this.Config<int>("STM32_ADC1_JEXTTRIG")
                    .Prompt("ADC1 External Trigger Enable and Polarity Selection for injected channels")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                    .Help("Values 0: Hardware and software trigger detection disabled, JQDIS=0\n          (queue enabled)\n       0: Hardware trigger detection disabled, JQDIS=1 (queue disabled)\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
            }

            if (Symbols.Stm32Adc1Jexttrig.Raw > RuleValue.From("0"))
            {
                if (Symbols.Stm32Adc1.Value)
                {
                    Stm32AdcL4Adc1Jextsel = this.Config<int>("STM32_ADC_L4_ADC1_JEXTSEL")
                        .Prompt("ADC1 External Trigger Selection for injected group")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"))
                        .Help("Select the external event used to trigger the start of conversion of an\ninjected group");
                }
            }
        }

        if (Symbols.Stm32Adc2InjChan.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc2.Value)
            {
                Stm32Adc2Jexttrig = this.Config<int>("STM32_ADC2_JEXTTRIG")
                    .Prompt("ADC2 External Trigger Enable and Polarity Selection for injected channels")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                    .Help("Values 0: Hardware and software trigger detection disabled, JQDIS=0\n          (queue enabled)\n       0: Hardware trigger detection disabled, JQDIS=1 (queue disabled)\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
            }

            if (Symbols.Stm32Adc2Jexttrig.Raw > RuleValue.From("0"))
            {
                if (Symbols.Stm32Adc2.Value)
                {
                    Stm32AdcL4Adc2Jextsel = this.Config<int>("STM32_ADC_L4_ADC2_JEXTSEL")
                        .Prompt("ADC2 External Trigger Selection for injected group")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                        .Help("Select the external event used to trigger the start of conversion of an\ninjected group");
                }
            }
        }

        if (Symbols.Stm32Adc3InjChan.Raw > RuleValue.From("0"))
        {
            if (Symbols.Stm32Adc3.Value)
            {
                Stm32Adc3Jexttrig = this.Config<int>("STM32_ADC3_JEXTTRIG")
                    .Prompt("ADC3 External Trigger Enable and Polarity Selection for injected channels")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                    .Help("Values 0: Hardware and software trigger detection disabled, JQDIS=0\n          (queue enabled)\n       0: Hardware trigger detection disabled, JQDIS=1 (queue disabled)\n       1: Hardware trigger detection on the rising edge\n       2: Hardware trigger detection on the falling edge\n       3: Hardware trigger detection on the rising and falling edges");
            }

            if (Symbols.Stm32Adc3Jexttrig.Raw > RuleValue.From("0"))
            {
                if (Symbols.Stm32Adc3.Value)
                {
                    Stm32AdcL4Adc3Jextsel = this.Config<int>("STM32_ADC_L4_ADC3_JEXTSEL")
                        .Prompt("ADC3 External Trigger Selection for injected group")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                        .Help("Select the external event used to trigger the start of conversion of an\ninjected group");
                }
            }
        }
    }
}
