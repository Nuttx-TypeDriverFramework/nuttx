using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32HrtimMenu : Menu
{
    public Config<bool> Stm32Hrtim1HavePllclk { get; private set; } = null!;
    public Config<bool> Stm32HrtimDisableChardrv { get; private set; } = null!;
    public Config<bool> Stm32HrtimNoEnableTimers { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc1Trg1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc1Trg2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc1Trg3 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc1Trg4 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc2Trg1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc2Trg2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc2Trg3 { get; private set; } = null!;
    public Config<bool> Stm32HrtimAdc2Trg4 { get; private set; } = null!;
    public Config<bool> Stm32HrtimDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimPwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimInterrupts { get; private set; } = null!;
    public Config<bool> Stm32HrtimBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimDeadtime { get; private set; } = null!;
    public Config<bool> Stm32HrtimPushpull { get; private set; } = null!;
    public Config<bool> Stm32HrtimChopper { get; private set; } = null!;
    public Config<bool> Stm32HrtimDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimDmaburst { get; private set; } = null!;
    public Config<bool> Stm32HrtimAutodelay { get; private set; } = null!;
    public Config<bool> Stm32HrtimEvents { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev3 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev4 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev5 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev6 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev7 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev8 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev9 { get; private set; } = null!;
    public Config<bool> Stm32HrtimEev10 { get; private set; } = null!;
    public Config<bool> Stm32HrtimFaults { get; private set; } = null!;
    public Config<bool> Stm32HrtimFault1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimFault2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimFault3 { get; private set; } = null!;
    public Config<bool> Stm32HrtimFault4 { get; private set; } = null!;
    public Config<bool> Stm32HrtimClkFromPll { get; private set; } = null!;
    public Stm32HrtimHrtimMasterConfigurationMenu HrtimMasterConfiguration { get; private set; } = null!;
    public Stm32HrtimHrtimTimerAConfigurationMenu HrtimTimerAConfiguration { get; private set; } = null!;
    public Stm32HrtimHrtimTimerBConfigurationMenu HrtimTimerBConfiguration { get; private set; } = null!;
    public Stm32HrtimHrtimTimerCConfigurationMenu HrtimTimerCConfiguration { get; private set; } = null!;
    public Stm32HrtimHrtimTimerDConfigurationMenu HrtimTimerDConfiguration { get; private set; } = null!;
    public Stm32HrtimHrtimTimerEConfigurationMenu HrtimTimerEConfiguration { get; private set; } = null!;

    internal Stm32HrtimMenu()
    {
        Stm32Hrtim1HavePllclk = this.Config<bool>("STM32_HRTIM1_HAVE_PLLCLK")
            .Default(true, when: static () => Symbols.Stm32Stm32f33xx.Value);

        Stm32HrtimDisableChardrv = this.Config<bool>("STM32_HRTIM_DISABLE_CHARDRV")
            .Prompt("HRTIM Disable Character Driver")
            .Default(false)
            .Help("In most cases we do not need HRTIM Character Driver, so we can disable it\nand save some memory.");

        Stm32HrtimNoEnableTimers = this.Config<bool>("STM32_HRTIM_NO_ENABLE_TIMERS")
            .Prompt("Do not enable HRTIM timers at startup")
            .Default(false)
            .Help("Do not enable HRTIM timers at startup");

        Stm32HrtimAdc = this.Config<bool>("STM32_HRTIM_ADC", isMenu: true)
            .Prompt("HRTIM ADC Triggering")
            .Default(false)
            .Help("Enable HRTIM ADC Triggering support.");

        if (Stm32HrtimAdc.Value)
        {
            Stm32HrtimAdc1Trg1 = this.Config<bool>("STM32_HRTIM_ADC1_TRG1")
                .Prompt("HRTIM ADC1 Trigger 1")
                .Default(false);

            Stm32HrtimAdc1Trg2 = this.Config<bool>("STM32_HRTIM_ADC1_TRG2")
                .Prompt("HRTIM ADC1 Trigger 2")
                .Default(false);

            Stm32HrtimAdc1Trg3 = this.Config<bool>("STM32_HRTIM_ADC1_TRG3")
                .Prompt("HRTIM ADC1 Trigger 3")
                .Default(false);

            Stm32HrtimAdc1Trg4 = this.Config<bool>("STM32_HRTIM_ADC1_TRG4")
                .Prompt("HRTIM ADC1 Trigger 4")
                .Default(false);

            Stm32HrtimAdc2Trg1 = this.Config<bool>("STM32_HRTIM_ADC2_TRG1")
                .Prompt("HRTIM ADC2 Trigger 1")
                .Default(false);

            Stm32HrtimAdc2Trg2 = this.Config<bool>("STM32_HRTIM_ADC2_TRG2")
                .Prompt("HRTIM ADC2 Trigger 2")
                .Default(false);

            Stm32HrtimAdc2Trg3 = this.Config<bool>("STM32_HRTIM_ADC2_TRG3")
                .Prompt("HRTIM ADC2 Trigger 3")
                .Default(false);

            Stm32HrtimAdc2Trg4 = this.Config<bool>("STM32_HRTIM_ADC2_TRG4")
                .Prompt("HRTIM ADC2 Trigger 4")
                .Default(false);
        }

        Stm32HrtimDac = this.Config<bool>("STM32_HRTIM_DAC")
            .Prompt("HRTIM DAC Triggering")
            .Default(false)
            .Help("Enable HRTIM DAC Triggering support.");

        Stm32HrtimPwm = this.Config<bool>("STM32_HRTIM_PWM")
            .Prompt("HRTIM PWM Outputs")
            .Default(false)
            .Help("Enable HRTIM PWM Outputs support.");

        Stm32HrtimCap = this.Config<bool>("STM32_HRTIM_CAP")
            .Prompt("HRTIM Capture")
            .Default(false)
            .Help("Enable HRTIM Capture support.");

        Stm32HrtimInterrupts = this.Config<bool>("STM32_HRTIM_INTERRUPTS")
            .Prompt("HRTIM Interrupts")
            .Default(false)
            .Help("Enable HRTIM Interrupts support.");

        if (Stm32HrtimPwm.Value)
        {
            Stm32HrtimBurst = this.Config<bool>("STM32_HRTIM_BURST")
                .Prompt("HRTIM Burst Mode")
                .Default(false)
                .Help("Enable HRTIM Burst Mode support for PWM outputs.");
        }

        if (Stm32HrtimPwm.Value)
        {
            Stm32HrtimDeadtime = this.Config<bool>("STM32_HRTIM_DEADTIME")
                .Prompt("HRTIM Dead-time")
                .Default(false)
                .Help("Enable HRTIM Deadtime support for PWM outputs.");
        }

        if (Stm32HrtimPwm.Value)
        {
            Stm32HrtimPushpull = this.Config<bool>("STM32_HRTIM_PUSHPULL")
                .Prompt("HRTIM Push-Pull Mode")
                .Default(false)
                .Help("Enable HRTIM Push-Pull Mode support for PWM outputs.");
        }

        if (Stm32HrtimPwm.Value)
        {
            Stm32HrtimChopper = this.Config<bool>("STM32_HRTIM_CHOPPER")
                .Prompt("HRTIM Chopper")
                .Default(false)
                .Help("Enable HRTIM Chopper Mode for PWM outputs.");
        }

        Stm32HrtimDma = this.Config<bool>("STM32_HRTIM_DMA")
            .Prompt("HRTIM DMA")
            .Default(false);

        Stm32HrtimDmaburst = this.Config<bool>("STM32_HRTIM_DMABURST")
            .Prompt("HRTIM DMA Burst")
            .Default(false);

        if (Stm32HrtimPwm.Value)
        {
            Stm32HrtimAutodelay = this.Config<bool>("STM32_HRTIM_AUTODELAY")
                .Prompt("HRTIM Autodelay")
                .Default(false);
        }

        Stm32HrtimEvents = this.Config<bool>("STM32_HRTIM_EVENTS", isMenu: true)
            .Prompt("HRTIM Events Configuration")
            .Default(false)
            .Help("Enable HRTIM Events support.");

        if (Stm32HrtimEvents.Value)
        {
            Stm32HrtimEev1 = this.Config<bool>("STM32_HRTIM_EEV1")
                .Prompt("HRTIM EEV1")
                .Default(false);

            Stm32HrtimEev2 = this.Config<bool>("STM32_HRTIM_EEV2")
                .Prompt("HRTIM EEV2")
                .Default(false);

            Stm32HrtimEev3 = this.Config<bool>("STM32_HRTIM_EEV3")
                .Prompt("HRTIM EEV3")
                .Default(false);

            Stm32HrtimEev4 = this.Config<bool>("STM32_HRTIM_EEV4")
                .Prompt("HRTIM EEV4")
                .Default(false);

            Stm32HrtimEev5 = this.Config<bool>("STM32_HRTIM_EEV5")
                .Prompt("HRTIM EEV5")
                .Default(false);

            Stm32HrtimEev6 = this.Config<bool>("STM32_HRTIM_EEV6")
                .Prompt("HRTIM EEV6")
                .Default(false);

            Stm32HrtimEev7 = this.Config<bool>("STM32_HRTIM_EEV7")
                .Prompt("HRTIM EEV7")
                .Default(false);

            Stm32HrtimEev8 = this.Config<bool>("STM32_HRTIM_EEV8")
                .Prompt("HRTIM EEV8")
                .Default(false);

            Stm32HrtimEev9 = this.Config<bool>("STM32_HRTIM_EEV9")
                .Prompt("HRTIM EEV9")
                .Default(false);

            Stm32HrtimEev10 = this.Config<bool>("STM32_HRTIM_EEV10")
                .Prompt("HRTIM EEV10")
                .Default(false);
        }

        Stm32HrtimFaults = this.Config<bool>("STM32_HRTIM_FAULTS", isMenu: true)
            .Prompt("HRTIM Faults Configuration")
            .Default(false)
            .Help("Enable HRTIM Faults support.");

        if (Stm32HrtimFaults.Value)
        {
            Stm32HrtimFault1 = this.Config<bool>("STM32_HRTIM_FAULT1")
                .Prompt("HRTIM Fault 1")
                .Default(false);

            Stm32HrtimFault2 = this.Config<bool>("STM32_HRTIM_FAULT2")
                .Prompt("HRTIM Fault 2")
                .Default(false);

            Stm32HrtimFault3 = this.Config<bool>("STM32_HRTIM_FAULT3")
                .Prompt("HRTIM Fault 3")
                .Default(false);

            Stm32HrtimFault4 = this.Config<bool>("STM32_HRTIM_FAULT4")
                .Prompt("HRTIM Fault 4")
                .Default(false);
        }

        if (Stm32Hrtim1HavePllclk.Value)
        {
            Stm32HrtimClkFromPll = this.Config<bool>("STM32_HRTIM_CLK_FROM_PLL")
                .Prompt("HRTIM Clock from PLL")
                .Default(false)
                .Help("Set PLL as the clock source for HRTIM.\nThis configuration requires the following conditions:\n  1) system clock is PLL,\n        2) SYSCLK and PCLK2 ratio must be 1 o 2.");
        }

        if (Symbols.Stm32HrtimMaster.Value)
        {
            HrtimMasterConfiguration = this.Add(new Stm32HrtimHrtimMasterConfigurationMenu());
        }

        if (Symbols.Stm32HrtimTima.Value)
        {
            HrtimTimerAConfiguration = this.Add(new Stm32HrtimHrtimTimerAConfigurationMenu());
        }

        if (Symbols.Stm32HrtimTimb.Value)
        {
            HrtimTimerBConfiguration = this.Add(new Stm32HrtimHrtimTimerBConfigurationMenu());
        }

        if (Symbols.Stm32HrtimTimc.Value)
        {
            HrtimTimerCConfiguration = this.Add(new Stm32HrtimHrtimTimerCConfigurationMenu());
        }

        if (Symbols.Stm32HrtimTimd.Value)
        {
            HrtimTimerDConfiguration = this.Add(new Stm32HrtimHrtimTimerDConfigurationMenu());
        }

        if (Symbols.Stm32HrtimTime.Value)
        {
            HrtimTimerEConfiguration = this.Add(new Stm32HrtimHrtimTimerEConfigurationMenu());
        }
    }
}

internal sealed class Stm32HrtimHrtimMasterConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimMasterDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimMasterDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimMasterIrq { get; private set; } = null!;

    internal Stm32HrtimHrtimMasterConfigurationMenu() : base("HRTIM Master Configuration")
    {
        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimMasterDac = this.Config<bool>("STM32_HRTIM_MASTER_DAC")
                .Prompt("HRTIM Master DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimMasterDma = this.Config<bool>("STM32_HRTIM_MASTER_DMA")
                .Prompt("HRTIM MASTER DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimMasterIrq = this.Config<bool>("STM32_HRTIM_MASTER_IRQ")
                .Prompt("HRTIM MASTER Interrupts")
                .Default(false);
        }
    }
}

internal sealed class Stm32HrtimHrtimTimerAConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimTimaCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaIrq { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaPwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaPwmCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaPwmCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaBurstCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaBurstCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaChop { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaDt { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimaPshpll { get; private set; } = null!;

    internal Stm32HrtimHrtimTimerAConfigurationMenu() : base("HRTIM Timer A Configuration")
    {
        if (Symbols.Stm32HrtimCapture.Raw)
        {
            Stm32HrtimTimaCap = this.Config<bool>("STM32_HRTIM_TIMA_CAP")
                .Prompt("HRTIM TIMA Capture")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimTimaDac = this.Config<bool>("STM32_HRTIM_TIMA_DAC")
                .Prompt("HRTIM TIMA DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimTimaDma = this.Config<bool>("STM32_HRTIM_TIMA_DMA")
                .Prompt("HRTIM TIMA DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimTimaIrq = this.Config<bool>("STM32_HRTIM_TIMA_IRQ")
                .Prompt("HRTIM TIMA Interrupts")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPwm.Value)
        {
            Stm32HrtimTimaPwm = this.Config<bool>("STM32_HRTIM_TIMA_PWM")
                .Prompt("HRTIM TIMA PWM Outputs")
                .Default(false);
        }

        if (Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaPwmCh1 = this.Config<bool>("STM32_HRTIM_TIMA_PWM_CH1")
                .Prompt("HRTIM TIMA PWM Output 1")
                .Default(false);
        }

        if (Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaPwmCh2 = this.Config<bool>("STM32_HRTIM_TIMA_PWM_CH2")
                .Prompt("HRTIM TIMA PWM Output 2")
                .Default(false);
        }

        if (Symbols.Stm32HrtimBurst.Value && Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaBurst = this.Config<bool>("STM32_HRTIM_TIMA_BURST")
                .Prompt("HRTIM TIMA Burst")
                .Default(false);
        }

        if (Stm32HrtimTimaBurst.Value && Stm32HrtimTimaPwmCh1.Value)
        {
            Stm32HrtimTimaBurstCh1 = this.Config<bool>("STM32_HRTIM_TIMA_BURST_CH1")
                .Prompt("HRTIM TIMA Output 1 Burst Mode")
                .Default(false);
        }

        if (Stm32HrtimTimaBurst.Value && Stm32HrtimTimaPwmCh2.Value)
        {
            Stm32HrtimTimaBurstCh2 = this.Config<bool>("STM32_HRTIM_TIMA_BURST_CH2")
                .Prompt("HRTIM TIMA Output 2 Burst Mode")
                .Default(false);
        }

        if (Symbols.Stm32HrtimChopper.Value && Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaChop = this.Config<bool>("STM32_HRTIM_TIMA_CHOP")
                .Prompt("HRTIM TIMA PWM Chopper")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDeadtime.Value && Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaDt = this.Config<bool>("STM32_HRTIM_TIMA_DT")
                .Prompt("HRTIM TIMA PWM Dead-time")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPushpull.Value && Stm32HrtimTimaPwm.Value)
        {
            Stm32HrtimTimaPshpll = this.Config<bool>("STM32_HRTIM_TIMA_PSHPLL")
                .Prompt("HRTIM TIMA PWM Push-pull mode")
                .Default(false);
        }
    }
}

internal sealed class Stm32HrtimHrtimTimerBConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimTimbCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbIrq { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbPwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbPwmCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbPwmCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbBurstCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbBurstCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbChop { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbDt { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimbPshpll { get; private set; } = null!;

    internal Stm32HrtimHrtimTimerBConfigurationMenu() : base("HRTIM Timer B Configuration")
    {
        if (Symbols.Stm32HrtimCapture.Raw)
        {
            Stm32HrtimTimbCap = this.Config<bool>("STM32_HRTIM_TIMB_CAP")
                .Prompt("HRTIM TIMB Capture")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimTimbDac = this.Config<bool>("STM32_HRTIM_TIMB_DAC")
                .Prompt("HRTIM TIMB DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimTimbDma = this.Config<bool>("STM32_HRTIM_TIMB_DMA")
                .Prompt("HRTIM TIMB DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimTimbIrq = this.Config<bool>("STM32_HRTIM_TIMB_IRQ")
                .Prompt("HRTIM TIMB Interrupts")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPwm.Value)
        {
            Stm32HrtimTimbPwm = this.Config<bool>("STM32_HRTIM_TIMB_PWM")
                .Prompt("HRTIM TIMB PWM Outputs")
                .Default(false);
        }

        if (Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbPwmCh1 = this.Config<bool>("STM32_HRTIM_TIMB_PWM_CH1")
                .Prompt("HRTIM TIMB PWM Output 1")
                .Default(false);
        }

        if (Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbPwmCh2 = this.Config<bool>("STM32_HRTIM_TIMB_PWM_CH2")
                .Prompt("HRTIM TIMB PWM Output 2")
                .Default(false);
        }

        if (Symbols.Stm32HrtimBurst.Value && Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbBurst = this.Config<bool>("STM32_HRTIM_TIMB_BURST")
                .Prompt("HRTIM TIMB Burst")
                .Default(false);
        }

        if (Stm32HrtimTimbBurst.Value && Stm32HrtimTimbPwmCh1.Value)
        {
            Stm32HrtimTimbBurstCh1 = this.Config<bool>("STM32_HRTIM_TIMB_BURST_CH1")
                .Prompt("HRTIM TIMB Output 1 Burst Mode")
                .Default(false);
        }

        if (Stm32HrtimTimbBurst.Value && Stm32HrtimTimbPwmCh2.Value)
        {
            Stm32HrtimTimbBurstCh2 = this.Config<bool>("STM32_HRTIM_TIMB_BURST_CH2")
                .Prompt("HRTIM TIMB Output 2 Burst Mode")
                .Default(false);
        }

        if (Symbols.Stm32HrtimChopper.Value && Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbChop = this.Config<bool>("STM32_HRTIM_TIMB_CHOP")
                .Prompt("HRTIM TIMB PWM Chopper")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDeadtime.Value && Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbDt = this.Config<bool>("STM32_HRTIM_TIMB_DT")
                .Prompt("HRTIM TIMB PWM Dead-time")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPushpull.Value && Stm32HrtimTimbPwm.Value)
        {
            Stm32HrtimTimbPshpll = this.Config<bool>("STM32_HRTIM_TIMB_PSHPLL")
                .Prompt("HRTIM TIMB PWM Push-pull mode")
                .Default(false);
        }
    }
}

internal sealed class Stm32HrtimHrtimTimerCConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimTimcCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcIrq { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcPwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcPwmCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcPwmCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcBurstCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcBurstCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcChop { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcDt { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimcPshpll { get; private set; } = null!;

    internal Stm32HrtimHrtimTimerCConfigurationMenu() : base("HRTIM Timer C Configuration")
    {
        if (Symbols.Stm32HrtimCapture.Raw)
        {
            Stm32HrtimTimcCap = this.Config<bool>("STM32_HRTIM_TIMC_CAP")
                .Prompt("HRTIM TIMC Capture")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimTimcDac = this.Config<bool>("STM32_HRTIM_TIMC_DAC")
                .Prompt("HRTIM TIMC DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimTimcDma = this.Config<bool>("STM32_HRTIM_TIMC_DMA")
                .Prompt("HRTIM TIMC DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimTimcIrq = this.Config<bool>("STM32_HRTIM_TIMC_IRQ")
                .Prompt("HRTIM TIMC Interrupts")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPwm.Value)
        {
            Stm32HrtimTimcPwm = this.Config<bool>("STM32_HRTIM_TIMC_PWM")
                .Prompt("HRTIM TIMC PWM Outputs")
                .Default(false);
        }

        if (Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcPwmCh1 = this.Config<bool>("STM32_HRTIM_TIMC_PWM_CH1")
                .Prompt("HRTIM TIMC PWM Output 1")
                .Default(false);
        }

        if (Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcPwmCh2 = this.Config<bool>("STM32_HRTIM_TIMC_PWM_CH2")
                .Prompt("HRTIM TIMC PWM Output 2")
                .Default(false);
        }

        if (Symbols.Stm32HrtimBurst.Value && Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcBurst = this.Config<bool>("STM32_HRTIM_TIMC_BURST")
                .Prompt("HRTIM TIMC Burst")
                .Default(false);
        }

        if (Stm32HrtimTimcBurst.Value && Stm32HrtimTimcPwmCh1.Value)
        {
            Stm32HrtimTimcBurstCh1 = this.Config<bool>("STM32_HRTIM_TIMC_BURST_CH1")
                .Prompt("HRTIM TIMC Output 1 Burst Mode")
                .Default(false);
        }

        if (Stm32HrtimTimcBurst.Value && Stm32HrtimTimcPwmCh2.Value)
        {
            Stm32HrtimTimcBurstCh2 = this.Config<bool>("STM32_HRTIM_TIMC_BURST_CH2")
                .Prompt("HRTIM TIMC Output 2 Burst Mode")
                .Default(false);
        }

        if (Symbols.Stm32HrtimChopper.Value && Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcChop = this.Config<bool>("STM32_HRTIM_TIMC_CHOP")
                .Prompt("HRTIM TIMC PWM Chopper")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDeadtime.Value && Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcDt = this.Config<bool>("STM32_HRTIM_TIMC_DT")
                .Prompt("HRTIM TIMC PWM Dead-time")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPushpull.Value && Stm32HrtimTimcPwm.Value)
        {
            Stm32HrtimTimcPshpll = this.Config<bool>("STM32_HRTIM_TIMC_PSHPLL")
                .Prompt("HRTIM TIMC PWM Push-pull mode")
                .Default(false);
        }
    }
}

internal sealed class Stm32HrtimHrtimTimerDConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimTimdCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdIrq { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdPwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdPwmCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdPwmCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdBurstCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdBurstCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdChop { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdDt { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimdPshpll { get; private set; } = null!;

    internal Stm32HrtimHrtimTimerDConfigurationMenu() : base("HRTIM Timer D Configuration")
    {
        if (Symbols.Stm32HrtimCapture.Raw)
        {
            Stm32HrtimTimdCap = this.Config<bool>("STM32_HRTIM_TIMD_CAP")
                .Prompt("HRTIM TIMD Capture")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimTimdDac = this.Config<bool>("STM32_HRTIM_TIMD_DAC")
                .Prompt("HRTIM TIMD DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimTimdDma = this.Config<bool>("STM32_HRTIM_TIMD_DMA")
                .Prompt("HRTIM TIMD DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimTimdIrq = this.Config<bool>("STM32_HRTIM_TIMD_IRQ")
                .Prompt("HRTIM TIMD Interrupts")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPwm.Value)
        {
            Stm32HrtimTimdPwm = this.Config<bool>("STM32_HRTIM_TIMD_PWM")
                .Prompt("HRTIM TIMD PWM Outputs")
                .Default(false);
        }

        if (Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdPwmCh1 = this.Config<bool>("STM32_HRTIM_TIMD_PWM_CH1")
                .Prompt("HRTIM TIMD PWM Output 1")
                .Default(false);
        }

        if (Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdPwmCh2 = this.Config<bool>("STM32_HRTIM_TIMD_PWM_CH2")
                .Prompt("HRTIM TIMD PWM Output 2")
                .Default(false);
        }

        if (Symbols.Stm32HrtimBurst.Value && Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdBurst = this.Config<bool>("STM32_HRTIM_TIMD_BURST")
                .Prompt("HRTIM TIMD Burst")
                .Default(false);
        }

        if (Stm32HrtimTimdBurst.Value && Stm32HrtimTimdPwmCh1.Value)
        {
            Stm32HrtimTimdBurstCh1 = this.Config<bool>("STM32_HRTIM_TIMD_BURST_CH1")
                .Prompt("HRTIM TIMD Output 1 Burst Mode")
                .Default(false);
        }

        if (Stm32HrtimTimdBurst.Value && Stm32HrtimTimdPwmCh2.Value)
        {
            Stm32HrtimTimdBurstCh2 = this.Config<bool>("STM32_HRTIM_TIMD_BURST_CH2")
                .Prompt("HRTIM TIMD Output 2 Burst Mode")
                .Default(false);
        }

        if (Symbols.Stm32HrtimChopper.Value && Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdChop = this.Config<bool>("STM32_HRTIM_TIMD_CHOP")
                .Prompt("HRTIM TIMD PWM Chopper")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDeadtime.Value && Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdDt = this.Config<bool>("STM32_HRTIM_TIMD_DT")
                .Prompt("HRTIM TIMD PWM Dead-time")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPushpull.Value && Stm32HrtimTimdPwm.Value)
        {
            Stm32HrtimTimdPshpll = this.Config<bool>("STM32_HRTIM_TIMD_PSHPLL")
                .Prompt("HRTIM TIMD PWM Push-pull mode")
                .Default(false);
        }
    }
}

internal sealed class Stm32HrtimHrtimTimerEConfigurationMenu : Menu
{
    public Config<bool> Stm32HrtimTimeCap { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeDac { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeDma { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeIrq { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimePwm { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimePwmCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimePwmCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeBurst { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeBurstCh1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeBurstCh2 { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeChop { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimeDt { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimePshpll { get; private set; } = null!;

    internal Stm32HrtimHrtimTimerEConfigurationMenu() : base("HRTIM Timer E Configuration")
    {
        if (Symbols.Stm32HrtimCapture.Raw)
        {
            Stm32HrtimTimeCap = this.Config<bool>("STM32_HRTIM_TIME_CAP")
                .Prompt("HRTIM TIME Capture")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDac.Value)
        {
            Stm32HrtimTimeDac = this.Config<bool>("STM32_HRTIM_TIME_DAC")
                .Prompt("HRTIM TIME DAC Triggering")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDma.Value)
        {
            Stm32HrtimTimeDma = this.Config<bool>("STM32_HRTIM_TIME_DMA")
                .Prompt("HRTIM TIME DMA")
                .Default(false);
        }

        if (Symbols.Stm32HrtimInterrupts.Value)
        {
            Stm32HrtimTimeIrq = this.Config<bool>("STM32_HRTIM_TIME_IRQ")
                .Prompt("HRTIM TIME Interrupts")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPwm.Value)
        {
            Stm32HrtimTimePwm = this.Config<bool>("STM32_HRTIM_TIME_PWM")
                .Prompt("HRTIM TIME PWM Outputs")
                .Default(false);
        }

        if (Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimePwmCh1 = this.Config<bool>("STM32_HRTIM_TIME_PWM_CH1")
                .Prompt("HRTIM TIME PWM Output 1")
                .Default(false);
        }

        if (Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimePwmCh2 = this.Config<bool>("STM32_HRTIM_TIME_PWM_CH2")
                .Prompt("HRTIM TIME PWM Output 2")
                .Default(false);
        }

        if (Symbols.Stm32HrtimBurst.Value && Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimeBurst = this.Config<bool>("STM32_HRTIM_TIME_BURST")
                .Prompt("HRTIM TIME Burst")
                .Default(false);
        }

        if (Stm32HrtimTimeBurst.Value && Stm32HrtimTimePwmCh1.Value)
        {
            Stm32HrtimTimeBurstCh1 = this.Config<bool>("STM32_HRTIM_TIME_BURST_CH1")
                .Prompt("HRTIM TIME Output 1 Burst Mode")
                .Default(false);
        }

        if (Stm32HrtimTimeBurst.Value && Stm32HrtimTimePwmCh2.Value)
        {
            Stm32HrtimTimeBurstCh2 = this.Config<bool>("STM32_HRTIM_TIME_BURST_CH2")
                .Prompt("HRTIM TIME Output 2 Burst Mode")
                .Default(false);
        }

        if (Symbols.Stm32HrtimChopper.Value && Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimeChop = this.Config<bool>("STM32_HRTIM_TIME_CHOP")
                .Prompt("HRTIM TIME PWM Chopper")
                .Default(false);
        }

        if (Symbols.Stm32HrtimDeadtime.Value && Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimeDt = this.Config<bool>("STM32_HRTIM_TIME_DT")
                .Prompt("HRTIM TIME PWM Dead-time")
                .Default(false);
        }

        if (Symbols.Stm32HrtimPushpull.Value && Stm32HrtimTimePwm.Value)
        {
            Stm32HrtimTimePshpll = this.Config<bool>("STM32_HRTIM_TIME_PSHPLL")
                .Prompt("HRTIM TIME PWM Push-pull mode")
                .Default(false);
        }
    }
}
