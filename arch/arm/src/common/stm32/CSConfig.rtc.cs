using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32RtcMenu : Menu
{
    public enum RtcClockSource { Lseclock, Lsiclock, Hseclock }
    public Choice<RtcClockSource> SelectedRtcClockSource { get; private set; } = null!;
    public Config<int> Stm32RtcMagicReg { get; private set; } = null!;
    public Config<Hex> Stm32RtcMagic { get; private set; } = null!;
    public Config<Hex> Stm32RtcMagicTimeSet { get; private set; } = null!;
    public Config<bool> Stm32RtcAutoLseclockStartDrvCapability { get; private set; } = null!;
    public Config<int> Stm32RtcLseclockStartDrvCapability { get; private set; } = null!;
    public Config<int> Stm32RtcLseclockRunDrvCapability { get; private set; } = null!;
    public Config<bool> Stm32RtcLseclockLowerRunDrvCapability { get; private set; } = null!;

    internal Stm32RtcMenu()
    {
        if (Symbols.Stm32Rtc.Value)
        {
            SelectedRtcClockSource = this.Choice<RtcClockSource>(choice =>
            {
                choice.Prompt("RTC clock source");
                choice.Default(RtcClockSource.Lseclock);

                choice.Option(RtcClockSource.Lseclock, "STM32_RTC_LSECLOCK", "LSE clock")
                    .Help("Drive the RTC with the LSE clock");

                choice.Option(RtcClockSource.Lsiclock, "STM32_RTC_LSICLOCK", "LSI clock")
                    .Help("Drive the RTC with the LSI clock");

                choice.Option(RtcClockSource.Hseclock, "STM32_RTC_HSECLOCK", "HSE clock")
                    .Help("Drive the RTC with the HSE clock, divided down to 1MHz.");
            });
        }

        if (Symbols.Stm32HaveRtcMagic.Value)
        {
            Stm32RtcMagicReg = this.Config<int>("STM32_RTC_MAGIC_REG")
                .Prompt("BKP register")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("19"), when: static () => Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Rtc.Value && !Symbols.Stm32HaveRtcCounter.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("31"), when: static () => Symbols.Stm32HaveRtcSubseconds.Value || Symbols.ArchChipStm32u5.Value)
                .Help("The BKP register used to store/check the Magic value to determine if\nRTC is already setup");
        }

        if (Symbols.Stm32HaveRtcMagic.Value)
        {
            Stm32RtcMagic = this.Config<Hex>("STM32_RTC_MAGIC")
                .Prompt("RTC Magic 1")
                .Default(static () => RuleValue.From("0xfacefeed"))
                .Help("Value used as Magic to determine if the RTC is already setup");
        }

        if (Symbols.Stm32HaveRtcMagic.Value)
        {
            Stm32RtcMagicTimeSet = this.Config<Hex>("STM32_RTC_MAGIC_TIME_SET")
                .Prompt("RTC Magic 2")
                .Default(static () => RuleValue.From("0xf00dface"))
                .Help("Value used as Magic to determine if the RTC has been setup and has\ntime set");
        }

        if ((Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL5U5.Value) && Symbols.Stm32Rtc.Value && SelectedRtcClockSource.Is(RtcClockSource.Lseclock))
        {
            Stm32RtcAutoLseclockStartDrvCapability = this.Config<bool>("STM32_RTC_AUTO_LSECLOCK_START_DRV_CAPABILITY")
                .Prompt("Automatically boost the LSE oscillator drive capability level until it starts-up")
                .Help("This will cycle through the values from low to high. To avoid\ndamaging the crystal. We want to use the lowest setting that gets\nthe OSC running. See app note AN2867\n\n        0 = Low drive capability (default)\n        1 = Medium high drive capability\n        2 = Medium low drive capability\n        3 = High drive capability");
        }

        if (((Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL5U5.Value) && !Stm32RtcAutoLseclockStartDrvCapability.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32wb.Value) && Symbols.Stm32Rtc.Value && SelectedRtcClockSource.Is(RtcClockSource.Lseclock))
        {
            Stm32RtcLseclockStartDrvCapability = this.Config<int>("STM32_RTC_LSECLOCK_START_DRV_CAPABILITY")
                .Prompt("LSE oscillator drive capability level at LSE start-up")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: () => (Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL5U5.Value) && !Stm32RtcAutoLseclockStartDrvCapability.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32wb.Value)
                .Help("0 = Low drive capability (default)\n1 = Medium high drive capability\n2 = Medium low drive capability\n3 = High drive capability");
        }

        if (((Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL5U5.Value) && !Stm32RtcAutoLseclockStartDrvCapability.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32wb.Value) && Symbols.Stm32Rtc.Value && SelectedRtcClockSource.Is(RtcClockSource.Lseclock) && !Symbols.Stm32CommonL5U5.Value)
        {
            Stm32RtcLseclockRunDrvCapability = this.Config<int>("STM32_RTC_LSECLOCK_RUN_DRV_CAPABILITY")
                .Prompt("LSE oscillator drive capability level after LSE start-up")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: () => (Symbols.Stm32CommonF7H7.Value || Symbols.Stm32CommonL5U5.Value) && !Stm32RtcAutoLseclockStartDrvCapability.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32wb.Value)
                .Help("0 = Low drive capability (default)\n1 = Medium high drive capability\n2 = Medium low drive capability\n3 = High drive capability");
        }

        if (Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Rtc.Value && SelectedRtcClockSource.Is(RtcClockSource.Lseclock) && !Stm32RtcAutoLseclockStartDrvCapability.Value)
        {
            Stm32RtcLseclockLowerRunDrvCapability = this.Config<bool>("STM32_RTC_LSECLOCK_LOWER_RUN_DRV_CAPABILITY")
                .Prompt("Decrease LSE oscillator drive capability after LSE start-up")
                .Help("The LSE oscillator drive capability can remain at the level used\nduring LSE start-up at run-time, or it can be reduced to the\n'Low drive capability' once the LSE started up successfully.");
        }
    }
}
