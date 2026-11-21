using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32FocMenu : Menu
{
    public enum FocAdcTriggerSelection { Ccr4, Trgo }
    public enum Foc0DeviceAdcSelection { Adc1, Adc2, Adc3, Adc4 }
    public enum Foc1DeviceAdcSelection { Adc1, Adc2, Adc3, Adc4 }
    public Config<bool> Stm32FocHaveAdcChan0Workaround { get; private set; } = null!;
    public Config<bool> Stm32FocUseTim1 { get; private set; } = null!;
    public Config<bool> Stm32FocUseTim8 { get; private set; } = null!;
    public Config<bool> Stm32FocUseAdc1 { get; private set; } = null!;
    public Config<bool> Stm32FocUseAdc2 { get; private set; } = null!;
    public Config<bool> Stm32FocUseAdc3 { get; private set; } = null!;
    public Choice<FocAdcTriggerSelection> SelectedFocAdcTriggerSelection { get; private set; } = null!;
    public Choice<Foc0DeviceAdcSelection> SelectedFoc0DeviceAdcSelection { get; private set; } = null!;
    public Choice<Foc1DeviceAdcSelection> SelectedFoc1DeviceAdcSelection { get; private set; } = null!;
    public Config<bool> Stm32Foc { get; private set; } = null!;
    public Config<bool> Stm32FocFoc0 { get; private set; } = null!;
    public Config<bool> Stm32FocFoc1 { get; private set; } = null!;
    public Config<bool> Stm32FocHasPwmComplementary { get; private set; } = null!;
    public Config<bool> Stm32FocUseAdc4 { get; private set; } = null!;
    public Config<bool> Stm32FocG4Adcchan0Workaround { get; private set; } = null!;

    internal Stm32FocMenu()
    {
        Stm32FocHaveAdcChan0Workaround = this.Config<bool>("STM32_FOC_HAVE_ADC_CHAN0_WORKAROUND");

        Stm32FocUseTim1 = this.Config<bool>("STM32_FOC_USE_TIM1")
            .Help("The TIM1 generates PWM for the FOC");
        if (Symbols.Stm32FocUseTim1.Value)
        {
            Symbols.Stm32Tim1.Value = true;
            Symbols.Stm32Tim1Pwm.Value = true;
            Symbols.Stm32Tim1Channel1.Value = true;
            Symbols.Stm32Tim1Channel2.Value = true;
            Symbols.Stm32Tim1Channel3.Value = true;
            if (Symbols.Stm32FocAdcCcr4.Value)
            {
                Symbols.Stm32Tim1Channel4.Value = true;
            }
            Symbols.Stm32Tim1Ch1out.Value = true;
            Symbols.Stm32Tim1Ch2out.Value = true;
            Symbols.Stm32Tim1Ch3out.Value = true;
            if (Symbols.Stm32FocAdcCcr4.Value)
            {
                Symbols.Stm32Tim1Ch4out.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim1Ch1nout.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim1Ch2nout.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim1Ch3nout.Value = true;
            }
        }

        Stm32FocUseTim8 = this.Config<bool>("STM32_FOC_USE_TIM8")
            .Help("The TIM8 generates PWM for the FOC");
        if (Symbols.Stm32FocUseTim8.Value)
        {
            Symbols.Stm32Tim8.Value = true;
            Symbols.Stm32Tim8Pwm.Value = true;
            Symbols.Stm32Tim8Channel1.Value = true;
            Symbols.Stm32Tim8Channel2.Value = true;
            Symbols.Stm32Tim8Channel3.Value = true;
            if (Symbols.Stm32FocAdcCcr4.Value)
            {
                Symbols.Stm32Tim8Channel4.Value = true;
            }
            Symbols.Stm32Tim8Ch1out.Value = true;
            Symbols.Stm32Tim8Ch2out.Value = true;
            Symbols.Stm32Tim8Ch3out.Value = true;
            if (Symbols.Stm32FocAdcCcr4.Value)
            {
                Symbols.Stm32Tim8Ch4out.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim8Ch1nout.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim8Ch2nout.Value = true;
            }
            if (Symbols.Stm32FocHasPwmComplementary.Value)
            {
                Symbols.Stm32Tim8Ch3nout.Value = true;
            }
        }

        Stm32FocUseAdc1 = this.Config<bool>("STM32_FOC_USE_ADC1");
        if (Symbols.Stm32FocUseAdc1.Value)
        {
            Symbols.Stm32Adc1.Value = true;
            if (Symbols.ArchChipStm32f7.Value || Symbols.Stm32HaveIpAdcM3m4V1.Value)
            {
                Symbols.Stm32Adc1Scan.Value = true;
            }
            Symbols.Stm32Adc1Jextsel.Value = true;
        }

        Stm32FocUseAdc2 = this.Config<bool>("STM32_FOC_USE_ADC2");
        if (Symbols.Stm32FocUseAdc2.Value)
        {
            Symbols.Stm32Adc2.Value = true;
            if (Symbols.ArchChipStm32f7.Value || Symbols.Stm32HaveIpAdcM3m4V1.Value)
            {
                Symbols.Stm32Adc2Scan.Value = true;
            }
            Symbols.Stm32Adc2Jextsel.Value = true;
        }

        Stm32FocUseAdc3 = this.Config<bool>("STM32_FOC_USE_ADC3");
        if (Symbols.Stm32FocUseAdc3.Value)
        {
            Symbols.Stm32Adc3.Value = true;
            if (Symbols.ArchChipStm32f7.Value || Symbols.Stm32HaveIpAdcM3m4V1.Value)
            {
                Symbols.Stm32Adc3Scan.Value = true;
            }
            Symbols.Stm32Adc3Jextsel.Value = true;
        }

        if (Symbols.Stm32Foc.Value)
        {
            SelectedFocAdcTriggerSelection = this.Choice<FocAdcTriggerSelection>(choice =>
            {
                choice.Prompt("FOC ADC trigger selection");
                choice.Default(FocAdcTriggerSelection.Trgo);

                choice.Option(FocAdcTriggerSelection.Ccr4, "STM32_FOC_ADC_CCR4", "FOC uses CCR4 as ADC trigger")
                    .Help("This option uses the software frequency prescaler and is\nnot possible for 4-phase output.");

                if (Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32f7.Value || Symbols.Stm32HaveIpAdcM3m4V1.Value && !Symbols.Stm32FocFoc1.Value)
                {
                    choice.Option(FocAdcTriggerSelection.Trgo, "STM32_FOC_ADC_TRGO", "FOC uses TRGO as ADC trigger")
                        .Help("This option allows you to use higher PWM frequency and works for 4-phase output.\nIt is not possible for ADC IPv1 if FOC1 enabled (no T8TRGO in JEXTSEL).");
                    if (choice.Is(FocAdcTriggerSelection.Trgo))
                    {
                        Symbols.Stm32PwmTrgo.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32FocFoc0.Value)
        {
            SelectedFoc0DeviceAdcSelection = this.Choice<Foc0DeviceAdcSelection>(choice =>
            {
                choice.Prompt("FOC0 device ADC selection");
                choice.Default(Foc0DeviceAdcSelection.Adc1);

                if (Symbols.Stm32HaveAdc1.Value)
                {
                    choice.Option(Foc0DeviceAdcSelection.Adc1, "STM32_FOC_FOC0_ADC1", "FOC0 uses ADC1");
                    if (choice.Is(Foc0DeviceAdcSelection.Adc1))
                    {
                        Symbols.Stm32FocUseAdc1.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc2.Value)
                {
                    choice.Option(Foc0DeviceAdcSelection.Adc2, "STM32_FOC_FOC0_ADC2", "FOC0 uses ADC2");
                    if (choice.Is(Foc0DeviceAdcSelection.Adc2))
                    {
                        Symbols.Stm32FocUseAdc2.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc3.Value)
                {
                    choice.Option(Foc0DeviceAdcSelection.Adc3, "STM32_FOC_FOC0_ADC3", "FOC0 uses ADC3");
                    if (choice.Is(Foc0DeviceAdcSelection.Adc3))
                    {
                        Symbols.Stm32FocUseAdc3.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc4.Value)
                {
                    choice.Option(Foc0DeviceAdcSelection.Adc4, "STM32_FOC_FOC0_ADC4", "FOC0 uses ADC4");
                    if (choice.Is(Foc0DeviceAdcSelection.Adc4))
                    {
                        Symbols.Stm32FocUseAdc4.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32FocFoc1.Value)
        {
            SelectedFoc1DeviceAdcSelection = this.Choice<Foc1DeviceAdcSelection>(choice =>
            {
                choice.Prompt("FOC1 device ADC selection");
                choice.Default(Foc1DeviceAdcSelection.Adc2);

                if (Symbols.Stm32HaveAdc1.Value)
                {
                    choice.Option(Foc1DeviceAdcSelection.Adc1, "STM32_FOC_FOC1_ADC1", "FOC1 uses ADC1");
                    if (choice.Is(Foc1DeviceAdcSelection.Adc1))
                    {
                        Symbols.Stm32FocUseAdc1.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc2.Value)
                {
                    choice.Option(Foc1DeviceAdcSelection.Adc2, "STM32_FOC_FOC1_ADC2", "FOC1 uses ADC2");
                    if (choice.Is(Foc1DeviceAdcSelection.Adc2))
                    {
                        Symbols.Stm32FocUseAdc2.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc3.Value)
                {
                    choice.Option(Foc1DeviceAdcSelection.Adc3, "STM32_FOC_FOC1_ADC3", "FOC1 uses ADC3");
                    if (choice.Is(Foc1DeviceAdcSelection.Adc3))
                    {
                        Symbols.Stm32FocUseAdc3.Value = true;
                    }
                }

                if (Symbols.Stm32HaveAdc4.Value)
                {
                    choice.Option(Foc1DeviceAdcSelection.Adc4, "STM32_FOC_FOC1_ADC4", "FOC1 uses ADC4");
                    if (choice.Is(Foc1DeviceAdcSelection.Adc4))
                    {
                        Symbols.Stm32FocUseAdc4.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32HaveCommonFoc.Value || Symbols.ArchChipStm32f7.Value)
        {
            Stm32Foc = this.Config<bool>("STM32_FOC", isMenu: true)
                .Prompt("STM32 lower-half FOC support");
            if (Symbols.Stm32Foc.Value)
            {
                Symbols.ArchIrqprio.Value = true;
                Symbols.Stm32Adc.Value = true;
                Symbols.Stm32PwmMultichan.Value = true;
                Symbols.Stm32PwmLlOps.Value = true;
                Symbols.Stm32AdcLlOps.Value = true;
                Symbols.Stm32AdcChangeSampletime.Value = true;
                Symbols.Stm32AdcNoStartupConv.Value = true;
            }
        }

        if (Stm32Foc.Value && Symbols.Stm32HaveTim1.Value)
        {
            Stm32FocFoc0 = this.Config<bool>("STM32_FOC_FOC0")
                .Prompt("FOC0 device (TIM1 for PWM modulation)")
                .Help("Enable support for FOC0 device that uses TIM1 for PWM modulation");
            if (Symbols.Stm32FocFoc0.Value)
            {
                Symbols.Stm32FocUseTim1.Value = true;
            }
        }

        if (Stm32Foc.Value && Symbols.Stm32HaveTim8.Value)
        {
            Stm32FocFoc1 = this.Config<bool>("STM32_FOC_FOC1")
                .Prompt("FOC1 device (TIM8 for PWM modulation)")
                .Help("Enable support for FOC1 device that uses TIM8 for PWM modulation");
            if (Symbols.Stm32FocFoc1.Value)
            {
                Symbols.Stm32FocUseTim8.Value = true;
            }
        }

        if (Stm32Foc.Value)
        {
            Stm32FocHasPwmComplementary = this.Config<bool>("STM32_FOC_HAS_PWM_COMPLEMENTARY")
                .Prompt("FOC PWM has complementary outputs")
                .Help("Enable complementary outputs for the FOC PWM (sometimes called 6-PWM mode)");
        }

        if (Stm32Foc.Value)
        {
            Stm32FocUseAdc4 = this.Config<bool>("STM32_FOC_USE_ADC4")
                .Default(false);
            if (Symbols.Stm32FocUseAdc4.Value)
            {
                Symbols.Stm32Adc4.Value = true;
                Symbols.Stm32Adc3Jextsel.Value = true;
            }

            if (Stm32FocHaveAdcChan0Workaround.Value)
            {
                Stm32FocG4Adcchan0Workaround = this.Config<bool>("STM32_FOC_G4_ADCCHAN0_WORKAROUND")
                    .Prompt("FOC G4 ADC channel 0 unwanted conversion workaround")
                    .Default(false)
                    .Help("Some STM32G4 family chips have an issue that causes unwanted ADC channel 0\nconversion when a regular conversion is interrupted by an injected conversion.\nThis FOC implementation uses injected conversion to sample phase currents\nand allows user to use regular conversion as an auxiliary analog conversion.\nIn this case, there is a certain probability that regular conversion will be\ninterrupted by an injected conversion that will lead to an incorrect reading\nof phase currents.\n\nThis workaround inserts a dummy conversion at the beginning of the injected\nsequence. For more details look at the chip errata documents.");
            }
        }
    }
}
