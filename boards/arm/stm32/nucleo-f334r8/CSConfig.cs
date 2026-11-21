using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.NucleoF334r8;

internal sealed class NucleoF334r8Menu : Menu
{
    public enum SinusoidalPwmSource { Tim1, Hrtim1 }
    public Config<bool> Nucleof334r8Highpri { get; private set; } = null!;
    public Config<bool> Nucleof334r8Spwm { get; private set; } = null!;
    public Choice<SinusoidalPwmSource> SelectedSinusoidalPwmSource { get; private set; } = null!;
    public Config<int> Nucleof334r8SpwmPwmFreq { get; private set; } = null!;
    public Config<int> Nucleof334r8SpwmSamples { get; private set; } = null!;
    public Config<int> Nucleof334r8SpwmFreq { get; private set; } = null!;
    public Config<int> Nucleof334r8SpwmPhaseNum { get; private set; } = null!;

    internal NucleoF334r8Menu()
    {
        if (Symbols.ArchBoardNucleoF334r8.Value)
        {
            Nucleof334r8Highpri = this.Config<bool>("NUCLEOF334R8_HIGHPRI")
                .Prompt("High priority interrupt test")
                .Default(false);

            Nucleof334r8Spwm = this.Config<bool>("NUCLEOF334R8_SPWM", isMenu: true)
                .Prompt("Sinusoidal PWM generator example")
                .Default(false);

            if (Nucleof334r8Spwm.Value)
            {
                SelectedSinusoidalPwmSource = this.Choice<SinusoidalPwmSource>(choice =>
                {
                    choice.Prompt("Sinusoidal PWM source");
                    choice.Default(SinusoidalPwmSource.Tim1);

                    choice.Option(SinusoidalPwmSource.Tim1, "NUCLEOF334R8_SPWM_USE_TIM1", "Use TIM1 as PWM source");

                    choice.Option(SinusoidalPwmSource.Hrtim1, "NUCLEOF334R8_SPWM_USE_HRTIM1", "Use HRTIM as PWM source");
                });

                Nucleof334r8SpwmPwmFreq = this.Config<int>("NUCLEOF334R8_SPWM_PWM_FREQ")
                    .Prompt("PWM frequency in Hz")
                    .Default(100000);

                Nucleof334r8SpwmSamples = this.Config<int>("NUCLEOF334R8_SPWM_SAMPLES")
                    .Prompt("Sine samples")
                    .Default(100);

                Nucleof334r8SpwmFreq = this.Config<int>("NUCLEOF334R8_SPWM_FREQ")
                    .Prompt("Waveform frequency in Hz")
                    .Default(60);

                Nucleof334r8SpwmPhaseNum = this.Config<int>("NUCLEOF334R8_SPWM_PHASE_NUM")
                    .Prompt("Number of phases")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("5"), when: () => SelectedSinusoidalPwmSource.Is(SinusoidalPwmSource.Hrtim1))
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: () => SelectedSinusoidalPwmSource.Is(SinusoidalPwmSource.Tim1));
            }
        }
    }
}
