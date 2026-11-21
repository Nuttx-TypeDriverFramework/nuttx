using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32DtsMenu : Menu
{
    public Config<bool> Stm32DtsRefclkLse { get; private set; } = null!;
    public Config<int> Stm32DtsSmpTime { get; private set; } = null!;
    public Config<int> Stm32DtsTrigger { get; private set; } = null!;
    public Config<int> Stm32DtsLowThreshold { get; private set; } = null!;
    public Config<int> Stm32DtsHighThreshold { get; private set; } = null!;
    public Config<bool> Stm32DtsItenItef { get; private set; } = null!;
    public Config<bool> Stm32DtsItenItlf { get; private set; } = null!;
    public Config<bool> Stm32DtsItenIthf { get; private set; } = null!;
    public Config<bool> Stm32DtsAitenAitef { get; private set; } = null!;
    public Config<bool> Stm32DtsAitenAitlf { get; private set; } = null!;
    public Config<bool> Stm32DtsAitenAithf { get; private set; } = null!;

    internal Stm32DtsMenu()
    {
        Stm32DtsRefclkLse = this.Config<bool>("STM32_DTS_REFCLK_LSE")
            .Prompt("Use LSE (32.768 kHz crystal) as DTS reference clock")
            .Default(false)
            .Help("Select the low-speed external (LSE) oscillator as the reference clock\nfor the DTS.  When enabled, DTS_CFGR1.REFCLK_SEL=1 and the driver will\nmeasure FM(T) pulses over N LSE cycles.\n\nIf disabled, the DTS will use the APB-bus clock (PCLK) as the reference\n(REFCLK_SEL=0) and you must supply a valid HSREF_CLK_DIV to keep the\ncalibration prescaler \u2264 1 MHz.");

        Stm32DtsSmpTime = this.Config<int>("STM32_DTS_SMP_TIME")
            .Prompt("DTS sampling time (TS1_SMP_TIME[3:0])")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("15"))
            .Help("Number of reference-clock cycles (PCLK or LSE) counted per\nDTS measurement.  Valid range 1 (1 cycle) through 15 (15 cycles).");

        Stm32DtsTrigger = this.Config<int>("STM32_DTS_TRIGGER")
            .Prompt("DTS hardware trigger source (TS1_INTRIG_SEL[3:0])")
            .Default(0)
            .Help("If non-zero, DTS will start measurements on the rising edge of\nthe selected hardware line.  Values match RM0481 Table 275:\n0=Software Trigger, 1=LPTIM1_CH1,\n2=LPTIM2_CH1, 3=LPTIM3_CH1, 4=EXTI13, 5-15 are reserved.");

        Stm32DtsLowThreshold = this.Config<int>("STM32_DTS_LOW_THRESHOLD")
            .Prompt("DTS low-threshold (\u00b0C)")
            .Default(0)
            .Help("The temperature (in whole \u00b0C) below which the DTS window comparator will\nassert the low-threshold flag (TS1_ITLF).  To disable, set equal to 0.");

        Stm32DtsHighThreshold = this.Config<int>("STM32_DTS_HIGH_THRESHOLD")
            .Prompt("DTS high-threshold (\u00b0C)")
            .Default(100)
            .Help("The temperature (in whole \u00b0C) above which the DTS window comparator will\nassert the high-threshold flag (TS1_ITHF).  Must be >= LOW_THRESHOLD.");

        Stm32DtsItenItef = this.Config<bool>("STM32_DTS_ITEN_ITEF")
            .Prompt("Enable DTS end-of-measurement interrupt (TS1_ITEF)")
            .Default(true)
            .Help("Enable the synchronous \u201cend of measurement\u201d interrupt for the\ndigital temperature sensor.  When set, the driver will attach\nand unmask TS1_ITEF and will call your ISR on every fresh sample.");

        Stm32DtsItenItlf = this.Config<bool>("STM32_DTS_ITEN_ITLF")
            .Prompt("Enable DTS low-threshold interrupt (TS1_ITLF)")
            .Default(false)
            .Help("Enable the synchronous \u201clow threshold crossed\u201d interrupt for the\ndigital temperature sensor.  When set, the driver will unmask\nTS1_ITLF so you can get notified whenever the measured value\ndrops below your programmed low-threshold.");

        Stm32DtsItenIthf = this.Config<bool>("STM32_DTS_ITEN_ITHF")
            .Prompt("Enable DTS high-threshold interrupt (TS1_ITHF)")
            .Default(false)
            .Help("Enable the synchronous \u201chigh threshold crossed\u201d interrupt for the\ndigital temperature sensor.  When set, the driver will unmask\nTS1_ITHF so you can get notified whenever the measured value\nexceeds your programmed high-threshold.");

        if (Stm32DtsRefclkLse.Value)
        {
            Stm32DtsAitenAitef = this.Config<bool>("STM32_DTS_AITEN_AITEF")
                .Prompt("Enable DTS asynchronous end-of-measurement interrupt (TS1_AITEF)")
                .Default(false)
                .Help("Enable the asynchronous end-of-measurement interrupt.  This will\nset TS1_AITEEN in DTS_ITENR and cause an _asynchronous_ wakeup\nevent when a conversion completes (in Stop/Sleep modes).");
        }

        if (Stm32DtsRefclkLse.Value)
        {
            Stm32DtsAitenAitlf = this.Config<bool>("STM32_DTS_AITEN_AITLF")
                .Prompt("Enable DTS asynchronous low-threshold interrupt (TS1_AITLF)")
                .Default(false)
                .Help("Enable the asynchronous low-threshold comparator interrupt.  This\nwill set TS1_AITLEN in DTS_ITENR and generate a wakeup event\nwhen the measurement drops below your low threshold.");
        }

        if (Stm32DtsRefclkLse.Value)
        {
            Stm32DtsAitenAithf = this.Config<bool>("STM32_DTS_AITEN_AITHF")
                .Prompt("Enable DTS asynchronous high-threshold interrupt (TS1_AITHF)")
                .Default(false)
                .Help("Enable the asynchronous high-threshold comparator interrupt.  This\nwill set TS1_AITHEN in DTS_ITENR and generate a wakeup event\nwhen the measurement exceeds your high threshold.");
        }
    }
}
