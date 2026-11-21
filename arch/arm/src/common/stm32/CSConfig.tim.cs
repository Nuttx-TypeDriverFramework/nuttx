using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32TimMenu : Menu
{
    public enum SelectTim1AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim2AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim3AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim4AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim5AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim8AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim15AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectAdcForUseWithTim6 { Adc1, Adc2, Adc3 }
    public enum SelectTim1DacChannel { Dac1, Dac2 }
    public enum SelectTim2DacChannel { Dac1, Dac2 }
    public enum SelectTim3DacChannel { Dac1, Dac2 }
    public enum SelectTim4DacChannel { Dac1, Dac2 }
    public enum SelectTim5DacChannel { Dac1, Dac2 }
    public enum SelectTim6DacChannel { Dac1, Dac2 }
    public enum SelectTim7DacChannel { Dac1, Dac2 }
    public enum SelectTim8DacChannel { Dac1, Dac2 }
    public enum SelectTim9DacChannel { Dac1, Dac2 }
    public enum SelectTim10DacChannel { Dac1, Dac2 }
    public enum SelectTim11DacChannel { Dac1, Dac2 }
    public enum SelectTim12DacChannel { Dac1, Dac2 }
    public enum SelectTim13DacChannel { Dac1, Dac2 }
    public enum SelectTim14DacChannel { Dac1, Dac2 }
    public enum InputChannelSamplingFrequency { Fdts, Ckint, Fdts2, Fdts4, Fdts8, Fdts16, Fdts32 }
    public enum InputChannelEventCount { Value1, Value2, Value4, Value5, Value6, Value8 }
    public enum Lptim1ClockSource { Apb1, Lse, Lsi, Hsi }
    public enum Lptim2ClockSource { Apb1, Lse, Lsi, Hsi }
    public Config<bool> Stm32Lptim1HaveCh1out { get; private set; } = null!;
    public Config<bool> Stm32Lptim1HaveCh1nout { get; private set; } = null!;
    public Config<bool> Stm32Lptim2HaveCh1out { get; private set; } = null!;
    public Config<bool> Stm32Lptim2HaveCh1nout { get; private set; } = null!;
    public Config<bool> Stm32Cap { get; private set; } = null!;
    public Config<bool> Stm32Pulsecount { get; private set; } = null!;
    public Config<bool> Stm32Qe { get; private set; } = null!;
    public Config<bool> Stm32PwmMultichanL5Timers { get; private set; } = null!;
    public Config<bool> Stm32QencoderTims14 { get; private set; } = null!;
    public Config<bool> Stm32QencoderTims18 { get; private set; } = null!;
    public Config<bool> Stm32QencoderMain { get; private set; } = null!;
    public Config<bool> Stm32QencoderStm32 { get; private set; } = null!;
    public Config<bool> Stm32QencoderF0 { get; private set; } = null!;
    public Config<bool> Stm32Pwm { get; private set; } = null!;
    public Stm32TimTimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public Config<bool> Stm32TimxCap { get; private set; } = null!;
    public Choice<SelectTim1AdcChannel> SelectedSelectTim1AdcChannel { get; private set; } = null!;
    public Choice<SelectTim2AdcChannel> SelectedSelectTim2AdcChannel { get; private set; } = null!;
    public Choice<SelectTim3AdcChannel> SelectedSelectTim3AdcChannel { get; private set; } = null!;
    public Choice<SelectTim4AdcChannel> SelectedSelectTim4AdcChannel { get; private set; } = null!;
    public Choice<SelectTim5AdcChannel> SelectedSelectTim5AdcChannel { get; private set; } = null!;
    public Choice<SelectTim8AdcChannel> SelectedSelectTim8AdcChannel { get; private set; } = null!;
    public Choice<SelectTim15AdcChannel> SelectedSelectTim15AdcChannel { get; private set; } = null!;
    public Choice<SelectAdcForUseWithTim6> SelectedSelectAdcForUseWithTim6 { get; private set; } = null!;
    public Config<bool> Stm32Tim1Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim2Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim3Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim4Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim5Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim8Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim15Adc { get; private set; } = null!;
    public Config<bool> Stm32Tim6Adc { get; private set; } = null!;
    public Choice<SelectTim1DacChannel> SelectedSelectTim1DacChannel { get; private set; } = null!;
    public Choice<SelectTim2DacChannel> SelectedSelectTim2DacChannel { get; private set; } = null!;
    public Choice<SelectTim3DacChannel> SelectedSelectTim3DacChannel { get; private set; } = null!;
    public Choice<SelectTim4DacChannel> SelectedSelectTim4DacChannel { get; private set; } = null!;
    public Choice<SelectTim5DacChannel> SelectedSelectTim5DacChannel { get; private set; } = null!;
    public Choice<SelectTim6DacChannel> SelectedSelectTim6DacChannel { get; private set; } = null!;
    public Choice<SelectTim7DacChannel> SelectedSelectTim7DacChannel { get; private set; } = null!;
    public Choice<SelectTim8DacChannel> SelectedSelectTim8DacChannel { get; private set; } = null!;
    public Choice<SelectTim9DacChannel> SelectedSelectTim9DacChannel { get; private set; } = null!;
    public Choice<SelectTim10DacChannel> SelectedSelectTim10DacChannel { get; private set; } = null!;
    public Choice<SelectTim11DacChannel> SelectedSelectTim11DacChannel { get; private set; } = null!;
    public Choice<SelectTim12DacChannel> SelectedSelectTim12DacChannel { get; private set; } = null!;
    public Choice<SelectTim13DacChannel> SelectedSelectTim13DacChannel { get; private set; } = null!;
    public Choice<SelectTim14DacChannel> SelectedSelectTim14DacChannel { get; private set; } = null!;
    public Config<bool> Stm32Tim1Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim2Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim3Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim4Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim5Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim6Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim7Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim8Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim9Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim10Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim11Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim12Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim13Dac { get; private set; } = null!;
    public Config<bool> Stm32Tim14Dac { get; private set; } = null!;
    public Choice<InputChannelSamplingFrequency> SelectedInputChannelSamplingFrequency { get; private set; } = null!;
    public Choice<InputChannelEventCount> SelectedInputChannelEventCount { get; private set; } = null!;
    public Choice<Lptim1ClockSource> SelectedLptim1ClockSource { get; private set; } = null!;
    public Choice<Lptim2ClockSource> SelectedLptim2ClockSource { get; private set; } = null!;
    public Config<bool> Stm32Oneshot { get; private set; } = null!;
    public Config<bool> Stm32Freerun { get; private set; } = null!;
    public Config<int> Stm32OneshotMaxtimers { get; private set; } = null!;
    public Config<bool> Stm32PwmLlOps { get; private set; } = null!;
    public Config<bool> Stm32Tim1Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim1Mode { get; private set; } = null!;
    public Config<int> Stm32Tim1Lock { get; private set; } = null!;
    public Config<int> Stm32Tim1Tdts { get; private set; } = null!;
    public Config<int> Stm32Tim1Deadtime { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch2nout { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch3nout { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch4out { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel5 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch5mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch5out { get; private set; } = null!;
    public Config<bool> Stm32Tim1Channel6 { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch6mode { get; private set; } = null!;
    public Config<bool> Stm32Tim1Ch6out { get; private set; } = null!;
    public Config<int> Stm32Tim1Channel { get; private set; } = null!;
    public Config<int> Stm32Tim1Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim2Mode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim2Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim2Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim2Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim2Ch4out { get; private set; } = null!;
    public Config<int> Stm32Tim2Channel { get; private set; } = null!;
    public Config<int> Stm32Tim2Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim3Mode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim3Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim3Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim3Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim3Ch4out { get; private set; } = null!;
    public Config<int> Stm32Tim3Channel { get; private set; } = null!;
    public Config<int> Stm32Tim3Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim4Mode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim4Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim4Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim4Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim4Ch4out { get; private set; } = null!;
    public Config<int> Stm32Tim4Channel { get; private set; } = null!;
    public Config<int> Stm32Tim4Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim5Mode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim5Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim5Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim5Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim5Ch4out { get; private set; } = null!;
    public Config<int> Stm32Tim5Channel { get; private set; } = null!;
    public Config<int> Stm32Tim5Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim8Mode { get; private set; } = null!;
    public Config<int> Stm32Tim8Lock { get; private set; } = null!;
    public Config<int> Stm32Tim8Deadtime { get; private set; } = null!;
    public Config<int> Stm32Tim8Tdts { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch2out { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch2nout { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel3 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch3mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch3out { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch3nout { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel4 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch4mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch4out { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel5 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch5mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch5out { get; private set; } = null!;
    public Config<bool> Stm32Tim8Channel6 { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch6mode { get; private set; } = null!;
    public Config<bool> Stm32Tim8Ch6out { get; private set; } = null!;
    public Config<int> Stm32Tim8Channel { get; private set; } = null!;
    public Config<int> Stm32Tim8Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim9Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim9Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim9Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim9Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim9Ch2out { get; private set; } = null!;
    public Config<int> Stm32Tim9Channel { get; private set; } = null!;
    public Config<int> Stm32Tim9Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim10Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim10Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim10Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim10Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim10Channel { get; private set; } = null!;
    public Config<int> Stm32Tim10Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim11Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim11Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim11Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim11Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim11Channel { get; private set; } = null!;
    public Config<int> Stm32Tim11Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim12Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim12Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim12Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim12Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim12Ch2out { get; private set; } = null!;
    public Config<int> Stm32Tim12Channel { get; private set; } = null!;
    public Config<int> Stm32Tim12Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim13Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim13Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim13Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim13Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim13Channel { get; private set; } = null!;
    public Config<int> Stm32Tim13Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim14Pwm { get; private set; } = null!;
    public Config<bool> Stm32Tim14Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim14Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim14Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim14Channel { get; private set; } = null!;
    public Config<int> Stm32Tim14Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim15Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim15Lock { get; private set; } = null!;
    public Config<int> Stm32Tim15Tdts { get; private set; } = null!;
    public Config<int> Stm32Tim15Deadtime { get; private set; } = null!;
    public Config<bool> Stm32Tim15Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim15Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Tim15Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim15Channel2 { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch2mode { get; private set; } = null!;
    public Config<bool> Stm32Tim15Ch2out { get; private set; } = null!;
    public Config<int> Stm32Tim15Channel { get; private set; } = null!;
    public Config<bool> Stm32Tim15Ch2nout { get; private set; } = null!;
    public Config<int> Stm32Tim15Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim16Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim16Lock { get; private set; } = null!;
    public Config<int> Stm32Tim16Tdts { get; private set; } = null!;
    public Config<int> Stm32Tim16Deadtime { get; private set; } = null!;
    public Config<bool> Stm32Tim16Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim16Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim16Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim16Channel { get; private set; } = null!;
    public Config<int> Stm32Tim16Chmode { get; private set; } = null!;
    public Config<bool> Stm32Tim17Pwm { get; private set; } = null!;
    public Config<int> Stm32Tim17Lock { get; private set; } = null!;
    public Config<int> Stm32Tim17Tdts { get; private set; } = null!;
    public Config<int> Stm32Tim17Deadtime { get; private set; } = null!;
    public Config<bool> Stm32Tim17Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim17Ch1mode { get; private set; } = null!;
    public Config<bool> Stm32Tim17Ch1out { get; private set; } = null!;
    public Config<int> Stm32Tim17Channel { get; private set; } = null!;
    public Config<int> Stm32Tim17Chmode { get; private set; } = null!;
    public Config<bool> Stm32PwmMultichan { get; private set; } = null!;
    public Config<bool> Stm32Tim1Pulsecount { get; private set; } = null!;
    public Config<int> Stm32Tim1PulsecountTdts { get; private set; } = null!;
    public Config<int> Stm32Tim1PulsecountChannel { get; private set; } = null!;
    public Config<int> Stm32Tim1PulsecountPol { get; private set; } = null!;
    public Config<int> Stm32Tim1PulsecountIdle { get; private set; } = null!;
    public Config<bool> Stm32Tim8Pulsecount { get; private set; } = null!;
    public Config<int> Stm32Tim8PulsecountTdts { get; private set; } = null!;
    public Config<int> Stm32Tim8PulsecountChannel { get; private set; } = null!;
    public Config<int> Stm32Tim8PulsecountPol { get; private set; } = null!;
    public Config<int> Stm32Tim8PulsecountIdle { get; private set; } = null!;
    public Config<bool> Stm32PwmTrgo { get; private set; } = null!;
    public Config<bool> Stm32Tim1Cap { get; private set; } = null!;
    public Config<int> Stm32Tim1Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim2Cap { get; private set; } = null!;
    public Config<int> Stm32Tim2Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim3Cap { get; private set; } = null!;
    public Config<int> Stm32Tim3Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim4Cap { get; private set; } = null!;
    public Config<int> Stm32Tim4Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim5Cap { get; private set; } = null!;
    public Config<int> Stm32Tim5Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim8Cap { get; private set; } = null!;
    public Config<int> Stm32Tim8Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim9Cap { get; private set; } = null!;
    public Config<bool> Stm32Tim10Cap { get; private set; } = null!;
    public Config<bool> Stm32Tim11Cap { get; private set; } = null!;
    public Config<bool> Stm32Tim12Cap { get; private set; } = null!;
    public Config<int> Stm32Tim12Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim13Cap { get; private set; } = null!;
    public Config<int> Stm32Tim13Clock { get; private set; } = null!;
    public Config<bool> Stm32Tim14Cap { get; private set; } = null!;
    public Config<int> Stm32Tim14Clock { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch1npol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch1nidle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch2npol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch2nidle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch3npol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch3nidle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch5pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch5idle { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch6pol { get; private set; } = null!;
    public Config<int> Stm32Tim1Ch6idle { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim2Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim3Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim4Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim5Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch1npol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch1nidle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch2npol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch2nidle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch3pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch3idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch3npol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch3nidle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch4pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch4idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch5pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch5idle { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch6pol { get; private set; } = null!;
    public Config<int> Stm32Tim8Ch6idle { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim9Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim10Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim10Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim11Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim11Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim12Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim13Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim13Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim14Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim14Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch1npol { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch1nidle { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch2pol { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch2idle { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch2npol { get; private set; } = null!;
    public Config<int> Stm32Tim15Ch2nidle { get; private set; } = null!;
    public Config<int> Stm32Tim16Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim16Ch1idle { get; private set; } = null!;
    public Config<int> Stm32Tim17Ch1pol { get; private set; } = null!;
    public Config<int> Stm32Tim17Ch1idle { get; private set; } = null!;
    public Config<bool> Stm32QencoderDisableExtend16btimers { get; private set; } = null!;
    public Config<bool> Stm32QencoderIndexPin { get; private set; } = null!;
    public Config<bool> Stm32Tim1Qe { get; private set; } = null!;
    public Config<int> Stm32Tim1Qepsc { get; private set; } = null!;
    public Config<bool> Stm32Tim2Qe { get; private set; } = null!;
    public Config<int> Stm32Tim2Qepsc { get; private set; } = null!;
    public Config<bool> Stm32Tim3Qe { get; private set; } = null!;
    public Config<int> Stm32Tim3Qepsc { get; private set; } = null!;
    public Config<bool> Stm32Tim4Qe { get; private set; } = null!;
    public Config<int> Stm32Tim4Qepsc { get; private set; } = null!;
    public Config<bool> Stm32Tim5Qe { get; private set; } = null!;
    public Config<int> Stm32Tim5Qepsc { get; private set; } = null!;
    public Config<bool> Stm32Tim8Qe { get; private set; } = null!;
    public Config<int> Stm32Tim8Qepsc { get; private set; } = null!;
    public Config<bool> Stm32QencoderFilter { get; private set; } = null!;
    public Config<bool> Stm32Tim16Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim17Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim15Cap { get; private set; } = null!;
    public Config<bool> Stm32Tim16Cap { get; private set; } = null!;
    public Config<bool> Stm32Tim17Cap { get; private set; } = null!;
    public Config<int> Stm32Tim15Clock { get; private set; } = null!;
    public Config<int> Stm32Tim16Clock { get; private set; } = null!;
    public Config<int> Stm32Tim17Clock { get; private set; } = null!;
    public Config<bool> Stm32Lptim1Cap { get; private set; } = null!;
    public Config<int> Stm32Lptim1Clock { get; private set; } = null!;
    public Config<bool> Stm32Lptim2Cap { get; private set; } = null!;
    public Config<int> Stm32Lptim2Clock { get; private set; } = null!;
    public Config<int> Stm32Lptim1Channel { get; private set; } = null!;
    public Config<int> Stm32Lptim2Channel { get; private set; } = null!;
    public Config<bool> Stm32Lptim3Cap { get; private set; } = null!;
    public Config<int> Stm32Lptim3Channel { get; private set; } = null!;
    public Config<int> Stm32Lptim3Clock { get; private set; } = null!;
    public Config<bool> Stm32Lptim4Cap { get; private set; } = null!;
    public Config<int> Stm32Lptim4Channel { get; private set; } = null!;
    public Config<int> Stm32Lptim4Clock { get; private set; } = null!;
    public Config<bool> Stm32Lptim5Cap { get; private set; } = null!;
    public Config<int> Stm32Lptim5Channel { get; private set; } = null!;
    public Config<int> Stm32Lptim5Clock { get; private set; } = null!;
    public Config<int> Stm32TicklessOneshot { get; private set; } = null!;
    public Config<int> Stm32TicklessFreerun { get; private set; } = null!;
    public Config<bool> Stm32Lptim1Pwm { get; private set; } = null!;
    public Config<bool> Stm32Lptim2Pwm { get; private set; } = null!;
    public Config<bool> Stm32Lptim1Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Lptim1Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Lptim2Ch1out { get; private set; } = null!;
    public Config<bool> Stm32Lptim2Ch1nout { get; private set; } = null!;
    public Config<bool> Stm32Tim2Channel5 { get; private set; } = null!;
    public Config<bool> Stm32Tim3Channel5 { get; private set; } = null!;
    public Config<bool> Stm32Tim4Channel5 { get; private set; } = null!;
    public Config<bool> Stm32Tim5Channel5 { get; private set; } = null!;
    public Stm32TimTimerConfigurationMenu2 TimerConfiguration2 { get; private set; } = null!;

    internal Stm32TimMenu()
    {
        Stm32Lptim1HaveCh1out = this.Config<bool>("STM32_LPTIM1_HAVE_CH1OUT")
            .Default(true, when: static () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Symbols.Stm32Lptim1Channel1.Value)
            .Default(true, when: static () => (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim1Pwm.Value && !Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Lptim1Channel.Raw == RuleValue.From("1"));

        Stm32Lptim1HaveCh1nout = this.Config<bool>("STM32_LPTIM1_HAVE_CH1NOUT")
            .Default(true, when: () => Stm32Lptim1HaveCh1out.Value && Symbols.Stm32Lptim1Ch1out.Value)
            .Default(true, when: static () => (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim1Pwm.Value && !Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Lptim1Channel.Raw == RuleValue.From("1"));

        Stm32Lptim2HaveCh1out = this.Config<bool>("STM32_LPTIM2_HAVE_CH1OUT")
            .Default(true, when: static () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim2Pwm.Value && Symbols.Stm32PwmMultichan.Value && Symbols.Stm32Lptim2Channel1.Value)
            .Default(true, when: static () => (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim2Pwm.Value && !Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Lptim2Channel.Raw == RuleValue.From("1"));

        Stm32Lptim2HaveCh1nout = this.Config<bool>("STM32_LPTIM2_HAVE_CH1NOUT")
            .Default(true, when: () => Stm32Lptim2HaveCh1out.Value && Symbols.Stm32Lptim2Ch1out.Value)
            .Default(true, when: static () => (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim2Pwm.Value && !Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Lptim2Channel.Raw == RuleValue.From("1"));

        Stm32Cap = this.Config<bool>("STM32_CAP")
            .Default(false);

        if (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF0L0G0C0.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value)
        {
            Stm32Pulsecount = this.Config<bool>("STM32_PULSECOUNT");
            if (Symbols.Stm32Pulsecount.Value)
            {
                Symbols.ArchHavePulsecount.Value = true;
                Symbols.Pulsecount.Value = true;
            }
        }

        Stm32Qe = this.Config<bool>("STM32_QE")
            .Default(false);

        Stm32PwmMultichanL5Timers = this.Config<bool>("STM32_PWM_MULTICHAN_L5_TIMERS")
            .Default(true, when: static () => Symbols.Stm32Tim1Pwm.Value || Symbols.Stm32Tim2Pwm.Value || Symbols.Stm32Tim3Pwm.Value)
            .Default(true, when: static () => Symbols.Stm32Tim4Pwm.Value || Symbols.Stm32Tim5Pwm.Value || Symbols.Stm32Tim8Pwm.Value)
            .Default(true, when: static () => Symbols.Stm32Tim15Pwm.Value || Symbols.Stm32Tim16Pwm.Value || Symbols.Stm32Tim17Pwm.Value);

        Stm32QencoderTims14 = this.Config<bool>("STM32_QENCODER_TIMS_1_4")
            .Default(true, when: static () => Symbols.Stm32Tim1.Value || Symbols.Stm32Tim2.Value || Symbols.Stm32Tim3.Value || Symbols.Stm32Tim4.Value);

        Stm32QencoderTims18 = this.Config<bool>("STM32_QENCODER_TIMS_1_8")
            .Default(true, when: () => Stm32QencoderTims14.Value)
            .Default(true, when: static () => Symbols.Stm32Tim5.Value || Symbols.Stm32Tim8.Value);

        Stm32QencoderMain = this.Config<bool>("STM32_QENCODER_MAIN")
            .Default(true, when: () => Symbols.Stm32HaveQencoderMain.Value && Symbols.SensorsQencoder.Value && Stm32QencoderTims18.Value);

        Stm32QencoderStm32 = this.Config<bool>("STM32_QENCODER_STM32")
            .Default(true, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.SensorsQencoder.Value && Stm32QencoderTims18.Value);

        Stm32QencoderF0 = this.Config<bool>("STM32_QENCODER_F0")
            .Default(true, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.SensorsQencoder.Value && Stm32QencoderTims14.Value);

        Stm32Pwm = this.Config<bool>("STM32_PWM");

        if (Symbols.Stm32HaveLptimChannel.Value || Symbols.Stm32HaveTimAdcChannel.Value)
        {
            TimerConfiguration = this.Add(new Stm32TimTimerConfigurationMenu());
        }

        if (Symbols.ArchChipStm32h7.Raw)
        {
            Stm32TimxCap = this.Config<bool>("STM32_TIMX_CAP")
                .Prompt("Helpers for Capture Drivers")
                .Default(false);
        }

        if (Symbols.Stm32Tim1Adc.Value)
        {
            SelectedSelectTim1AdcChannel = this.Choice<SelectTim1AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM1 ADC channel");
                choice.Default(SelectTim1AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc1, "STM32_TIM1_ADC1", "TIM1 ADC channel 1")
                        .Help("Reserve TIM1 to trigger ADC1");
                    if (choice.Is(SelectTim1AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc2, "STM32_TIM1_ADC2", "TIM1 ADC channel 2")
                        .Help("Reserve TIM1 to trigger ADC2");
                    if (choice.Is(SelectTim1AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc3, "STM32_TIM1_ADC3", "TIM1 ADC channel 3")
                        .Help("Reserve TIM1 to trigger ADC3");
                    if (choice.Is(SelectTim1AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim2Adc.Value)
        {
            SelectedSelectTim2AdcChannel = this.Choice<SelectTim2AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM2 ADC channel");
                choice.Default(SelectTim2AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc1, "STM32_TIM2_ADC1", "TIM2 ADC channel 1")
                        .Help("Reserve TIM2 to trigger ADC1");
                    if (choice.Is(SelectTim2AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc2, "STM32_TIM2_ADC2", "TIM2 ADC channel 2")
                        .Help("Reserve TIM2 to trigger ADC2");
                    if (choice.Is(SelectTim2AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc3, "STM32_TIM2_ADC3", "TIM2 ADC channel 3")
                        .Help("Reserve TIM2 to trigger ADC3");
                    if (choice.Is(SelectTim2AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim3Adc.Value)
        {
            SelectedSelectTim3AdcChannel = this.Choice<SelectTim3AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM3 ADC channel");
                choice.Default(SelectTim3AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc1, "STM32_TIM3_ADC1", "TIM3 ADC channel 1")
                        .Help("Reserve TIM3 to trigger ADC1");
                    if (choice.Is(SelectTim3AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc2, "STM32_TIM3_ADC2", "TIM3 ADC channel 2")
                        .Help("Reserve TIM3 to trigger ADC2");
                    if (choice.Is(SelectTim3AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc3, "STM32_TIM3_ADC3", "TIM3 ADC channel 3")
                        .Help("Reserve TIM3 to trigger ADC3");
                    if (choice.Is(SelectTim3AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim4Adc.Value)
        {
            SelectedSelectTim4AdcChannel = this.Choice<SelectTim4AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM4 ADC channel");
                choice.Default(SelectTim4AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc1, "STM32_TIM4_ADC1", "TIM4 ADC channel 1")
                        .Help("Reserve TIM4 to trigger ADC1");
                    if (choice.Is(SelectTim4AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc2, "STM32_TIM4_ADC2", "TIM4 ADC channel 2")
                        .Help("Reserve TIM4 to trigger ADC2");
                    if (choice.Is(SelectTim4AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc3, "STM32_TIM4_ADC3", "TIM4 ADC channel 3")
                        .Help("Reserve TIM4 to trigger ADC3");
                    if (choice.Is(SelectTim4AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim5Adc.Value)
        {
            SelectedSelectTim5AdcChannel = this.Choice<SelectTim5AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM5 ADC channel");
                choice.Default(SelectTim5AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc1, "STM32_TIM5_ADC1", "TIM5 ADC channel 1")
                        .Help("Reserve TIM5 to trigger ADC1");
                    if (choice.Is(SelectTim5AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc2, "STM32_TIM5_ADC2", "TIM5 ADC channel 2")
                        .Help("Reserve TIM5 to trigger ADC2");
                    if (choice.Is(SelectTim5AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc3, "STM32_TIM5_ADC3", "TIM5 ADC channel 3")
                        .Help("Reserve TIM5 to trigger ADC3");
                    if (choice.Is(SelectTim5AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim8Adc.Value)
        {
            SelectedSelectTim8AdcChannel = this.Choice<SelectTim8AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM8 ADC channel");
                choice.Default(SelectTim8AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc1, "STM32_TIM8_ADC1", "TIM8 ADC channel 1")
                        .Help("Reserve TIM8 to trigger ADC1");
                    if (choice.Is(SelectTim8AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc2, "STM32_TIM8_ADC2", "TIM8 ADC channel 2")
                        .Help("Reserve TIM8 to trigger ADC2");
                    if (choice.Is(SelectTim8AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc3, "STM32_TIM8_ADC3", "TIM8 ADC channel 3")
                        .Help("Reserve TIM8 to trigger ADC3");
                    if (choice.Is(SelectTim8AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim15Adc.Value)
        {
            SelectedSelectTim15AdcChannel = this.Choice<SelectTim15AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM15 ADC channel");
                choice.Default(SelectTim15AdcChannel.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectTim15AdcChannel.Adc1, "STM32_TIM15_ADC1", "TIM15 ADC channel 1")
                        .Help("Reserve TIM15 to trigger ADC1");
                    if (choice.Is(SelectTim15AdcChannel.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectTim15AdcChannel.Adc2, "STM32_TIM15_ADC2", "TIM15 ADC channel 2")
                        .Help("Reserve TIM15 to trigger ADC2");
                    if (choice.Is(SelectTim15AdcChannel.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectTim15AdcChannel.Adc3, "STM32_TIM15_ADC3", "TIM15 ADC channel 3")
                        .Help("Reserve TIM15 to trigger ADC3");
                    if (choice.Is(SelectTim15AdcChannel.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Tim6Adc.Value)
        {
            SelectedSelectAdcForUseWithTim6 = this.Choice<SelectAdcForUseWithTim6>(choice =>
            {
                choice.Prompt("Select ADC for use with TIM6");
                choice.Default(SelectAdcForUseWithTim6.Adc1);

                if (Symbols.Stm32Adc1.Value)
                {
                    choice.Option(SelectAdcForUseWithTim6.Adc1, "STM32_TIM6_ADC1", "Use TIM6 for ADC1")
                        .Help("Reserve TIM6 to trigger ADC1");
                    if (choice.Is(SelectAdcForUseWithTim6.Adc1))
                    {
                        Symbols.Stm32Adc1HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc2.Value)
                {
                    choice.Option(SelectAdcForUseWithTim6.Adc2, "STM32_TIM6_ADC2", "Use TIM6 for ADC2")
                        .Help("Reserve TIM6 to trigger ADC2");
                    if (choice.Is(SelectAdcForUseWithTim6.Adc2))
                    {
                        Symbols.Stm32Adc2HaveTimer.Value = true;
                    }
                }

                if (Symbols.Stm32Adc3.Value)
                {
                    choice.Option(SelectAdcForUseWithTim6.Adc3, "STM32_TIM6_ADC3", "Use TIM6 for ADC3")
                        .Help("Reserve TIM6 to trigger ADC3");
                    if (choice.Is(SelectAdcForUseWithTim6.Adc3))
                    {
                        Symbols.Stm32Adc3HaveTimer.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Tim1.Value)
        {
            Stm32Tim1Adc = this.Config<bool>("STM32_TIM1_ADC")
                .Prompt("TIM1 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM1 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Tim2.Value)
        {
            Stm32Tim2Adc = this.Config<bool>("STM32_TIM2_ADC")
                .Prompt("TIM2 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM2 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Tim3.Value)
        {
            Stm32Tim3Adc = this.Config<bool>("STM32_TIM3_ADC")
                .Prompt("TIM3 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM3 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Tim4.Value)
        {
            Stm32Tim4Adc = this.Config<bool>("STM32_TIM4_ADC")
                .Prompt("TIM4 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM4 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Tim5.Value && Symbols.Stm32Adc.Value)
        {
            Stm32Tim5Adc = this.Config<bool>("STM32_TIM5_ADC")
                .Prompt("TIM5 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM5 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Adc.Value && Symbols.Stm32Tim8.Value)
        {
            Stm32Tim8Adc = this.Config<bool>("STM32_TIM8_ADC")
                .Prompt("TIM8 ADC")
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM8 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Tim15.Value && Symbols.Stm32Adc.Value)
        {
            Stm32Tim15Adc = this.Config<bool>("STM32_TIM15_ADC")
                .Prompt("TIM15 ADC")
                .Help("Reserve timer 1 for use by ADC");
        }

        if (Symbols.Stm32HaveTimAdcTrigger.Value && Symbols.Stm32Tim6.Value && Symbols.Stm32Adc.Value)
        {
            Stm32Tim6Adc = this.Config<bool>("STM32_TIM6_ADC")
                .Prompt("TIM6 ADC")
                .Help("Reserve timer 6 for use by ADC\n\nTimer devices may be used for different purposes.  If STM32_TIM6 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32Tim1Dac.Value)
        {
            SelectedSelectTim1DacChannel = this.Choice<SelectTim1DacChannel>(choice =>
            {
                choice.Prompt("Select TIM1 DAC channel");
                choice.Default(SelectTim1DacChannel.Dac1);

                choice.Option(SelectTim1DacChannel.Dac1, "STM32_TIM1_DAC1", "TIM1 DAC channel 1")
                    .Help("Reserve TIM1 to trigger DAC1");

                choice.Option(SelectTim1DacChannel.Dac2, "STM32_TIM1_DAC2", "TIM1 DAC channel 2")
                    .Help("Reserve TIM1 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim2Dac.Value)
        {
            SelectedSelectTim2DacChannel = this.Choice<SelectTim2DacChannel>(choice =>
            {
                choice.Prompt("Select TIM2 DAC channel");
                choice.Default(SelectTim2DacChannel.Dac1);

                choice.Option(SelectTim2DacChannel.Dac1, "STM32_TIM2_DAC1", "TIM2 DAC channel 1")
                    .Help("Reserve TIM2 to trigger DAC1");

                choice.Option(SelectTim2DacChannel.Dac2, "STM32_TIM2_DAC2", "TIM2 DAC channel 2")
                    .Help("Reserve TIM2 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim3Dac.Value)
        {
            SelectedSelectTim3DacChannel = this.Choice<SelectTim3DacChannel>(choice =>
            {
                choice.Prompt("Select TIM3 DAC channel");
                choice.Default(SelectTim3DacChannel.Dac1);

                choice.Option(SelectTim3DacChannel.Dac1, "STM32_TIM3_DAC1", "TIM3 DAC channel 1")
                    .Help("Reserve TIM3 to trigger DAC1");

                choice.Option(SelectTim3DacChannel.Dac2, "STM32_TIM3_DAC2", "TIM3 DAC channel 2")
                    .Help("Reserve TIM3 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim4Dac.Value)
        {
            SelectedSelectTim4DacChannel = this.Choice<SelectTim4DacChannel>(choice =>
            {
                choice.Prompt("Select TIM4 DAC channel");
                choice.Default(SelectTim4DacChannel.Dac1);

                choice.Option(SelectTim4DacChannel.Dac1, "STM32_TIM4_DAC1", "TIM4 DAC channel 1")
                    .Help("Reserve TIM4 to trigger DAC1");

                choice.Option(SelectTim4DacChannel.Dac2, "STM32_TIM4_DAC2", "TIM4 DAC channel 2")
                    .Help("Reserve TIM4 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim5Dac.Value)
        {
            SelectedSelectTim5DacChannel = this.Choice<SelectTim5DacChannel>(choice =>
            {
                choice.Prompt("Select TIM5 DAC channel");
                choice.Default(SelectTim5DacChannel.Dac1);

                choice.Option(SelectTim5DacChannel.Dac1, "STM32_TIM5_DAC1", "TIM5 DAC channel 1")
                    .Help("Reserve TIM5 to trigger DAC1");

                choice.Option(SelectTim5DacChannel.Dac2, "STM32_TIM5_DAC2", "TIM5 DAC channel 2")
                    .Help("Reserve TIM5 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim6Dac.Value)
        {
            SelectedSelectTim6DacChannel = this.Choice<SelectTim6DacChannel>(choice =>
            {
                choice.Prompt("Select TIM6 DAC channel");
                choice.Default(SelectTim6DacChannel.Dac1);

                choice.Option(SelectTim6DacChannel.Dac1, "STM32_TIM6_DAC1", "TIM6 DAC channel 1")
                    .Help("Reserve TIM6 to trigger DAC1");

                choice.Option(SelectTim6DacChannel.Dac2, "STM32_TIM6_DAC2", "TIM6 DAC channel 2")
                    .Help("Reserve TIM6 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim7Dac.Value)
        {
            SelectedSelectTim7DacChannel = this.Choice<SelectTim7DacChannel>(choice =>
            {
                choice.Prompt("Select TIM7 DAC channel");
                choice.Default(SelectTim7DacChannel.Dac1);

                choice.Option(SelectTim7DacChannel.Dac1, "STM32_TIM7_DAC1", "TIM7 DAC channel 1")
                    .Help("Reserve TIM7 to trigger DAC1");

                choice.Option(SelectTim7DacChannel.Dac2, "STM32_TIM7_DAC2", "TIM7 DAC channel 2")
                    .Help("Reserve TIM7 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim8Dac.Value)
        {
            SelectedSelectTim8DacChannel = this.Choice<SelectTim8DacChannel>(choice =>
            {
                choice.Prompt("Select TIM8 DAC channel");
                choice.Default(SelectTim8DacChannel.Dac1);

                choice.Option(SelectTim8DacChannel.Dac1, "STM32_TIM8_DAC1", "TIM8 DAC channel 1")
                    .Help("Reserve TIM8 to trigger DAC1");

                choice.Option(SelectTim8DacChannel.Dac2, "STM32_TIM8_DAC2", "TIM8 DAC channel 2")
                    .Help("Reserve TIM8 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim9Dac.Value)
        {
            SelectedSelectTim9DacChannel = this.Choice<SelectTim9DacChannel>(choice =>
            {
                choice.Prompt("Select TIM9 DAC channel");
                choice.Default(SelectTim9DacChannel.Dac1);

                choice.Option(SelectTim9DacChannel.Dac1, "STM32_TIM9_DAC1", "TIM9 DAC channel 1")
                    .Help("Reserve TIM9 to trigger DAC1");

                choice.Option(SelectTim9DacChannel.Dac2, "STM32_TIM9_DAC2", "TIM9 DAC channel 2")
                    .Help("Reserve TIM9 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim10Dac.Value)
        {
            SelectedSelectTim10DacChannel = this.Choice<SelectTim10DacChannel>(choice =>
            {
                choice.Prompt("Select TIM10 DAC channel");
                choice.Default(SelectTim10DacChannel.Dac1);

                choice.Option(SelectTim10DacChannel.Dac1, "STM32_TIM10_DAC1", "TIM10 DAC channel 1")
                    .Help("Reserve TIM10 to trigger DAC1");

                choice.Option(SelectTim10DacChannel.Dac2, "STM32_TIM10_DAC2", "TIM10 DAC channel 2")
                    .Help("Reserve TIM10 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim11Dac.Value)
        {
            SelectedSelectTim11DacChannel = this.Choice<SelectTim11DacChannel>(choice =>
            {
                choice.Prompt("Select TIM11 DAC channel");
                choice.Default(SelectTim11DacChannel.Dac1);

                choice.Option(SelectTim11DacChannel.Dac1, "STM32_TIM11_DAC1", "TIM11 DAC channel 1")
                    .Help("Reserve TIM11 to trigger DAC1");

                choice.Option(SelectTim11DacChannel.Dac2, "STM32_TIM11_DAC2", "TIM11 DAC channel 2")
                    .Help("Reserve TIM11 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim12Dac.Value)
        {
            SelectedSelectTim12DacChannel = this.Choice<SelectTim12DacChannel>(choice =>
            {
                choice.Prompt("Select TIM12 DAC channel");
                choice.Default(SelectTim12DacChannel.Dac1);

                choice.Option(SelectTim12DacChannel.Dac1, "STM32_TIM12_DAC1", "TIM12 DAC channel 1")
                    .Help("Reserve TIM12 to trigger DAC1");

                choice.Option(SelectTim12DacChannel.Dac2, "STM32_TIM12_DAC2", "TIM12 DAC channel 2")
                    .Help("Reserve TIM12 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim13Dac.Value)
        {
            SelectedSelectTim13DacChannel = this.Choice<SelectTim13DacChannel>(choice =>
            {
                choice.Prompt("Select TIM13 DAC channel");
                choice.Default(SelectTim13DacChannel.Dac1);

                choice.Option(SelectTim13DacChannel.Dac1, "STM32_TIM13_DAC1", "TIM13 DAC channel 1")
                    .Help("Reserve TIM13 to trigger DAC1");

                choice.Option(SelectTim13DacChannel.Dac2, "STM32_TIM13_DAC2", "TIM13 DAC channel 2")
                    .Help("Reserve TIM13 to trigger DAC2");
            });
        }

        if (Symbols.Stm32Tim14Dac.Value)
        {
            SelectedSelectTim14DacChannel = this.Choice<SelectTim14DacChannel>(choice =>
            {
                choice.Prompt("Select TIM14 DAC channel");
                choice.Default(SelectTim14DacChannel.Dac1);

                choice.Option(SelectTim14DacChannel.Dac1, "STM32_TIM14_DAC1", "TIM14 DAC channel 1")
                    .Help("Reserve TIM14 to trigger DAC1");

                choice.Option(SelectTim14DacChannel.Dac2, "STM32_TIM14_DAC2", "TIM14 DAC channel 2")
                    .Help("Reserve TIM14 to trigger DAC2");
            });
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim1.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim1Dac = this.Config<bool>("STM32_TIM1_DAC")
                .Prompt("TIM1 DAC")
                .Help("Reserve timer 1 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM1 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim2.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim2Dac = this.Config<bool>("STM32_TIM2_DAC")
                .Prompt("TIM2 DAC")
                .Help("Reserve timer 2 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM2 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim3.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim3Dac = this.Config<bool>("STM32_TIM3_DAC")
                .Prompt("TIM3 DAC")
                .Help("Reserve timer 3 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM3 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim4.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim4Dac = this.Config<bool>("STM32_TIM4_DAC")
                .Prompt("TIM4 DAC")
                .Help("Reserve timer 4 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM4 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim5.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim5Dac = this.Config<bool>("STM32_TIM5_DAC")
                .Prompt("TIM5 DAC")
                .Help("Reserve timer 5 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM5 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim6.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim6Dac = this.Config<bool>("STM32_TIM6_DAC")
                .Prompt("TIM6 DAC")
                .Help("Reserve timer 6 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM6 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim7.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim7Dac = this.Config<bool>("STM32_TIM7_DAC")
                .Prompt("TIM7 DAC")
                .Help("Reserve timer 7 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM7 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim8.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim8Dac = this.Config<bool>("STM32_TIM8_DAC")
                .Prompt("TIM8 DAC")
                .Help("Reserve timer 8 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM8 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim9.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim9Dac = this.Config<bool>("STM32_TIM9_DAC")
                .Prompt("TIM9 DAC")
                .Help("Reserve timer 9 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM9 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim10.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim10Dac = this.Config<bool>("STM32_TIM10_DAC")
                .Prompt("TIM10 DAC")
                .Help("Reserve timer 10 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM10 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim11.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim11Dac = this.Config<bool>("STM32_TIM11_DAC")
                .Prompt("TIM11 DAC")
                .Help("Reserve timer 11 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM11 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim12.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim12Dac = this.Config<bool>("STM32_TIM12_DAC")
                .Prompt("TIM12 DAC")
                .Help("Reserve timer 12 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM12 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim13.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim13Dac = this.Config<bool>("STM32_TIM13_DAC")
                .Prompt("TIM13 DAC")
                .Help("Reserve timer 13 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM13 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32HaveTimDacTrigger.Value && Symbols.Stm32Tim14.Value && Symbols.Stm32Dac.Value)
        {
            Stm32Tim14Dac = this.Config<bool>("STM32_TIM14_DAC")
                .Prompt("TIM14 DAC")
                .Help("Reserve timer 14 for use by DAC\n\nTimer devices may be used for different purposes.  If STM32_TIM14 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (Symbols.Stm32QencoderFilter.Value)
        {
            SelectedInputChannelSamplingFrequency = this.Choice<InputChannelSamplingFrequency>(choice =>
            {
                choice.Prompt("Input channel sampling frequency");
                choice.Default(InputChannelSamplingFrequency.Fdts4);

                choice.Option(InputChannelSamplingFrequency.Fdts, "STM32_QENCODER_SAMPLE_FDTS", "fDTS");

                choice.Option(InputChannelSamplingFrequency.Ckint, "STM32_QENCODER_SAMPLE_CKINT", "fCK_INT");

                choice.Option(InputChannelSamplingFrequency.Fdts2, "STM32_QENCODER_SAMPLE_FDTS_2", "fDTS/2");

                choice.Option(InputChannelSamplingFrequency.Fdts4, "STM32_QENCODER_SAMPLE_FDTS_4", "fDTS/4");

                choice.Option(InputChannelSamplingFrequency.Fdts8, "STM32_QENCODER_SAMPLE_FDTS_8", "fDTS/8");

                choice.Option(InputChannelSamplingFrequency.Fdts16, "STM32_QENCODER_SAMPLE_FDTS_16", "fDTS/16");

                choice.Option(InputChannelSamplingFrequency.Fdts32, "STM32_QENCODER_SAMPLE_FDTS_32", "fDTS/32");
            });
        }

        if (Symbols.Stm32QencoderFilter.Value)
        {
            SelectedInputChannelEventCount = this.Choice<InputChannelEventCount>(choice =>
            {
                choice.Prompt("Input channel event count");
                choice.Default(InputChannelEventCount.Value6);

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts))
                {
                    choice.Option(InputChannelEventCount.Value1, "STM32_QENCODER_SAMPLE_EVENT_1", "1");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value2, "STM32_QENCODER_SAMPLE_EVENT_2", "2");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value4, "STM32_QENCODER_SAMPLE_EVENT_4", "4");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts16) || SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts32))
                {
                    choice.Option(InputChannelEventCount.Value5, "STM32_QENCODER_SAMPLE_EVENT_5", "5");
                }

                if (!SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts) && !SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value6, "STM32_QENCODER_SAMPLE_EVENT_6", "6");
                }

                if (!SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts))
                {
                    choice.Option(InputChannelEventCount.Value8, "STM32_QENCODER_SAMPLE_EVENT_8", "8");
                }
            });
        }

        SelectedLptim1ClockSource = this.Choice<Lptim1ClockSource>(choice =>
        {
            choice.Prompt("LPTIM1 clock source");
            choice.Default(Lptim1ClockSource.Apb1);

            choice.Option(Lptim1ClockSource.Apb1, "STM32_LPTIM1_CLK_APB1", "Clock LPTIM1 from APB1");

            choice.Option(Lptim1ClockSource.Lse, "STM32_LPTIM1_CLK_LSE", "Clock LPTIM1 from LSE");

            choice.Option(Lptim1ClockSource.Lsi, "STM32_LPTIM1_CLK_LSI", "Clock LPTIM1 from LSI");

            choice.Option(Lptim1ClockSource.Hsi, "STM32_LPTIM1_CLK_HSI", "Clock LPTIM1 from HSI");
        });

        SelectedLptim2ClockSource = this.Choice<Lptim2ClockSource>(choice =>
        {
            choice.Prompt("LPTIM2 clock source");
            choice.Default(Lptim2ClockSource.Apb1);

            choice.Option(Lptim2ClockSource.Apb1, "STM32_LPTIM2_CLK_APB1", "Clock LPTIM2 from APB1");

            choice.Option(Lptim2ClockSource.Lse, "STM32_LPTIM2_CLK_LSE", "Clock LPTIM2 from LSE");

            choice.Option(Lptim2ClockSource.Lsi, "STM32_LPTIM2_CLK_LSI", "Clock LPTIM2 from LSI");

            choice.Option(Lptim2ClockSource.Hsi, "STM32_LPTIM2_CLK_HSI", "Clock LPTIM2 from HSI");
        });

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32CommonH7H5.Value || Symbols.ArchChipStm32wb.Value || Symbols.Stm32CommonL4L5U5.Value)
        {
            Stm32Oneshot = this.Config<bool>("STM32_ONESHOT")
                .Prompt("TIM one-shot wrapper")
                .Default(true, when: static () => Symbols.Stm32CommonL4L5U5.Value && Symbols.SchedTickless.Value)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.ArchChipStm32wb.Value || Symbols.Stm32CommonL4L5U5.Value)
        {
            Stm32Freerun = this.Config<bool>("STM32_FREERUN")
                .Prompt("TIM free-running wrapper")
                .Default(true, when: static () => Symbols.Stm32CommonL4L5U5.Value && Symbols.SchedTickless.Value)
                .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
        }

        if (Stm32Oneshot.Value)
        {
            if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw | Symbols.ArchChipStm32wb.Raw)
            {
                Stm32OneshotMaxtimers = this.Config<int>("STM32_ONESHOT_MAXTIMERS")
                    .Prompt("Maximum number of oneshot timers")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Help("Determines the maximum number of oneshot timers that can be\nsupported.  This setting pre-allocates some minimal support for each\nof the timers and places an upper limit on the number of oneshot\ntimers that you can use.");
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value)
        {
            Stm32PwmLlOps = this.Config<bool>("STM32_PWM_LL_OPS")
                .Prompt("PWM low-level operations")
                .Help("Enable low-level PWM ops.");
        }

        if (Symbols.Stm32Tim1.Value)
        {
            if (Symbols.Stm32HaveTimPwm.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim1Pwm = this.Config<bool>("STM32_TIM1_PWM")
                        .Prompt("TIM1 PWM")
                        .Help("Reserve timer 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim1Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            Stm32Tim1Mode = this.Config<int>("STM32_TIM1_MODE")
                .Prompt("TIM1 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim1Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim1Lock = this.Config<int>("STM32_TIM1_LOCK")
                    .Prompt("TIM1 Lock Level Configuration")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Timer 1 lock level configuration");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim1Tdts = this.Config<int>("STM32_TIM1_TDTS")
                    .Prompt("TIM1 t_DTS Division")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("Timer 1 dead-time and sampling clock (t_DTS) division");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim1Deadtime = this.Config<int>("STM32_TIM1_DEADTIME")
                    .Prompt("TIM1 Initial Dead-time")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("Timer 1 initial dead-time");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim1Channel1 = this.Config<bool>("STM32_TIM1_CHANNEL1")
                .Prompt("TIM1 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel1.Value)
        {
            Stm32Tim1Ch1mode = this.Config<int>("STM32_TIM1_CH1MODE")
                .Prompt("TIM1 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim1Ch1out = this.Config<bool>("STM32_TIM1_CH1OUT")
                    .Prompt("TIM1 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim1Ch1out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim1Ch1nout = this.Config<bool>("STM32_TIM1_CH1NOUT")
                        .Prompt("TIM1 Channel 1 Complementary Output")
                        .Help("Enables channel 1 Complementary Output.");
                }
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim1Channel2 = this.Config<bool>("STM32_TIM1_CHANNEL2")
                .Prompt("TIM1 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel2.Value)
        {
            Stm32Tim1Ch2mode = this.Config<int>("STM32_TIM1_CH2MODE")
                .Prompt("TIM1 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim1Ch2out = this.Config<bool>("STM32_TIM1_CH2OUT")
                    .Prompt("TIM1 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim1Ch2out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim1Ch2nout = this.Config<bool>("STM32_TIM1_CH2NOUT")
                        .Prompt("TIM1 Channel 2 Complementary Output")
                        .Help("Enables channel 2 Complementary Output.");
                }
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim1Channel3 = this.Config<bool>("STM32_TIM1_CHANNEL3")
                .Prompt("TIM1 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel3.Value)
        {
            Stm32Tim1Ch3mode = this.Config<int>("STM32_TIM1_CH3MODE")
                .Prompt("TIM1 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim1Ch3out = this.Config<bool>("STM32_TIM1_CH3OUT")
                    .Prompt("TIM1 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim1Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim1Ch3out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim1Ch3nout = this.Config<bool>("STM32_TIM1_CH3NOUT")
                        .Prompt("TIM1 Channel 3 Complementary Output")
                        .Help("Enables channel 3 Complementary Output.");
                }
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim1Channel4 = this.Config<bool>("STM32_TIM1_CHANNEL4")
                    .Prompt("TIM1 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim1Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim1Channel5.Value)
            {
                Stm32Tim1Ch4mode = this.Config<int>("STM32_TIM1_CH4MODE")
                    .Prompt("TIM1 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim1Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim1Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim1Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim1Channel5.Value)
                {
                    Stm32Tim1Ch4out = this.Config<bool>("STM32_TIM1_CH4OUT")
                        .Prompt("TIM1 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.Stm32CommonL5U5.Value)
            {
                Stm32Tim1Channel5 = this.Config<bool>("STM32_TIM1_CHANNEL5")
                    .Prompt("TIM1 Channel 5 (internal)")
                    .Help("Enables channel 5 (not available externally)");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel5.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim1Ch5mode = this.Config<int>("STM32_TIM1_CH5MODE")
                    .Prompt("TIM1 Channel 5 Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel5.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim1Ch5out = this.Config<bool>("STM32_TIM1_CH5OUT")
                    .Prompt("TIM1 Channel 5 Output")
                    .Help("Enables channel 5 output.");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonF7H7H5.Value)
            {
                Stm32Tim1Channel6 = this.Config<bool>("STM32_TIM1_CHANNEL6")
                    .Prompt("TIM1 Channel 6 (internal)")
                    .Help("Enables channel 6 (not available externally)");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel6.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim1Ch6mode = this.Config<int>("STM32_TIM1_CH6MODE")
                    .Prompt("TIM1 Channel 6 Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim1Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim1Channel6.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim1Ch6out = this.Config<bool>("STM32_TIM1_CH6OUT")
                    .Prompt("TIM1 Channel 6 Output")
                    .Help("Enables channel 6 output.");
            }
        }

        if ((RuleValue)(Stm32Tim1Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim1Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim1Channel = this.Config<int>("STM32_TIM1_CHANNEL")
                .Prompt("TIM1 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("6"), when: static () => Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim1Cap.Raw)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => !Symbols.ArchChipStm32h7.Raw | (RuleValue)(!Symbols.Stm32Tim1Cap.Value))
                .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim1Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim1Chmode = this.Config<int>("STM32_TIM1_CHMODE")
                .Prompt("TIM1 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim2.Value)
        {
            if (Symbols.Stm32HaveTimPwm.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim2Pwm = this.Config<bool>("STM32_TIM2_PWM")
                        .Prompt("TIM2 PWM")
                        .Help("Reserve timer 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim2Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim2Pwm.Value)
        {
            Stm32Tim2Mode = this.Config<int>("STM32_TIM2_MODE")
                .Prompt("TIM2 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim2Channel1 = this.Config<bool>("STM32_TIM2_CHANNEL1")
                .Prompt("TIM2 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel1.Value)
        {
            Stm32Tim2Ch1mode = this.Config<int>("STM32_TIM2_CH1MODE")
                .Prompt("TIM2 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim2Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim2Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim2Ch1out = this.Config<bool>("STM32_TIM2_CH1OUT")
                    .Prompt("TIM2 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim2Channel2 = this.Config<bool>("STM32_TIM2_CHANNEL2")
                .Prompt("TIM2 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel2.Value)
        {
            Stm32Tim2Ch2mode = this.Config<int>("STM32_TIM2_CH2MODE")
                .Prompt("TIM2 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim2Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim2Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim2Ch2out = this.Config<bool>("STM32_TIM2_CH2OUT")
                    .Prompt("TIM2 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim2Channel3 = this.Config<bool>("STM32_TIM2_CHANNEL3")
                .Prompt("TIM2 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel3.Value)
        {
            Stm32Tim2Ch3mode = this.Config<int>("STM32_TIM2_CH3MODE")
                .Prompt("TIM2 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim2Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim2Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim2Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim2Ch3out = this.Config<bool>("STM32_TIM2_CH3OUT")
                    .Prompt("TIM2 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim2Channel4 = this.Config<bool>("STM32_TIM2_CHANNEL4")
                    .Prompt("TIM2 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim2Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim2Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim2Channel5.Value)
            {
                Stm32Tim2Ch4mode = this.Config<int>("STM32_TIM2_CH4MODE")
                    .Prompt("TIM2 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim2Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim2Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim2Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim2Channel5.Value)
                {
                    Stm32Tim2Ch4out = this.Config<bool>("STM32_TIM2_CH4OUT")
                        .Prompt("TIM2 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if ((RuleValue)(Stm32Tim2Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim2Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim2Channel = this.Config<int>("STM32_TIM2_CHANNEL")
                .Prompt("TIM2 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM2 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim2Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim2Chmode = this.Config<int>("STM32_TIM2_CHMODE")
                .Prompt("TIM2 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim3.Value)
        {
            if (Symbols.Stm32HaveTimPwm.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim3Pwm = this.Config<bool>("STM32_TIM3_PWM")
                        .Prompt("TIM3 PWM")
                        .Help("Reserve timer 3 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM3\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim3Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim3Pwm.Value)
        {
            Stm32Tim3Mode = this.Config<int>("STM32_TIM3_MODE")
                .Prompt("TIM3 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim3Channel1 = this.Config<bool>("STM32_TIM3_CHANNEL1")
                .Prompt("TIM3 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel1.Value)
        {
            Stm32Tim3Ch1mode = this.Config<int>("STM32_TIM3_CH1MODE")
                .Prompt("TIM3 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim3Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim3Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim3Ch1out = this.Config<bool>("STM32_TIM3_CH1OUT")
                    .Prompt("TIM3 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim3Channel2 = this.Config<bool>("STM32_TIM3_CHANNEL2")
                .Prompt("TIM3 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel2.Value)
        {
            Stm32Tim3Ch2mode = this.Config<int>("STM32_TIM3_CH2MODE")
                .Prompt("TIM3 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim3Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim3Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim3Ch2out = this.Config<bool>("STM32_TIM3_CH2OUT")
                    .Prompt("TIM3 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim3Channel3 = this.Config<bool>("STM32_TIM3_CHANNEL3")
                .Prompt("TIM3 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel3.Value)
        {
            Stm32Tim3Ch3mode = this.Config<int>("STM32_TIM3_CH3MODE")
                .Prompt("TIM3 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim3Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim3Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim3Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim3Ch3out = this.Config<bool>("STM32_TIM3_CH3OUT")
                    .Prompt("TIM3 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim3Channel4 = this.Config<bool>("STM32_TIM3_CHANNEL4")
                    .Prompt("TIM3 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim3Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim3Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim3Channel5.Value)
            {
                Stm32Tim3Ch4mode = this.Config<int>("STM32_TIM3_CH4MODE")
                    .Prompt("TIM3 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim3Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim3Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim3Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim3Channel5.Value)
                {
                    Stm32Tim3Ch4out = this.Config<bool>("STM32_TIM3_CH4OUT")
                        .Prompt("TIM3 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if ((RuleValue)(Stm32Tim3Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim3Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim3Channel = this.Config<int>("STM32_TIM3_CHANNEL")
                .Prompt("TIM3 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM3 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim3Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim3Chmode = this.Config<int>("STM32_TIM3_CHMODE")
                .Prompt("TIM3 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim4.Value)
        {
            if (Symbols.Stm32HaveTimPwmNoF0.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim4Pwm = this.Config<bool>("STM32_TIM4_PWM")
                        .Prompt("TIM4 PWM")
                        .Help("Reserve timer 4 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM4\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim4Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim4Pwm.Value)
        {
            Stm32Tim4Mode = this.Config<int>("STM32_TIM4_MODE")
                .Prompt("TIM4 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim4Channel1 = this.Config<bool>("STM32_TIM4_CHANNEL1")
                .Prompt("TIM4 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel1.Value)
        {
            Stm32Tim4Ch1mode = this.Config<int>("STM32_TIM4_CH1MODE")
                .Prompt("TIM4 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim4Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim4Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim4Ch1out = this.Config<bool>("STM32_TIM4_CH1OUT")
                    .Prompt("TIM4 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim4Channel2 = this.Config<bool>("STM32_TIM4_CHANNEL2")
                .Prompt("TIM4 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel2.Value)
        {
            Stm32Tim4Ch2mode = this.Config<int>("STM32_TIM4_CH2MODE")
                .Prompt("TIM4 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim4Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim4Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim4Ch2out = this.Config<bool>("STM32_TIM4_CH2OUT")
                    .Prompt("TIM4 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim4Channel3 = this.Config<bool>("STM32_TIM4_CHANNEL3")
                .Prompt("TIM4 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel3.Value)
        {
            Stm32Tim4Ch3mode = this.Config<int>("STM32_TIM4_CH3MODE")
                .Prompt("TIM4 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim4Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim4Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim4Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim4Ch3out = this.Config<bool>("STM32_TIM4_CH3OUT")
                    .Prompt("TIM4 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim4Channel4 = this.Config<bool>("STM32_TIM4_CHANNEL4")
                    .Prompt("TIM4 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim4Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim4Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim4Channel5.Value)
            {
                Stm32Tim4Ch4mode = this.Config<int>("STM32_TIM4_CH4MODE")
                    .Prompt("TIM4 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim4Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim4Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim4Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim4Channel5.Value)
                {
                    Stm32Tim4Ch4out = this.Config<bool>("STM32_TIM4_CH4OUT")
                        .Prompt("TIM4 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if ((RuleValue)(Stm32Tim4Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim4Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim4Channel = this.Config<int>("STM32_TIM4_CHANNEL")
                .Prompt("TIM4 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM4 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim4Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim4Chmode = this.Config<int>("STM32_TIM4_CHMODE")
                .Prompt("TIM4 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim5.Value)
        {
            if (Symbols.Stm32HaveTimPwmNoF0.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim5Pwm = this.Config<bool>("STM32_TIM5_PWM")
                        .Prompt("TIM5 PWM")
                        .Help("Reserve timer 5 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM5\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim5Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim5Pwm.Value)
        {
            Stm32Tim5Mode = this.Config<int>("STM32_TIM5_MODE")
                .Prompt("TIM5 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim5Channel1 = this.Config<bool>("STM32_TIM5_CHANNEL1")
                .Prompt("TIM5 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel1.Value)
        {
            Stm32Tim5Ch1mode = this.Config<int>("STM32_TIM5_CH1MODE")
                .Prompt("TIM5 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim5Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim5Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim5Ch1out = this.Config<bool>("STM32_TIM5_CH1OUT")
                    .Prompt("TIM5 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim5Channel2 = this.Config<bool>("STM32_TIM5_CHANNEL2")
                .Prompt("TIM5 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel2.Value)
        {
            Stm32Tim5Ch2mode = this.Config<int>("STM32_TIM5_CH2MODE")
                .Prompt("TIM5 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim5Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim5Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim5Ch2out = this.Config<bool>("STM32_TIM5_CH2OUT")
                    .Prompt("TIM5 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim5Channel3 = this.Config<bool>("STM32_TIM5_CHANNEL3")
                .Prompt("TIM5 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel3.Value)
        {
            Stm32Tim5Ch3mode = this.Config<int>("STM32_TIM5_CH3MODE")
                .Prompt("TIM5 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim5Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim5Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim5Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim5Ch3out = this.Config<bool>("STM32_TIM5_CH3OUT")
                    .Prompt("TIM5 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim5Channel4 = this.Config<bool>("STM32_TIM5_CHANNEL4")
                    .Prompt("TIM5 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim5Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim5Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim5Channel5.Value)
            {
                Stm32Tim5Ch4mode = this.Config<int>("STM32_TIM5_CH4MODE")
                    .Prompt("TIM5 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim5Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim5Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim5Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim5Channel5.Value)
                {
                    Stm32Tim5Ch4out = this.Config<bool>("STM32_TIM5_CH4OUT")
                        .Prompt("TIM5 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if ((RuleValue)(Stm32Tim5Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim5Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim5Channel = this.Config<int>("STM32_TIM5_CHANNEL")
                .Prompt("TIM5 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM5 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim5Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim5Chmode = this.Config<int>("STM32_TIM5_CHMODE")
                .Prompt("TIM5 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim8.Value)
        {
            if (Symbols.Stm32HaveTimPwmNoF0.Value)
            {
                if (!Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32Tim.Value)
                {
                    Stm32Tim8Pwm = this.Config<bool>("STM32_TIM8_PWM")
                        .Prompt("TIM8 PWM")
                        .Help("Reserve timer 8 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM8\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                    if (Symbols.Stm32Tim8Pwm.Value)
                    {
                        if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                        {
                            Symbols.Stm32Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.Pwm.Value = true;
                        }
                        if (Symbols.ArchChipStm32l5.Value)
                        {
                            Symbols.ArchHavePwmPulsecount.Raw = "y";
                        }
                    }
                }
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            Stm32Tim8Mode = this.Config<int>("STM32_TIM8_MODE")
                .Prompt("TIM8 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");
        }

        if (Stm32Tim8Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim8Lock = this.Config<int>("STM32_TIM8_LOCK")
                    .Prompt("TIM8 Lock Level Configuration")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Timer 8 lock level configuration");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim8Deadtime = this.Config<int>("STM32_TIM8_DEADTIME")
                    .Prompt("TIM8 Initial Dead-time")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("Timer 8 initial dead-time");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim8Tdts = this.Config<int>("STM32_TIM8_TDTS")
                    .Prompt("TIM8 t_DTS Division")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("Timer 8 dead-time and sampling clock (t_DTS) division");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim8Channel1 = this.Config<bool>("STM32_TIM8_CHANNEL1")
                .Prompt("TIM8 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel1.Value)
        {
            Stm32Tim8Ch1mode = this.Config<int>("STM32_TIM8_CH1MODE")
                .Prompt("TIM8 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim8Ch1out = this.Config<bool>("STM32_TIM8_CH1OUT")
                    .Prompt("TIM8 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim8Ch1out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim8Ch1nout = this.Config<bool>("STM32_TIM8_CH1NOUT")
                        .Prompt("TIM8 Channel 1 Complementary Output")
                        .Help("Enables channel 1 Complementary Output.");
                }
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim8Channel2 = this.Config<bool>("STM32_TIM8_CHANNEL2")
                .Prompt("TIM8 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel2.Value)
        {
            Stm32Tim8Ch2mode = this.Config<int>("STM32_TIM8_CH2MODE")
                .Prompt("TIM8 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim8Ch2out = this.Config<bool>("STM32_TIM8_CH2OUT")
                    .Prompt("TIM8 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim8Ch2out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim8Ch2nout = this.Config<bool>("STM32_TIM8_CH2NOUT")
                        .Prompt("TIM8 Channel 2 Complementary Output")
                        .Help("Enables channel 2 Complementary Output.");
                }
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim8Channel3 = this.Config<bool>("STM32_TIM8_CHANNEL3")
                .Prompt("TIM8 Channel 3")
                .Help("Enables channel 3.");
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel3.Value)
        {
            Stm32Tim8Ch3mode = this.Config<int>("STM32_TIM8_CH3MODE")
                .Prompt("TIM8 Channel 3 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim8Ch3out = this.Config<bool>("STM32_TIM8_CH3OUT")
                    .Prompt("TIM8 Channel 3 Output")
                    .Help("Enables channel 3 output.");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel3.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim8Channel.Raw == RuleValue.From("3") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim8Ch3out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim8Ch3nout = this.Config<bool>("STM32_TIM8_CH3NOUT")
                        .Prompt("TIM8 Channel 3 Complementary Output")
                        .Help("Enables channel 3 Complementary Output.");
                }
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveTimPwmAdvanced.Value)
            {
                Stm32Tim8Channel4 = this.Config<bool>("STM32_TIM8_CHANNEL4")
                    .Prompt("TIM8 Channel 4")
                    .Help("Enables channel 4.");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Stm32Tim8Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim8Channel5.Value)
            {
                Stm32Tim8Ch4mode = this.Config<int>("STM32_TIM8_CH4MODE")
                    .Prompt("TIM8 Channel 4 Mode")
                    .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim8Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Raw | Symbols.Stm32Tim8Channel.Raw == RuleValue.From("4") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (!Symbols.Stm32PwmMultichan.Value || Stm32Tim8Channel4.Value || Symbols.Stm32CommonL5U5.Value && Symbols.Stm32Tim8Channel5.Value)
                {
                    Stm32Tim8Ch4out = this.Config<bool>("STM32_TIM8_CH4OUT")
                        .Prompt("TIM8 Channel 4 Output")
                        .Help("Enables channel 4 output.");
                }
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.Stm32CommonL5U5.Value)
            {
                Stm32Tim8Channel5 = this.Config<bool>("STM32_TIM8_CHANNEL5")
                    .Prompt("TIM8 Channel 5 (internal)")
                    .Help("Enables channel 5 (not available externally)");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel5.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim8Ch5mode = this.Config<int>("STM32_TIM8_CH5MODE")
                    .Prompt("TIM8 Channel 5 Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel5.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim8Ch5out = this.Config<bool>("STM32_TIM8_CH5OUT")
                    .Prompt("TIM8 Channel 5 Output")
                    .Help("Enables channel 5 output.");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonF7H7H5.Value)
            {
                Stm32Tim8Channel6 = this.Config<bool>("STM32_TIM8_CHANNEL6")
                    .Prompt("TIM8 Channel 6 (internal)")
                    .Help("Enables channel 6 (not available externally)");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel6.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim8Ch6mode = this.Config<int>("STM32_TIM8_CH6MODE")
                    .Prompt("TIM8 Channel 6 Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                    .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
            }
        }

        if (Stm32Tim8Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim8Channel6.Value)
        {
            if (Symbols.Stm32HaveTimPwmInternal.Value)
            {
                Stm32Tim8Ch6out = this.Config<bool>("STM32_TIM8_CH6OUT")
                    .Prompt("TIM8 Channel 6 Output")
                    .Help("Enables channel 6 output.");
            }
        }

        if ((RuleValue)(Stm32Tim8Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim8Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim8Channel = this.Config<int>("STM32_TIM8_CHANNEL")
                .Prompt("TIM8 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("6"), when: static () => Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim8Cap.Raw)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => !Symbols.ArchChipStm32h7.Raw | (RuleValue)(!Symbols.Stm32Tim8Cap.Value))
                .Help("If TIM8 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Stm32Tim8Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim8Chmode = this.Config<int>("STM32_TIM8_CHMODE")
                .Prompt("TIM8 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveTimPwmChmodeExtended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim9.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim9.Value)
        {
            Stm32Tim9Pwm = this.Config<bool>("STM32_TIM9_PWM")
                .Prompt("TIM9 PWM")
                .Help("Reserve timer 9 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM9\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim9Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim9Channel1 = this.Config<bool>("STM32_TIM9_CHANNEL1")
                .Prompt("TIM9 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim9Channel1.Value)
        {
            Stm32Tim9Ch1mode = this.Config<int>("STM32_TIM9_CH1MODE")
                .Prompt("TIM9 Channel 1 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim9Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim9Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim9Channel.Raw == RuleValue.From("1"))
            {
                Stm32Tim9Ch1out = this.Config<bool>("STM32_TIM9_CH1OUT")
                    .Prompt("TIM9 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim9Channel2 = this.Config<bool>("STM32_TIM9_CHANNEL2")
                .Prompt("TIM9 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim9Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim9Channel2.Value)
        {
            Stm32Tim9Ch2mode = this.Config<int>("STM32_TIM9_CH2MODE")
                .Prompt("TIM9 Channel 2 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim9Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim9Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim9Channel.Raw == RuleValue.From("2"))
            {
                Stm32Tim9Ch2out = this.Config<bool>("STM32_TIM9_CH2OUT")
                    .Prompt("TIM9 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if (Stm32Tim9Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim9Cap.Value)
        {
            Stm32Tim9Channel = this.Config<int>("STM32_TIM9_CHANNEL")
                .Prompt("TIM9 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim9Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim9Cap.Value)
                .Help("If TIM9 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim9Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim9Chmode = this.Config<int>("STM32_TIM9_CHMODE")
                .Prompt("TIM9 Channel Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim10.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim10.Value)
        {
            Stm32Tim10Pwm = this.Config<bool>("STM32_TIM10_PWM")
                .Prompt("TIM10 PWM")
                .Help("Reserve timer 10 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM10\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim10Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim10Pwm.Value && Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim10Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim10Channel1 = this.Config<bool>("STM32_TIM10_CHANNEL1")
                .Prompt("TIM10 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim10Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim10Channel1.Value)
        {
            Stm32Tim10Ch1mode = this.Config<int>("STM32_TIM10_CH1MODE")
                .Prompt("TIM10 Channel 1 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim10Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim10Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim10Channel.Raw == RuleValue.From("1"))
            {
                Stm32Tim10Ch1out = this.Config<bool>("STM32_TIM10_CH1OUT")
                    .Prompt("TIM10 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim10Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim10Cap.Value)
        {
            Stm32Tim10Channel = this.Config<int>("STM32_TIM10_CHANNEL")
                .Prompt("TIM10 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim10Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim10Cap.Value)
                .Help("If TIM10 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim10Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim10Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim10Chmode = this.Config<int>("STM32_TIM10_CHMODE")
                .Prompt("TIM10 Channel Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim11.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim11.Value)
        {
            Stm32Tim11Pwm = this.Config<bool>("STM32_TIM11_PWM")
                .Prompt("TIM11 PWM")
                .Help("Reserve timer 11 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM11\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim11Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim11Pwm.Value && Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim11Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim11Channel1 = this.Config<bool>("STM32_TIM11_CHANNEL1")
                .Prompt("TIM11 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim11Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim11Channel1.Value)
        {
            Stm32Tim11Ch1mode = this.Config<int>("STM32_TIM11_CH1MODE")
                .Prompt("TIM11 Channel 1 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim11Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim11Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim11Channel.Raw == RuleValue.From("1"))
            {
                Stm32Tim11Ch1out = this.Config<bool>("STM32_TIM11_CH1OUT")
                    .Prompt("TIM11 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim11Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim11Cap.Value)
        {
            Stm32Tim11Channel = this.Config<int>("STM32_TIM11_CHANNEL")
                .Prompt("TIM11 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim11Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim11Cap.Value)
                .Help("If TIM11 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim11Pwm.Value && !Symbols.Stm32PwmMultichan.Value || Symbols.ArchChipStm32f7.Value && Stm32Tim11Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim11Chmode = this.Config<int>("STM32_TIM11_CHMODE")
                .Prompt("TIM11 Channel Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim12.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim12.Value)
        {
            Stm32Tim12Pwm = this.Config<bool>("STM32_TIM12_PWM")
                .Prompt("TIM12 PWM")
                .Help("Reserve timer 12 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM12\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim12Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Stm32Tim12Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim12Channel1 = this.Config<bool>("STM32_TIM12_CHANNEL1")
                .Prompt("TIM12 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim12Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim12Channel1.Value)
        {
            Stm32Tim12Ch1mode = this.Config<int>("STM32_TIM12_CH1MODE")
                .Prompt("TIM12 Channel 1 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim12Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim12Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim12Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmInternal.Raw)
            {
                Stm32Tim12Ch1out = this.Config<bool>("STM32_TIM12_CH1OUT")
                    .Prompt("TIM12 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim12Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim12Channel2 = this.Config<bool>("STM32_TIM12_CHANNEL2")
                .Prompt("TIM12 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim12Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim12Channel2.Value)
        {
            Stm32Tim12Ch2mode = this.Config<int>("STM32_TIM12_CH2MODE")
                .Prompt("TIM12 Channel 2 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim12Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim12Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim12Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmInternal.Raw)
            {
                Stm32Tim12Ch2out = this.Config<bool>("STM32_TIM12_CH2OUT")
                    .Prompt("TIM12 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if ((RuleValue)(Stm32Tim12Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim12Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim12Channel = this.Config<int>("STM32_TIM12_CHANNEL")
                .Prompt("TIM12 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim12Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim12Cap.Value)
                .Help("If TIM12 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");
        }

        if (Stm32Tim12Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim12Chmode = this.Config<int>("STM32_TIM12_CHMODE")
                .Prompt("TIM12 Channel Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim13.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim13.Value)
        {
            Stm32Tim13Pwm = this.Config<bool>("STM32_TIM13_PWM")
                .Prompt("TIM13 PWM")
                .Help("Reserve timer 13 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM13\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim13Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Stm32Tim13Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim13Channel1 = this.Config<bool>("STM32_TIM13_CHANNEL1")
                .Prompt("TIM13 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim13Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim13Channel1.Value)
        {
            Stm32Tim13Ch1mode = this.Config<int>("STM32_TIM13_CH1MODE")
                .Prompt("TIM13 Channel 1 Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim13Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim13Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim13Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmInternal.Raw)
            {
                Stm32Tim13Ch1out = this.Config<bool>("STM32_TIM13_CH1OUT")
                    .Prompt("TIM13 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if ((RuleValue)(Stm32Tim13Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim13Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim13Channel = this.Config<int>("STM32_TIM13_CHANNEL")
                .Prompt("TIM13 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim13Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim13Cap.Value)
                .Help("If TIM13 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Stm32Tim13Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim13Chmode = this.Config<int>("STM32_TIM13_CHMODE")
                .Prompt("TIM13 Channel Mode")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim14.Value || (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7H5.Value) && Symbols.Stm32Tim14.Value)
        {
            Stm32Tim14Pwm = this.Config<bool>("STM32_TIM14_PWM")
                .Prompt("TIM14 PWM")
                .Help("Reserve timer 14 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM14\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Tim14Pwm.Value)
            {
                if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                {
                    Symbols.Stm32Pwm.Value = true;
                }
            }
        }

        if (Stm32Tim14Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim14Channel1 = this.Config<bool>("STM32_TIM14_CHANNEL1")
                .Prompt("TIM14 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim14Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim14Channel1.Value)
        {
            Stm32Tim14Ch1mode = this.Config<int>("STM32_TIM14_CH1MODE")
                .Prompt("TIM14 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveIpTimers.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveIpTimers.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim14Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim14Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim14Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmInternal.Raw)
            {
                Stm32Tim14Ch1out = this.Config<bool>("STM32_TIM14_CH1OUT")
                    .Prompt("TIM14 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if ((RuleValue)(Stm32Tim14Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.Stm32Tim14Cap.Raw & ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value) | Symbols.ArchChipStm32h7.Raw))
        {
            Stm32Tim14Channel = this.Config<int>("STM32_TIM14_CHANNEL")
                .Prompt("TIM14 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim14Cap.Value)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: static () => !Symbols.Stm32HaveIpTimers.Value || !Symbols.Stm32Tim14Cap.Value)
                .Help("If TIM14 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Stm32Tim14Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim14Chmode = this.Config<int>("STM32_TIM14_CHMODE")
                .Prompt("TIM14 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveIpTimers.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveIpTimers.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim15.Value)
        {
            if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32HaveIpTimers.Value) | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw | Symbols.Stm32CommonL5U5.Raw)
            {
                Stm32Tim15Pwm = this.Config<bool>("STM32_TIM15_PWM")
                    .Prompt("TIM15 PWM")
                    .Help("Reserve timer 15 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM15\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                if (Symbols.Stm32Tim15Pwm.Value)
                {
                    if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                    {
                        Symbols.Stm32Pwm.Value = true;
                    }
                    if (Symbols.ArchChipStm32l5.Value)
                    {
                        Symbols.Pwm.Value = true;
                    }
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Pwm.Value))
        {
            Stm32Tim15Lock = this.Config<int>("STM32_TIM15_LOCK")
                .Prompt("TIM15 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 15 lock level configuration");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Pwm.Value))
        {
            Stm32Tim15Tdts = this.Config<int>("STM32_TIM15_TDTS")
                .Prompt("TIM15 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 15 dead-time and sampling clock (t_DTS) division");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Pwm.Value))
        {
            Stm32Tim15Deadtime = this.Config<int>("STM32_TIM15_DEADTIME")
                .Prompt("TIM15 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 15 initial dead-time");
        }

        if (Stm32Tim15Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim15Channel1 = this.Config<bool>("STM32_TIM15_CHANNEL1")
                .Prompt("TIM15 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim15Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim15Channel1.Value)
        {
            Stm32Tim15Ch1mode = this.Config<int>("STM32_TIM15_CH1MODE")
                .Prompt("TIM15 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.ArchChipStm32l4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim15Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim15Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim15Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim15Ch1out = this.Config<bool>("STM32_TIM15_CH1OUT")
                    .Prompt("TIM15 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if (Stm32Tim15Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim15Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim15Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                if (Symbols.Stm32HaveTimPwmInternal.Value || Stm32Tim15Ch1out.Value || !Symbols.Stm32PwmMultichan.Value)
                {
                    Stm32Tim15Ch1nout = this.Config<bool>("STM32_TIM15_CH1NOUT")
                        .Prompt("TIM15 Channel 1 Complementary Output")
                        .Help("Enables channel 1 Complementary Output.");
                }
            }
        }

        if (Stm32Tim15Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim15Channel2 = this.Config<bool>("STM32_TIM15_CHANNEL2")
                .Prompt("TIM15 Channel 2")
                .Help("Enables channel 2.");
        }

        if (Stm32Tim15Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim15Channel2.Value)
        {
            Stm32Tim15Ch2mode = this.Config<int>("STM32_TIM15_CH2MODE")
                .Prompt("TIM15 Channel 2 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.ArchChipStm32l4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value || Symbols.Stm32CommonH7H5.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim15Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim15Channel2.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim15Channel.Raw == RuleValue.From("2") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim15Ch2out = this.Config<bool>("STM32_TIM15_CH2OUT")
                    .Prompt("TIM15 Channel 2 Output")
                    .Help("Enables channel 2 output.");
            }
        }

        if ((RuleValue)(Stm32Tim15Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim15Cap.Raw)
        {
            Stm32Tim15Channel = this.Config<int>("STM32_TIM15_CHANNEL")
                .Prompt("TIM15 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("If TIM15 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");
        }

        if ((RuleValue)(Stm32Tim15Pwm.Value && !Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim15Channel.Raw == RuleValue.From("2"))
        {
            if (Symbols.Stm32HaveTimPwmSinglechan.Value)
            {
                Stm32Tim15Ch2nout = this.Config<bool>("STM32_TIM15_CH2NOUT")
                    .Prompt("TIM15 Channel 2 Complementary Output")
                    .Help("Enables channel 2 Complementary Output.");
            }
        }

        if (Stm32Tim15Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim15Chmode = this.Config<int>("STM32_TIM15_CHMODE")
                .Prompt("TIM15 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => (RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32HaveIpTimersM3m4V2.Value) | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeLegacy.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim16.Value)
        {
            if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32HaveIpTimers.Value) | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw | Symbols.Stm32CommonL5U5.Raw)
            {
                Stm32Tim16Pwm = this.Config<bool>("STM32_TIM16_PWM")
                    .Prompt("TIM16 PWM")
                    .Help("Reserve timer 16 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM16\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                if (Symbols.Stm32Tim16Pwm.Value)
                {
                    if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                    {
                        Symbols.Stm32Pwm.Value = true;
                    }
                    if (Symbols.ArchChipStm32l5.Value)
                    {
                        Symbols.Pwm.Value = true;
                    }
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim16Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim16Pwm.Value))
        {
            Stm32Tim16Lock = this.Config<int>("STM32_TIM16_LOCK")
                .Prompt("TIM16 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 16 lock level configuration");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim16Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim16Pwm.Value))
        {
            Stm32Tim16Tdts = this.Config<int>("STM32_TIM16_TDTS")
                .Prompt("TIM16 t_DTS division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 16 dead-time and sampling clock (t_DTS) division");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim16Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim16Pwm.Value))
        {
            Stm32Tim16Deadtime = this.Config<int>("STM32_TIM16_DEADTIME")
                .Prompt("TIM16 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 16 initial dead-time");
        }

        if (Stm32Tim16Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim16Channel1 = this.Config<bool>("STM32_TIM16_CHANNEL1")
                .Prompt("TIM16 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim16Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim16Channel1.Value)
        {
            Stm32Tim16Ch1mode = this.Config<int>("STM32_TIM16_CH1MODE")
                .Prompt("TIM16 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeTim1617Extended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim16Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim16Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim16Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim16Ch1out = this.Config<bool>("STM32_TIM16_CH1OUT")
                    .Prompt("TIM16 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if ((RuleValue)(Stm32Tim16Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim16Cap.Raw)
        {
            Stm32Tim16Channel = this.Config<int>("STM32_TIM16_CHANNEL")
                .Prompt("TIM16 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("If TIM16 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Stm32Tim16Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim16Chmode = this.Config<int>("STM32_TIM16_CHMODE")
                .Prompt("TIM16 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeTim1617Extended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32Tim17.Value)
        {
            if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32HaveIpTimers.Value) | Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw | Symbols.Stm32CommonL5U5.Raw)
            {
                Stm32Tim17Pwm = this.Config<bool>("STM32_TIM17_PWM")
                    .Prompt("TIM17 PWM")
                    .Help("Reserve timer 17 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_TIM17\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
                if (Symbols.Stm32Tim17Pwm.Value)
                {
                    if (Symbols.Stm32HaveTimPwmStm32pwm.Value)
                    {
                        Symbols.Stm32Pwm.Value = true;
                    }
                    if (Symbols.ArchChipStm32l5.Value)
                    {
                        Symbols.Pwm.Value = true;
                    }
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim17Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim17Pwm.Value))
        {
            Stm32Tim17Lock = this.Config<int>("STM32_TIM17_LOCK")
                .Prompt("TIM17 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 17 lock level configuration");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim17Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim17Pwm.Value))
        {
            Stm32Tim17Tdts = this.Config<int>("STM32_TIM17_TDTS")
                .Prompt("TIM17 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 17 dead-time and sampling clock (t_DTS) division");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim17Pwm.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim17Pwm.Value))
        {
            Stm32Tim17Deadtime = this.Config<int>("STM32_TIM17_DEADTIME")
                .Prompt("TIM17 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 17 initial dead-time");
        }

        if (Stm32Tim17Pwm.Value && Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim17Channel1 = this.Config<bool>("STM32_TIM17_CHANNEL1")
                .Prompt("TIM17 Channel 1")
                .Help("Enables channel 1.");
        }

        if (Stm32Tim17Pwm.Value && Symbols.Stm32PwmMultichan.Value && Stm32Tim17Channel1.Value)
        {
            Stm32Tim17Ch1mode = this.Config<int>("STM32_TIM17_CH1MODE")
                .Prompt("TIM17 Channel 1 Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeTim1617Extended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Stm32Tim17Pwm.Value)
        {
            if ((RuleValue)(Symbols.Stm32PwmMultichan.Value && Stm32Tim17Channel1.Value) | (RuleValue)(!Symbols.Stm32PwmMultichan.Value) & Symbols.Stm32Tim17Channel.Raw == RuleValue.From("1") & Symbols.Stm32HaveTimPwmSinglechan.Raw)
            {
                Stm32Tim17Ch1out = this.Config<bool>("STM32_TIM17_CH1OUT")
                    .Prompt("TIM17 Channel 1 Output")
                    .Help("Enables channel 1 output.");
            }
        }

        if ((RuleValue)(Stm32Tim17Pwm.Value && !Symbols.Stm32PwmMultichan.Value) | Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim17Cap.Raw)
        {
            Stm32Tim17Channel = this.Config<int>("STM32_TIM17_CHANNEL")
                .Prompt("TIM17 PWM Output Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                .Help("If TIM17 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");
        }

        if (Stm32Tim17Pwm.Value && !Symbols.Stm32PwmMultichan.Value)
        {
            Stm32Tim17Chmode = this.Config<int>("STM32_TIM17_CHMODE")
                .Prompt("TIM17 Channel Mode")
                .Default(0, when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Stm32HaveTimPwmChmodeTim1617Extended.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"), when: static () => Symbols.Stm32HaveTimPwmChmodeLimited.Value)
                .Help("Specifies the channel mode. See enum stm32_pwm_chanmode_e in stm32_pwm.h.");
        }

        if (Symbols.Stm32HavePwmMultichan.Value)
        {
            Stm32PwmMultichan = this.Config<bool>("STM32_PWM_MULTICHAN")
                .Prompt("PWM Multiple Output Channels")
                .Help("Specifies that the PWM driver supports multiple output\nchannels per timer.");
        }

        if (Symbols.Stm32Tim1.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value)
            {
                Stm32Tim1Pulsecount = this.Config<bool>("STM32_TIM1_PULSECOUNT")
                    .Prompt("TIM1 pulse count")
                    .Help("Reserve timer 1 for pulse count output.");
                if (Symbols.Stm32Tim1Pulsecount.Value)
                {
                    Symbols.Stm32Pulsecount.Value = true;
                }
            }
        }

        if (Stm32Tim1Pulsecount.Value)
        {
            if (!Symbols.Stm32HaveIpTimers.Value)
            {
                Stm32Tim1PulsecountTdts = this.Config<int>("STM32_TIM1_PULSECOUNT_TDTS")
                    .Prompt("TIM1 pulse count clock division")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));
            }

            Stm32Tim1PulsecountChannel = this.Config<int>("STM32_TIM1_PULSECOUNT_CHANNEL")
                .Prompt("TIM1 pulse count channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Specifies the timer channel {1,..,4}.");

            if (!Symbols.Stm32HaveIpTimers.Value)
            {
                Stm32Tim1PulsecountPol = this.Config<int>("STM32_TIM1_PULSECOUNT_POL")
                    .Prompt("TIM1 pulse count output polarity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
            }

            if (!Symbols.Stm32HaveIpTimers.Value)
            {
                Stm32Tim1PulsecountIdle = this.Config<int>("STM32_TIM1_PULSECOUNT_IDLE")
                    .Prompt("TIM1 pulse count idle state")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
            }
        }

        if (Symbols.Stm32Tim8.Value)
        {
            if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value)
            {
                Stm32Tim8Pulsecount = this.Config<bool>("STM32_TIM8_PULSECOUNT")
                    .Prompt("TIM8 pulse count")
                    .Help("Reserve timer 8 for pulse count output.");
                if (Symbols.Stm32Tim8Pulsecount.Value)
                {
                    Symbols.Stm32Pulsecount.Value = true;
                }
            }
        }

        if (Stm32Tim8Pulsecount.Value)
        {
            Stm32Tim8PulsecountTdts = this.Config<int>("STM32_TIM8_PULSECOUNT_TDTS")
                .Prompt("TIM8 pulse count clock division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));

            Stm32Tim8PulsecountChannel = this.Config<int>("STM32_TIM8_PULSECOUNT_CHANNEL")
                .Prompt("TIM8 pulse count channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Specifies the timer channel {1,..,4}.");

            Stm32Tim8PulsecountPol = this.Config<int>("STM32_TIM8_PULSECOUNT_POL")
                .Prompt("TIM8 pulse count output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            Stm32Tim8PulsecountIdle = this.Config<int>("STM32_TIM8_PULSECOUNT_IDLE")
                .Prompt("TIM8 pulse count idle state")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Pwm.Value || Symbols.ArchChipStm32f7.Value && Stm32Pwm.Value)
        {
            Stm32PwmTrgo = this.Config<bool>("STM32_PWM_TRGO")
                .Prompt("TIM PWM TRGO support")
                .Help("Enable TRGO support for PWM driver");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim1.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim1.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim1.Value)
        {
            Stm32Tim1Cap = this.Config<bool>("STM32_TIM1_CAP")
                .Prompt("TIM1 Capture")
                .Help("Reserve timer 1 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim1Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim1.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim1.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim1Cap.Value))
        {
            Stm32Tim1Clock = this.Config<int>("STM32_TIM1_CLOCK")
                .Prompt("TIM1 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim1Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim2.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim2.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim2.Value)
        {
            Stm32Tim2Cap = this.Config<bool>("STM32_TIM2_CAP")
                .Prompt("TIM2 Capture")
                .Help("Reserve timer 2 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim2Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim2.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim2.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim2Cap.Value))
        {
            Stm32Tim2Clock = this.Config<int>("STM32_TIM2_CLOCK")
                .Prompt("TIM2 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim2Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim3.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim3.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim3.Value)
        {
            Stm32Tim3Cap = this.Config<bool>("STM32_TIM3_CAP")
                .Prompt("TIM3 Capture")
                .Help("Reserve timer 3 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim3Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim3.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim3.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim3Cap.Value))
        {
            Stm32Tim3Clock = this.Config<int>("STM32_TIM3_CLOCK")
                .Prompt("TIM3 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim3Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim4.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim4.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim4.Value)
        {
            Stm32Tim4Cap = this.Config<bool>("STM32_TIM4_CAP")
                .Prompt("TIM4 Capture")
                .Help("Reserve timer 4 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim4Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim4.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim4.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim4Cap.Value))
        {
            Stm32Tim4Clock = this.Config<int>("STM32_TIM4_CLOCK")
                .Prompt("TIM4 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim4Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim5.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim5.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim5.Value)
        {
            Stm32Tim5Cap = this.Config<bool>("STM32_TIM5_CAP")
                .Prompt("TIM5 Capture")
                .Help("Reserve timer 5 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim5Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim5.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim5.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim5Cap.Value))
        {
            Stm32Tim5Clock = this.Config<int>("STM32_TIM5_CLOCK")
                .Prompt("TIM5 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim5Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim8.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim8.Value || Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32HaveTim8.Value)
        {
            Stm32Tim8Cap = this.Config<bool>("STM32_TIM8_CAP")
                .Prompt("TIM8 Capture")
                .Help("Reserve timer 8 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim8Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim8.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim8.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim8Cap.Value))
        {
            Stm32Tim8Clock = this.Config<int>("STM32_TIM8_CLOCK")
                .Prompt("TIM8 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim8Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim9.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim9.Value)
        {
            Stm32Tim9Cap = this.Config<bool>("STM32_TIM9_CAP")
                .Prompt("TIM9 Capture")
                .Help("Reserve timer 9 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim9Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim9.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim10.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim10.Value)
        {
            Stm32Tim10Cap = this.Config<bool>("STM32_TIM10_CAP")
                .Prompt("TIM10 Capture")
                .Help("Reserve timer 10 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim10Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim10.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim11.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32Tim11.Value)
        {
            Stm32Tim11Cap = this.Config<bool>("STM32_TIM11_CAP")
                .Prompt("TIM11 Capture")
                .Help("Reserve timer 11 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim11Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim11.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim12.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim12.Value)
        {
            Stm32Tim12Cap = this.Config<bool>("STM32_TIM12_CAP")
                .Prompt("TIM12 Capture")
                .Help("Reserve timer 12 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim12Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim12.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim12.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim12Cap.Value))
        {
            Stm32Tim12Clock = this.Config<int>("STM32_TIM12_CLOCK")
                .Prompt("TIM12 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim12Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim13.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim13.Value)
        {
            Stm32Tim13Cap = this.Config<bool>("STM32_TIM13_CAP")
                .Prompt("TIM13 Capture")
                .Help("Reserve timer 13 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim13Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim13.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim13.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim13Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim13Cap.Value))
        {
            Stm32Tim13Clock = this.Config<int>("STM32_TIM13_CLOCK")
                .Prompt("TIM13 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim13Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim13Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim14.Value || Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Tim14.Value)
        {
            Stm32Tim14Cap = this.Config<bool>("STM32_TIM14_CAP")
                .Prompt("TIM14 Capture")
                .Help("Reserve timer 14 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.Stm32Tim14Cap.Value)
            {
                if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Symbols.Stm32Tim14.Value)
                {
                    Symbols.Stm32Cap.Value = true;
                }
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim14.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim14Cap.Value) | Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim14Cap.Value))
        {
            Stm32Tim14Clock = this.Config<int>("STM32_TIM14_CLOCK")
                .Prompt("TIM14 work frequency for capture")
                .Default(1000000, when: () => Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim14Cap.Value)
                .Default(100000, when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim14Cap.Value))
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch1out.Value)
        {
            Stm32Tim1Ch1pol = this.Config<int>("STM32_TIM1_CH1POL")
                .Prompt("TIM1 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch1out.Value)
        {
            Stm32Tim1Ch1idle = this.Config<int>("STM32_TIM1_CH1IDLE")
                .Prompt("TIM1 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch1nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch1nout.Value)
        {
            Stm32Tim1Ch1npol = this.Config<int>("STM32_TIM1_CH1NPOL")
                .Prompt("TIM1 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch1nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch1nout.Value)
        {
            Stm32Tim1Ch1nidle = this.Config<int>("STM32_TIM1_CH1NIDLE")
                .Prompt("TIM1 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch2out.Value)
        {
            Stm32Tim1Ch2pol = this.Config<int>("STM32_TIM1_CH2POL")
                .Prompt("TIM1 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch2out.Value)
        {
            Stm32Tim1Ch2idle = this.Config<int>("STM32_TIM1_CH2IDLE")
                .Prompt("TIM1 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch2nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch2nout.Value)
        {
            Stm32Tim1Ch2npol = this.Config<int>("STM32_TIM1_CH2NPOL")
                .Prompt("TIM1 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch2nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch2nout.Value)
        {
            Stm32Tim1Ch2nidle = this.Config<int>("STM32_TIM1_CH2NIDLE")
                .Prompt("TIM1 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch3out.Value)
        {
            Stm32Tim1Ch3pol = this.Config<int>("STM32_TIM1_CH3POL")
                .Prompt("TIM1 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch3out.Value)
        {
            Stm32Tim1Ch3idle = this.Config<int>("STM32_TIM1_CH3IDLE")
                .Prompt("TIM1 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch3nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch3nout.Value)
        {
            Stm32Tim1Ch3npol = this.Config<int>("STM32_TIM1_CH3NPOL")
                .Prompt("TIM1 Channel 3 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch3nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch3nout.Value)
        {
            Stm32Tim1Ch3nidle = this.Config<int>("STM32_TIM1_CH3NIDLE")
                .Prompt("TIM1 Channel 3 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch4out.Value)
        {
            Stm32Tim1Ch4pol = this.Config<int>("STM32_TIM1_CH4POL")
                .Prompt("TIM1 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch4out.Value)
        {
            Stm32Tim1Ch4idle = this.Config<int>("STM32_TIM1_CH4IDLE")
                .Prompt("TIM1 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch5out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch5out.Value)
        {
            Stm32Tim1Ch5pol = this.Config<int>("STM32_TIM1_CH5POL")
                .Prompt("TIM1 Channel 5 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 5 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch5out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch5out.Value)
        {
            Stm32Tim1Ch5idle = this.Config<int>("STM32_TIM1_CH5IDLE")
                .Prompt("TIM1 Channel 5 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 5 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch6out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch6out.Value)
        {
            Stm32Tim1Ch6pol = this.Config<int>("STM32_TIM1_CH6POL")
                .Prompt("TIM1 Channel 6 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 6 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim1Ch6out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim1Ch6out.Value)
        {
            Stm32Tim1Ch6idle = this.Config<int>("STM32_TIM1_CH6IDLE")
                .Prompt("TIM1 Channel 6 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 6 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch1out.Value)
        {
            Stm32Tim2Ch1pol = this.Config<int>("STM32_TIM2_CH1POL")
                .Prompt("TIM2 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch1out.Value)
        {
            Stm32Tim2Ch1idle = this.Config<int>("STM32_TIM2_CH1IDLE")
                .Prompt("TIM2 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch2out.Value)
        {
            Stm32Tim2Ch2pol = this.Config<int>("STM32_TIM2_CH2POL")
                .Prompt("TIM2 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch2out.Value)
        {
            Stm32Tim2Ch2idle = this.Config<int>("STM32_TIM2_CH2IDLE")
                .Prompt("TIM2 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch3out.Value)
        {
            Stm32Tim2Ch3pol = this.Config<int>("STM32_TIM2_CH3POL")
                .Prompt("TIM2 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch3out.Value)
        {
            Stm32Tim2Ch3idle = this.Config<int>("STM32_TIM2_CH3IDLE")
                .Prompt("TIM2 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch4out.Value)
        {
            Stm32Tim2Ch4pol = this.Config<int>("STM32_TIM2_CH4POL")
                .Prompt("TIM2 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim2Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim2Ch4out.Value)
        {
            Stm32Tim2Ch4idle = this.Config<int>("STM32_TIM2_CH4IDLE")
                .Prompt("TIM2 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch1out.Value)
        {
            Stm32Tim3Ch1pol = this.Config<int>("STM32_TIM3_CH1POL")
                .Prompt("TIM3 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch1out.Value)
        {
            Stm32Tim3Ch1idle = this.Config<int>("STM32_TIM3_CH1IDLE")
                .Prompt("TIM3 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch2out.Value)
        {
            Stm32Tim3Ch2pol = this.Config<int>("STM32_TIM3_CH2POL")
                .Prompt("TIM3 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch2out.Value)
        {
            Stm32Tim3Ch2idle = this.Config<int>("STM32_TIM3_CH2IDLE")
                .Prompt("TIM3 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch3out.Value)
        {
            Stm32Tim3Ch3pol = this.Config<int>("STM32_TIM3_CH3POL")
                .Prompt("TIM3 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch3out.Value)
        {
            Stm32Tim3Ch3idle = this.Config<int>("STM32_TIM3_CH3IDLE")
                .Prompt("TIM3 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch4out.Value)
        {
            Stm32Tim3Ch4pol = this.Config<int>("STM32_TIM3_CH4POL")
                .Prompt("TIM3 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim3Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim3Ch4out.Value)
        {
            Stm32Tim3Ch4idle = this.Config<int>("STM32_TIM3_CH4IDLE")
                .Prompt("TIM3 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch1out.Value)
        {
            Stm32Tim4Ch1pol = this.Config<int>("STM32_TIM4_CH1POL")
                .Prompt("TIM4 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch1out.Value)
        {
            Stm32Tim4Ch1idle = this.Config<int>("STM32_TIM4_CH1IDLE")
                .Prompt("TIM4 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch2out.Value)
        {
            Stm32Tim4Ch2pol = this.Config<int>("STM32_TIM4_CH2POL")
                .Prompt("TIM4 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch2out.Value)
        {
            Stm32Tim4Ch2idle = this.Config<int>("STM32_TIM4_CH2IDLE")
                .Prompt("TIM4 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch3out.Value)
        {
            Stm32Tim4Ch3pol = this.Config<int>("STM32_TIM4_CH3POL")
                .Prompt("TIM4 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch3out.Value)
        {
            Stm32Tim4Ch3idle = this.Config<int>("STM32_TIM4_CH3IDLE")
                .Prompt("TIM4 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch4out.Value)
        {
            Stm32Tim4Ch4pol = this.Config<int>("STM32_TIM4_CH4POL")
                .Prompt("TIM4 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim4Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim4Ch4out.Value)
        {
            Stm32Tim4Ch4idle = this.Config<int>("STM32_TIM4_CH4IDLE")
                .Prompt("TIM4 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch1out.Value)
        {
            Stm32Tim5Ch1pol = this.Config<int>("STM32_TIM5_CH1POL")
                .Prompt("TIM5 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch1out.Value)
        {
            Stm32Tim5Ch1idle = this.Config<int>("STM32_TIM5_CH1IDLE")
                .Prompt("TIM5 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch2out.Value)
        {
            Stm32Tim5Ch2pol = this.Config<int>("STM32_TIM5_CH2POL")
                .Prompt("TIM5 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch2out.Value)
        {
            Stm32Tim5Ch2idle = this.Config<int>("STM32_TIM5_CH2IDLE")
                .Prompt("TIM5 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch3out.Value)
        {
            Stm32Tim5Ch3pol = this.Config<int>("STM32_TIM5_CH3POL")
                .Prompt("TIM5 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch3out.Value)
        {
            Stm32Tim5Ch3idle = this.Config<int>("STM32_TIM5_CH3IDLE")
                .Prompt("TIM5 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch4out.Value)
        {
            Stm32Tim5Ch4pol = this.Config<int>("STM32_TIM5_CH4POL")
                .Prompt("TIM5 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim5Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim5Ch4out.Value)
        {
            Stm32Tim5Ch4idle = this.Config<int>("STM32_TIM5_CH4IDLE")
                .Prompt("TIM5 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch1out.Value)
        {
            Stm32Tim8Ch1pol = this.Config<int>("STM32_TIM8_CH1POL")
                .Prompt("TIM8 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch1out.Value)
        {
            Stm32Tim8Ch1idle = this.Config<int>("STM32_TIM8_CH1IDLE")
                .Prompt("TIM8 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch1nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch1nout.Value)
        {
            Stm32Tim8Ch1npol = this.Config<int>("STM32_TIM8_CH1NPOL")
                .Prompt("TIM8 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch1nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch1nout.Value)
        {
            Stm32Tim8Ch1nidle = this.Config<int>("STM32_TIM8_CH1NIDLE")
                .Prompt("TIM8 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch2out.Value)
        {
            Stm32Tim8Ch2pol = this.Config<int>("STM32_TIM8_CH2POL")
                .Prompt("TIM8 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch2out.Value)
        {
            Stm32Tim8Ch2idle = this.Config<int>("STM32_TIM8_CH2IDLE")
                .Prompt("TIM8 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch2nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch2nout.Value)
        {
            Stm32Tim8Ch2npol = this.Config<int>("STM32_TIM8_CH2NPOL")
                .Prompt("TIM8 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch2nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch2nout.Value)
        {
            Stm32Tim8Ch2nidle = this.Config<int>("STM32_TIM8_CH2NIDLE")
                .Prompt("TIM8 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch3out.Value)
        {
            Stm32Tim8Ch3pol = this.Config<int>("STM32_TIM8_CH3POL")
                .Prompt("TIM8 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch3out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch3out.Value)
        {
            Stm32Tim8Ch3idle = this.Config<int>("STM32_TIM8_CH3IDLE")
                .Prompt("TIM8 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch3nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch3nout.Value)
        {
            Stm32Tim8Ch3npol = this.Config<int>("STM32_TIM8_CH3NPOL")
                .Prompt("TIM8 Channel 3 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 Complementary Output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch3nout.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch3nout.Value)
        {
            Stm32Tim8Ch3nidle = this.Config<int>("STM32_TIM8_CH3NIDLE")
                .Prompt("TIM8 Channel 3 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 Complementary Output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch4out.Value)
        {
            Stm32Tim8Ch4pol = this.Config<int>("STM32_TIM8_CH4POL")
                .Prompt("TIM8 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 4 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch4out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch4out.Value)
        {
            Stm32Tim8Ch4idle = this.Config<int>("STM32_TIM8_CH4IDLE")
                .Prompt("TIM8 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 4 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch5out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch5out.Value)
        {
            Stm32Tim8Ch5pol = this.Config<int>("STM32_TIM8_CH5POL")
                .Prompt("TIM8 Channel 5 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 5 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch5out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch5out.Value)
        {
            Stm32Tim8Ch5idle = this.Config<int>("STM32_TIM8_CH5IDLE")
                .Prompt("TIM8 Channel 5 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 5 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch6out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch6out.Value)
        {
            Stm32Tim8Ch6pol = this.Config<int>("STM32_TIM8_CH6POL")
                .Prompt("TIM8 Channel 6 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 6 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim8Ch6out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim8Ch6out.Value)
        {
            Stm32Tim8Ch6idle = this.Config<int>("STM32_TIM8_CH6IDLE")
                .Prompt("TIM8 Channel 6 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 6 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim9Ch1out.Value)
        {
            Stm32Tim9Ch1pol = this.Config<int>("STM32_TIM9_CH1POL")
                .Prompt("TIM9 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim9Ch1out.Value)
        {
            Stm32Tim9Ch1idle = this.Config<int>("STM32_TIM9_CH1IDLE")
                .Prompt("TIM9 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Ch2out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim9Ch2out.Value)
        {
            Stm32Tim9Ch2pol = this.Config<int>("STM32_TIM9_CH2POL")
                .Prompt("TIM9 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim9Ch2out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim9Ch2out.Value)
        {
            Stm32Tim9Ch2idle = this.Config<int>("STM32_TIM9_CH2IDLE")
                .Prompt("TIM9 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim10Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim10Ch1out.Value)
        {
            Stm32Tim10Ch1pol = this.Config<int>("STM32_TIM10_CH1POL")
                .Prompt("TIM10 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM10 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim10Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim10Ch1out.Value)
        {
            Stm32Tim10Ch1idle = this.Config<int>("STM32_TIM10_CH1IDLE")
                .Prompt("TIM10 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM10 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim11Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim11Ch1out.Value)
        {
            Stm32Tim11Ch1pol = this.Config<int>("STM32_TIM11_CH1POL")
                .Prompt("TIM11 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM11 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim11Ch1out.Value || (Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Tim11Ch1out.Value)
        {
            Stm32Tim11Ch1idle = this.Config<int>("STM32_TIM11_CH1IDLE")
                .Prompt("TIM11 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM11 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim12Ch1out.Value)
        {
            Stm32Tim12Ch1pol = this.Config<int>("STM32_TIM12_CH1POL")
                .Prompt("TIM12 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim12Ch1out.Value)
        {
            Stm32Tim12Ch1idle = this.Config<int>("STM32_TIM12_CH1IDLE")
                .Prompt("TIM12 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim12Ch2out.Value)
        {
            Stm32Tim12Ch2pol = this.Config<int>("STM32_TIM12_CH2POL")
                .Prompt("TIM12 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 2 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim12Ch2out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim12Ch2out.Value)
        {
            Stm32Tim12Ch2idle = this.Config<int>("STM32_TIM12_CH2IDLE")
                .Prompt("TIM12 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 2 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim13Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim13Ch1out.Value)
        {
            Stm32Tim13Ch1pol = this.Config<int>("STM32_TIM13_CH1POL")
                .Prompt("TIM13 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM13 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim13Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim13Ch1out.Value)
        {
            Stm32Tim13Ch1idle = this.Config<int>("STM32_TIM13_CH1IDLE")
                .Prompt("TIM13 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM13 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim14Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim14Ch1out.Value)
        {
            Stm32Tim14Ch1pol = this.Config<int>("STM32_TIM14_CH1POL")
                .Prompt("TIM14 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM14 Channel 1 output polarity");
        }

        if (Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim14Ch1out.Value || (Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value) && Stm32Tim14Ch1out.Value)
        {
            Stm32Tim14Ch1idle = this.Config<int>("STM32_TIM14_CH1IDLE")
                .Prompt("TIM14 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM14 Channel 1 output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch1out.Value))
        {
            Stm32Tim15Ch1pol = this.Config<int>("STM32_TIM15_CH1POL")
                .Prompt("TIM15 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch1out.Value))
        {
            Stm32Tim15Ch1idle = this.Config<int>("STM32_TIM15_CH1IDLE")
                .Prompt("TIM15 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch1nout.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch1nout.Value))
        {
            Stm32Tim15Ch1npol = this.Config<int>("STM32_TIM15_CH1NPOL")
                .Prompt("TIM15 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 Complementary Output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch1nout.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch1nout.Value))
        {
            Stm32Tim15Ch1nidle = this.Config<int>("STM32_TIM15_CH1NIDLE")
                .Prompt("TIM15 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 Complementary Output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch2out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch2out.Value))
        {
            Stm32Tim15Ch2pol = this.Config<int>("STM32_TIM15_CH2POL")
                .Prompt("TIM15 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch2out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch2out.Value))
        {
            Stm32Tim15Ch2idle = this.Config<int>("STM32_TIM15_CH2IDLE")
                .Prompt("TIM15 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch2nout.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch2nout.Value))
        {
            Stm32Tim15Ch2npol = this.Config<int>("STM32_TIM15_CH2NPOL")
                .Prompt("TIM15 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 Complementary Output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim15Ch2nout.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim15Ch2nout.Value))
        {
            Stm32Tim15Ch2nidle = this.Config<int>("STM32_TIM15_CH2NIDLE")
                .Prompt("TIM15 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 Complementary Output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim16Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim16Ch1out.Value))
        {
            Stm32Tim16Ch1pol = this.Config<int>("STM32_TIM16_CH1POL")
                .Prompt("TIM16 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM16 Channel 1 output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim16Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim16Ch1out.Value))
        {
            Stm32Tim16Ch1idle = this.Config<int>("STM32_TIM16_CH1IDLE")
                .Prompt("TIM16 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM16 Channel 1 output IDLE");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim17Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim17Ch1out.Value))
        {
            Stm32Tim17Ch1pol = this.Config<int>("STM32_TIM17_CH1POL")
                .Prompt("TIM17 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM17 Channel 1 output polarity");
        }

        if ((RuleValue)(Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim.Value && Stm32Tim17Ch1out.Value) | (Symbols.ArchChipStm32h7.Raw | Symbols.Stm32CommonL4H5L5U5.Raw) & (RuleValue)(Stm32Tim17Ch1out.Value))
        {
            Stm32Tim17Ch1idle = this.Config<int>("STM32_TIM17_CH1IDLE")
                .Prompt("TIM17 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM17 Channel 1 output IDLE");
        }

        if (Symbols.Stm32HaveQencoder16Bit.Value)
        {
            Stm32QencoderDisableExtend16btimers = this.Config<bool>("STM32_QENCODER_DISABLE_EXTEND16BTIMERS")
                .Prompt("Disable QEncoder timers extension from 16-bit to 32-bit")
                .Help("Disable the extension of 16-bit timers to 32-bit via interrupt-based\noverflow tracking. When enabled, timers will use their native hardware\ncounter width (16-bit or 32-bit). This reduces interrupt overhead but\nlimits the position range for 16-bit timers.");
        }

        if (Symbols.Stm32HaveQencoder16Bit.Value)
        {
            Stm32QencoderIndexPin = this.Config<bool>("STM32_QENCODER_INDEX_PIN")
                .Prompt("Enable QEncoder timers support for index pin")
                .Help("Enable support for quadrature encoder index pin. The index pin can be\nused to reset the encoder position to a known value when the index\npulse is detected.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim1.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim1.Value)
        {
            Stm32Tim1Qe = this.Config<bool>("STM32_TIM1_QE")
                .Prompt("TIM1 QE")
                .Help("Reserve TIM1 for use by QEncoder.");
            if (Symbols.Stm32Tim1Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim1.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if ((Stm32QencoderMain.Value || Stm32QencoderF0.Value) && Stm32Tim1Qe.Value)
        {
            Stm32Tim1Qepsc = this.Config<int>("STM32_TIM1_QEPSC")
                .Prompt("TIM1 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim2.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim2.Value)
        {
            Stm32Tim2Qe = this.Config<bool>("STM32_TIM2_QE")
                .Prompt("TIM2 QE")
                .Help("Reserve TIM2 for use by QEncoder.");
            if (Symbols.Stm32Tim2Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim2.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if ((Stm32QencoderMain.Value || Stm32QencoderF0.Value) && Stm32Tim2Qe.Value)
        {
            Stm32Tim2Qepsc = this.Config<int>("STM32_TIM2_QEPSC")
                .Prompt("TIM2 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim3.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim3.Value)
        {
            Stm32Tim3Qe = this.Config<bool>("STM32_TIM3_QE")
                .Prompt("TIM3 QE")
                .Help("Reserve TIM3 for use by QEncoder.");
            if (Symbols.Stm32Tim3Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim3.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if ((Stm32QencoderMain.Value || Stm32QencoderF0.Value) && Stm32Tim3Qe.Value)
        {
            Stm32Tim3Qepsc = this.Config<int>("STM32_TIM3_QEPSC")
                .Prompt("TIM3 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim4.Value || Symbols.Stm32HaveIpTimers.Value && Symbols.Stm32Tim4.Value)
        {
            Stm32Tim4Qe = this.Config<bool>("STM32_TIM4_QE")
                .Prompt("TIM4 QE")
                .Help("Reserve TIM4 for use by QEncoder.");
            if (Symbols.Stm32Tim4Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim4.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if ((Stm32QencoderMain.Value || Stm32QencoderF0.Value) && Stm32Tim4Qe.Value)
        {
            Stm32Tim4Qepsc = this.Config<int>("STM32_TIM4_QEPSC")
                .Prompt("TIM4 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim5.Value)
        {
            Stm32Tim5Qe = this.Config<bool>("STM32_TIM5_QE")
                .Prompt("TIM5 QE")
                .Help("Reserve TIM5 for use by QEncoder.");
            if (Symbols.Stm32Tim5Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim5.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if (Stm32QencoderMain.Value && Stm32Tim5Qe.Value)
        {
            Stm32Tim5Qepsc = this.Config<int>("STM32_TIM5_QEPSC")
                .Prompt("TIM5 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value && Symbols.Stm32Tim8.Value)
        {
            Stm32Tim8Qe = this.Config<bool>("STM32_TIM8_QE")
                .Prompt("TIM8 QE")
                .Help("Reserve TIM8 for use by QEncoder.");
            if (Symbols.Stm32Tim8Qe.Value)
            {
                if (Stm32QencoderStm32.Value && Symbols.Stm32Tim8.Value)
                {
                    Symbols.Stm32Qe.Value = true;
                }
            }
        }

        if (Stm32QencoderMain.Value && Stm32Tim8Qe.Value)
        {
            Stm32Tim8Qepsc = this.Config<int>("STM32_TIM8_QEPSC")
                .Prompt("TIM8 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Stm32QencoderMain.Value || Stm32QencoderF0.Value)
        {
            Stm32QencoderFilter = this.Config<bool>("STM32_QENCODER_FILTER")
                .Prompt("Enable filtering on STM32 QEncoder input")
                .Default(true)
                .Help("Enable input filtering on quadrature encoder channels to reduce noise.");
        }

        if ((Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonL4L5U5.Value) && Stm32Tim16Pwm.Value && Stm32PwmMultichan.Value && Stm32Tim16Channel1.Value && Stm32Tim16Ch1out.Value)
        {
            Stm32Tim16Ch1nout = this.Config<bool>("STM32_TIM16_CH1NOUT")
                .Prompt("TIM16 Channel 1 Complementary Output")
                .Help("Enables channel 1 complementary output.");
        }

        if ((Symbols.Stm32HaveIpTimers.Value || Symbols.Stm32CommonL4L5U5.Value) && Stm32Tim17Pwm.Value && Stm32PwmMultichan.Value && Stm32Tim17Channel1.Value && Stm32Tim17Ch1out.Value)
        {
            Stm32Tim17Ch1nout = this.Config<bool>("STM32_TIM17_CH1NOUT")
                .Prompt("TIM17 Channel 1 Complementary Output")
                .Help("Enables channel 1 complementary output.");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Tim15.Value)
        {
            Stm32Tim15Cap = this.Config<bool>("STM32_TIM15_CAP")
                .Prompt("TIM15 Capture")
                .Help("Reserve timer 15 for use by the capture driver.");
            if (Symbols.Stm32Tim15Cap.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim15.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Tim16.Value)
        {
            Stm32Tim16Cap = this.Config<bool>("STM32_TIM16_CAP")
                .Prompt("TIM16 Capture")
                .Help("Reserve timer 16 for use by the capture driver.");
            if (Symbols.Stm32Tim16Cap.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim16.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Tim17.Value)
        {
            Stm32Tim17Cap = this.Config<bool>("STM32_TIM17_CAP")
                .Prompt("TIM17 Capture")
                .Help("Reserve timer 17 for use by the capture driver.");
            if (Symbols.Stm32Tim17Cap.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Tim17.Raw)
                {
                    Symbols.Stm32TimxCap.Value = true;
                }
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim15Cap.Value))
        {
            Stm32Tim15Clock = this.Config<int>("STM32_TIM15_CLOCK")
                .Prompt("TIM15 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim16Cap.Value))
        {
            Stm32Tim16Clock = this.Config<int>("STM32_TIM16_CLOCK")
                .Prompt("TIM16 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Tim17Cap.Value))
        {
            Stm32Tim17Clock = this.Config<int>("STM32_TIM17_CLOCK")
                .Prompt("TIM17 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Lptim1.Raw)
        {
            Stm32Lptim1Cap = this.Config<bool>("STM32_LPTIM1_CAP")
                .Prompt("LPTIM1 Capture")
                .Default(false)
                .Help("Reserve low-power timer 1 for use by the capture driver.");
            if (Symbols.Stm32Lptim1Cap.Value)
            {
                Symbols.Stm32TimxCap.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim1Cap.Value))
        {
            Stm32Lptim1Clock = this.Config<int>("STM32_LPTIM1_CLOCK")
                .Prompt("LPTIM1 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Lptim2.Raw)
        {
            Stm32Lptim2Cap = this.Config<bool>("STM32_LPTIM2_CAP")
                .Prompt("LPTIM2 Capture")
                .Default(false)
                .Help("Reserve low-power timer 2 for use by the capture driver.");
            if (Symbols.Stm32Lptim2Cap.Value)
            {
                Symbols.Stm32TimxCap.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim2Cap.Value))
        {
            Stm32Lptim2Clock = this.Config<int>("STM32_LPTIM2_CLOCK")
                .Prompt("LPTIM2 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim1Cap.Value) | (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim1Pwm.Value && !Stm32PwmMultichan.Value))
        {
            Stm32Lptim1Channel = this.Config<int>("STM32_LPTIM1_CHANNEL")
                .Prompt("LPTIM1 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"), when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim1Cap.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim1Pwm.Value && !Stm32PwmMultichan.Value)
                .Help("Specifies the timer input channel {1,2} for LPTIM1.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim2Cap.Value) | (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim2Pwm.Value && !Stm32PwmMultichan.Value))
        {
            Stm32Lptim2Channel = this.Config<int>("STM32_LPTIM2_CHANNEL")
                .Prompt("LPTIM2 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"), when: () => Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim2Cap.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"), when: () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Lptim2Pwm.Value && !Stm32PwmMultichan.Value)
                .Help("Specifies the timer input channel {1,2} for LPTIM2.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Lptim3.Raw)
        {
            Stm32Lptim3Cap = this.Config<bool>("STM32_LPTIM3_CAP")
                .Prompt("LPTIM3 Capture")
                .Default(false)
                .Help("Reserve low-power timer 3 for use by the capture driver.");
            if (Symbols.Stm32Lptim3Cap.Value)
            {
                Symbols.Stm32TimxCap.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim3Cap.Value))
        {
            Stm32Lptim3Channel = this.Config<int>("STM32_LPTIM3_CHANNEL")
                .Prompt("LPTIM3 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("Specifies the timer input channel {1,2} for LPTIM3.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim3Cap.Value))
        {
            Stm32Lptim3Clock = this.Config<int>("STM32_LPTIM3_CLOCK")
                .Prompt("LPTIM3 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Lptim4.Raw)
        {
            Stm32Lptim4Cap = this.Config<bool>("STM32_LPTIM4_CAP")
                .Prompt("LPTIM4 Capture")
                .Default(false)
                .Help("Reserve low-power timer 4 for use by the capture driver.");
            if (Symbols.Stm32Lptim4Cap.Value)
            {
                Symbols.Stm32TimxCap.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim4Cap.Value))
        {
            Stm32Lptim4Channel = this.Config<int>("STM32_LPTIM4_CHANNEL")
                .Prompt("LPTIM4 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("Specifies the timer input channel {1,2} for LPTIM4.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim4Cap.Value))
        {
            Stm32Lptim4Clock = this.Config<int>("STM32_LPTIM4_CLOCK")
                .Prompt("LPTIM4 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Lptim5.Raw)
        {
            Stm32Lptim5Cap = this.Config<bool>("STM32_LPTIM5_CAP")
                .Prompt("LPTIM5 Capture")
                .Default(false)
                .Help("Reserve low-power timer 5 for use by the capture driver.");
            if (Symbols.Stm32Lptim5Cap.Value)
            {
                Symbols.Stm32TimxCap.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim5Cap.Value))
        {
            Stm32Lptim5Channel = this.Config<int>("STM32_LPTIM5_CHANNEL")
                .Prompt("LPTIM5 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("Specifies the timer input channel {1,2} for LPTIM5.");
        }

        if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Lptim5Cap.Value))
        {
            Stm32Lptim5Clock = this.Config<int>("STM32_LPTIM5_CLOCK")
                .Prompt("LPTIM5 capture frequency (Hz)")
                .Default(100000)
                .Help("This clock frequency determines the timer's counting rate.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.SchedTickless.Value && Stm32Oneshot.Value)
        {
            Stm32TicklessOneshot = this.Config<int>("STM32_TICKLESS_ONESHOT")
                .Prompt("Tickless one-shot timer channel")
                .Default(2)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the one-shot timer needed by the OS.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.SchedTickless.Value && Stm32Freerun.Value)
        {
            Stm32TicklessFreerun = this.Config<int>("STM32_TICKLESS_FREERUN")
                .Prompt("Tickless free-running timer channel")
                .Default(5)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provide the free-running timer needed by the OS.");
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Lptim1.Value)
        {
            Stm32Lptim1Pwm = this.Config<bool>("STM32_LPTIM1_PWM")
                .Prompt("LPTIM1 PWM")
                .Help("Reserve low-power timer 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_LPTIM1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Lptim1Pwm.Value)
            {
                Symbols.Pwm.Value = true;
            }
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Lptim2.Value)
        {
            Stm32Lptim2Pwm = this.Config<bool>("STM32_LPTIM2_PWM")
                .Prompt("LPTIM2 PWM")
                .Help("Reserve low-power timer 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If STM32_LPTIM2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.Stm32Lptim2Pwm.Value)
            {
                Symbols.Pwm.Value = true;
            }
        }

        if (Stm32Lptim1HaveCh1out.Value)
        {
            Stm32Lptim1Ch1out = this.Config<bool>("STM32_LPTIM1_CH1OUT")
                .Prompt("LPTIM1 Channel 1 Output")
                .Help("Enables channel 1 output.");
        }

        if (Stm32Lptim1HaveCh1nout.Value)
        {
            Stm32Lptim1Ch1nout = this.Config<bool>("STM32_LPTIM1_CH1NOUT")
                .Prompt("LPTIM1 Channel 1 Complementary Output")
                .Help("Enables channel 1 complementary output.");
        }

        if (Stm32Lptim2HaveCh1out.Value)
        {
            Stm32Lptim2Ch1out = this.Config<bool>("STM32_LPTIM2_CH1OUT")
                .Prompt("LPTIM2 Channel 1 Output")
                .Help("Enables channel 1 output.");
        }

        if (Stm32Lptim2HaveCh1nout.Value)
        {
            Stm32Lptim2Ch1nout = this.Config<bool>("STM32_LPTIM2_CH1NOUT")
                .Prompt("LPTIM2 Channel 1 Complementary Output")
                .Help("Enables channel 1 complementary output.");
        }

        if (Symbols.Stm32CommonL5U5.Value && Stm32Tim2Pwm.Value && Stm32PwmMultichan.Value)
        {
            Stm32Tim2Channel5 = this.Config<bool>("STM32_TIM2_CHANNEL5")
                .Prompt("TIM2 Channel 4")
                .Help("Enables channel 4.");
        }

        if (Symbols.Stm32CommonL5U5.Value && Stm32Tim3Pwm.Value && Stm32PwmMultichan.Value)
        {
            Stm32Tim3Channel5 = this.Config<bool>("STM32_TIM3_CHANNEL5")
                .Prompt("TIM3 Channel 4")
                .Help("Enables channel 4.");
        }

        if (Symbols.Stm32CommonL5U5.Value && Stm32Tim4Pwm.Value && Stm32PwmMultichan.Value)
        {
            Stm32Tim4Channel5 = this.Config<bool>("STM32_TIM4_CHANNEL5")
                .Prompt("TIM4 Channel 4")
                .Help("Enables channel 4.");
        }

        if (Symbols.Stm32CommonL5U5.Value && Stm32Tim5Pwm.Value && Stm32PwmMultichan.Value)
        {
            Stm32Tim5Channel5 = this.Config<bool>("STM32_TIM5_CHANNEL5")
                .Prompt("TIM5 Channel 4")
                .Help("Enables channel 4.");
        }

        if (Symbols.Stm32Tim.Value)
        {
            TimerConfiguration2 = this.Add(new Stm32TimTimerConfigurationMenu2());
        }
    }
}

internal sealed class Stm32TimTimerConfigurationMenu : Menu
{
    public Config<bool> Stm32Lptim1Channel1 { get; private set; } = null!;
    public Config<bool> Stm32Lptim2Channel1 { get; private set; } = null!;
    public Config<int> Stm32Tim1AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim2AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim3AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim4AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim6AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim8AdcChan { get; private set; } = null!;
    public Config<int> Stm32Tim15AdcChan { get; private set; } = null!;

    internal Stm32TimTimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.Stm32Lptim1Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Value)
            {
                if (Symbols.Stm32HaveLptimChannel.Value)
                {
                    Stm32Lptim1Channel1 = this.Config<bool>("STM32_LPTIM1_CHANNEL1")
                        .Prompt("LPTIM1 Channel 1")
                        .Default(false)
                        .Help("Enables channel 1.");
                }
            }
        }

        if (Symbols.Stm32Lptim2Pwm.Value)
        {
            if (Symbols.Stm32PwmMultichan.Value)
            {
                if (Symbols.Stm32HaveLptimChannel.Value)
                {
                    Stm32Lptim2Channel1 = this.Config<bool>("STM32_LPTIM2_CHANNEL1")
                        .Prompt("LPTIM2 Channel 1")
                        .Default(false)
                        .Help("Enables channel 1.");
                }
            }
        }

        if (Symbols.Stm32Tim1Adc.Value)
        {
            Stm32Tim1AdcChan = this.Config<int>("STM32_TIM1_ADC_CHAN")
                .Prompt("TIM1 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC1 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim2Adc.Value)
        {
            Stm32Tim2AdcChan = this.Config<int>("STM32_TIM2_ADC_CHAN")
                .Prompt("TIM2 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC1 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim3Adc.Value)
        {
            Stm32Tim3AdcChan = this.Config<int>("STM32_TIM3_ADC_CHAN")
                .Prompt("TIM3 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC2 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim4Adc.Value)
        {
            Stm32Tim4AdcChan = this.Config<int>("STM32_TIM4_ADC_CHAN")
                .Prompt("TIM4 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC2 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim6Adc.Value)
        {
            Stm32Tim6AdcChan = this.Config<int>("STM32_TIM6_ADC_CHAN")
                .Prompt("TIM6 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC2 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim8Adc.Value)
        {
            Stm32Tim8AdcChan = this.Config<int>("STM32_TIM8_ADC_CHAN")
                .Prompt("TIM8 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC2 2:CC2 3:CC3 4:CC4");
        }

        if (Symbols.Stm32Tim15Adc.Value)
        {
            Stm32Tim15AdcChan = this.Config<int>("STM32_TIM15_ADC_CHAN")
                .Prompt("TIM15 channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Values 1:CC2 2:CC2 3:CC3 4:CC4");
        }
    }
}

internal sealed class Stm32TimTimerConfigurationMenu2 : Menu
{
    public Config<int> Stm32Tim9Clock { get; private set; } = null!;
    public Config<int> Stm32Tim10Clock { get; private set; } = null!;
    public Config<int> Stm32Tim11Clock { get; private set; } = null!;

    internal Stm32TimTimerConfigurationMenu2() : base("Timer Configuration")
    {
        if (Symbols.Stm32Tim9Cap.Value)
        {
            Stm32Tim9Clock = this.Config<int>("STM32_TIM9_CLOCK")
                .Prompt("TIM9 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32Tim10Cap.Value)
        {
            Stm32Tim10Clock = this.Config<int>("STM32_TIM10_CLOCK")
                .Prompt("TIM10 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.Stm32Tim11Cap.Value)
        {
            Stm32Tim11Clock = this.Config<int>("STM32_TIM11_CLOCK")
                .Prompt("TIM11 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }
    }
}
