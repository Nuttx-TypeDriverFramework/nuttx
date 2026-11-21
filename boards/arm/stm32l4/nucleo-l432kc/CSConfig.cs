using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.NucleoL432kc;

internal sealed class NucleoL432kcMenu : Menu
{
    public enum SinusoidalPwmSource { Tim1 }
    public NucleoL432kcUSArtPinLayoutsMenu USArtPinLayouts { get; private set; } = null!;
    public Config<bool> Nucleol432kcSpwm { get; private set; } = null!;
    public Choice<SinusoidalPwmSource> SelectedSinusoidalPwmSource { get; private set; } = null!;
    public Config<int> Nucleol432kcSpwmPwmFreq { get; private set; } = null!;
    public Config<int> Nucleol432kcSpwmSamples { get; private set; } = null!;
    public Config<int> Nucleol432kcSpwmFreq { get; private set; } = null!;
    public Config<int> Nucleol432kcSpwmPhaseNum { get; private set; } = null!;
    public Config<bool> Nucleol432kcDacWgen { get; private set; } = null!;
    public Config<int> Nucleol432kcDacWgenSamples { get; private set; } = null!;
    public Config<int> Nucleol432kcSpwmFreq2 { get; private set; } = null!;

    internal NucleoL432kcMenu()
    {
        if (Symbols.ArchBoardNucleoL432kc.Value)
        {
            if (Symbols.Stm32Usart1.Value || Symbols.Stm32Usart2.Value || Symbols.Stm32Lpuart1.Value)
            {
                USArtPinLayouts = this.Add(new NucleoL432kcUSArtPinLayoutsMenu());
            }

            Nucleol432kcSpwm = this.Config<bool>("NUCLEOL432KC_SPWM", isMenu: true)
                .Prompt("Sinusoidal PWM generator example")
                .Default(false);

            if (Nucleol432kcSpwm.Value)
            {
                SelectedSinusoidalPwmSource = this.Choice<SinusoidalPwmSource>(choice =>
                {
                    choice.Prompt("Sinusoidal PWM source");
                    choice.Default(SinusoidalPwmSource.Tim1);

                    choice.Option(SinusoidalPwmSource.Tim1, "NUCLEOL432KC_SPWM_USE_TIM1", "Use TIM1 as PWM source");
                });

                Nucleol432kcSpwmPwmFreq = this.Config<int>("NUCLEOL432KC_SPWM_PWM_FREQ")
                    .Prompt("PWM frequency in Hz")
                    .Default(100000);

                Nucleol432kcSpwmSamples = this.Config<int>("NUCLEOL432KC_SPWM_SAMPLES")
                    .Prompt("Sine samples")
                    .Default(100);

                Nucleol432kcSpwmFreq = this.Config<int>("NUCLEOL432KC_SPWM_FREQ")
                    .Prompt("Waveform frequency in Hz")
                    .Default(60);

                Nucleol432kcSpwmPhaseNum = this.Config<int>("NUCLEOL432KC_SPWM_PHASE_NUM")
                    .Prompt("Number of phases")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"), when: () => SelectedSinusoidalPwmSource.Is(SinusoidalPwmSource.Tim1));
            }

            if (Symbols.Stm32DacLlOps.Value && Symbols.Stm32Dac1Dma.Value && Symbols.Stm32Tim2Dac.Value)
            {
                Nucleol432kcDacWgen = this.Config<bool>("NUCLEOL432KC_DAC_WGEN", isMenu: true)
                    .Prompt("Sinusoidal DAC wave generator example")
                    .Default(false);
            }

            if (Nucleol432kcDacWgen.Value)
            {
                Nucleol432kcDacWgenSamples = this.Config<int>("NUCLEOL432KC_DAC_WGEN_SAMPLES")
                    .Prompt("Sine samples")
                    .Default(40);

                Nucleol432kcSpwmFreq2 = this.Config<int>("NUCLEOL432KC_SPWM_FREQ")
                    .Prompt("Waveform frequency in Hz")
                    .Default(50);
            }
        }
    }
}

internal sealed class NucleoL432kcUSArtPinLayoutsMenu : Menu
{
    public enum Usart1RxPin { Pa10, Pb7 }
    public enum Usart1TxPin { Pa9, Pb6 }
    public enum Usart2RxPin { Pa3, Pa15 }
    public enum Usart2TxPin { Pa2 }
    public enum Lpuart1RxPin { Pa3 }
    public enum Lpuart1TxPin { Pa2 }
    public Choice<Usart1RxPin> SelectedUsart1RxPin { get; private set; } = null!;
    public Choice<Usart1TxPin> SelectedUsart1TxPin { get; private set; } = null!;
    public Choice<Usart2RxPin> SelectedUsart2RxPin { get; private set; } = null!;
    public Choice<Usart2TxPin> SelectedUsart2TxPin { get; private set; } = null!;
    public Choice<Lpuart1RxPin> SelectedLpuart1RxPin { get; private set; } = null!;
    public Choice<Lpuart1TxPin> SelectedLpuart1TxPin { get; private set; } = null!;

    internal NucleoL432kcUSArtPinLayoutsMenu() : base("U[S]ART Pin Layouts")
    {
        if (!Symbols.Stm32Usart1.Value)
        {
            this.Comment("USART1 is disabled. (Enable it under: System Type -> STM32L4 Peripheral Support)");
        }

        if (Symbols.Stm32Usart1.Value)
        {
            SelectedUsart1RxPin = this.Choice<Usart1RxPin>(choice =>
            {
                choice.Prompt("USART1 RX pin");
                choice.Default(Usart1RxPin.Pa10);
                choice.Help("This pin can be one of the following:\nPA10: CN9 pin 3, CN10 pin 33\nPB7 : CN7 pin 21");

                choice.Option(Usart1RxPin.Pa10, "ARCH_BOARD_USART1_RX_PA10", "PA10: CN9 pin 3, CN10 pin 33");

                choice.Option(Usart1RxPin.Pb7, "ARCH_BOARD_USART1_RX_PB7", "PB7: CN7 pin 21");
            });
        }

        if (Symbols.Stm32Usart1.Value)
        {
            SelectedUsart1TxPin = this.Choice<Usart1TxPin>(choice =>
            {
                choice.Prompt("USART1 TX pin");
                choice.Default(Usart1TxPin.Pa9);
                choice.Help("This pin can be one of the following:\nPA9: CN5 pin 1, CN10 pin 21\nPB6: CN5 pin 3, CN10 pin 17");

                choice.Option(Usart1TxPin.Pa9, "ARCH_BOARD_USART1_TX_PA9", "PA9: CN5 pin 1, CN10 pin 21");

                choice.Option(Usart1TxPin.Pb6, "ARCH_BOARD_USART1_TX_PB6", "PB6: CN5 pin 3, CN10 pin 17");
            });
        }

        if (!Symbols.Stm32Usart2.Value)
        {
            this.Comment("USART2 is disabled. (Enable it under: System Type -> STM32L4 Peripheral Support)");
        }

        if (Symbols.Stm32Usart2.Value)
        {
            SelectedUsart2RxPin = this.Choice<Usart2RxPin>(choice =>
            {
                choice.Prompt("USART2 RX pin");
                choice.Default(Usart2RxPin.Pa15);
                choice.Help("This pin can be one of the following:\nPA3\nPA15 (connected to ST-Link)");

                choice.Option(Usart2RxPin.Pa3, "ARCH_BOARD_USART2_RX_PA3", "PA3");

                choice.Option(Usart2RxPin.Pa15, "ARCH_BOARD_USART2_RX_PA15", "PA15");
            });
        }

        if (Symbols.Stm32Usart2.Value)
        {
            SelectedUsart2TxPin = this.Choice<Usart2TxPin>(choice =>
            {
                choice.Prompt("USART2 TX pin");
                choice.Default(Usart2TxPin.Pa2);
                choice.Help("This pin can only be:\nPA2 (connected to ST-Link)");

                choice.Option(Usart2TxPin.Pa2, "ARCH_BOARD_USART2_TX_PA2", "PA2");
            });
        }

        if (!Symbols.Stm32Lpuart1.Value)
        {
            this.Comment("LPUART1 is disabled. (Enable it under: System Type -> STM32L4 Peripheral Support)");
        }

        if (Symbols.Stm32Lpuart1.Value)
        {
            SelectedLpuart1RxPin = this.Choice<Lpuart1RxPin>(choice =>
            {
                choice.Prompt("LPUART1 RX pin");
                choice.Default(Lpuart1RxPin.Pa3);
                choice.Help("This pin can only be PA3.");

                choice.Option(Lpuart1RxPin.Pa3, "ARCH_BOARD_LPUART1_RX_PA3", "PA3");
            });
        }

        if (Symbols.Stm32Lpuart1.Value)
        {
            SelectedLpuart1TxPin = this.Choice<Lpuart1TxPin>(choice =>
            {
                choice.Prompt("LPUART1 TX pin");
                choice.Default(Lpuart1TxPin.Pa2);
                choice.Help("This pin can only be PA2.");

                choice.Option(Lpuart1TxPin.Pa2, "ARCH_BOARD_LPUART1_TX_PA2", "PA2");
            });
        }
    }
}
