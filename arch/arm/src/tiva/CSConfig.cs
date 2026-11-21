using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tiva;

internal sealed class TivaMenu : Menu
{
    public enum TivaStellarisChipSelection { Lm3s6918, Lm3s9b92, Lm3s9b96, Lm3s6432, Lm3s6965, Lm3s8962, Lm4f120, Tm4c123ah6pm, Tm4c123gh6zrb, Tm4c123gh6pm, Tm4c123gh6pz, Tm4c123gh6pge, Tm4c1294ncpdt, Tm4c129encpdt, Tm4c129enczad, Tm4c129xnczad, Cc1310, Cc1312r1, Cc1352r1 }
    public enum CC13xxChipVersion { V1, V2 }
    public Choice<TivaStellarisChipSelection> SelectedTivaStellarisChipSelection { get; private set; } = null!;
    public Choice<CC13xxChipVersion> SelectedCC13xxChipVersion { get; private set; } = null!;
    public Config<bool> ArchChipLm3s { get; private set; } = null!;
    public Config<bool> ArchChipLm4f { get; private set; } = null!;
    public Config<bool> ArchChipTm4c123 { get; private set; } = null!;
    public Config<bool> ArchChipTm4c129 { get; private set; } = null!;
    public Config<bool> ArchChipTm4c { get; private set; } = null!;
    public Config<bool> ArchChipCc13x0 { get; private set; } = null!;
    public Config<bool> ArchChipCc13x2 { get; private set; } = null!;
    public Config<bool> ArchChipCc26x2 { get; private set; } = null!;
    public Config<bool> LmReva2 { get; private set; } = null!;
    public TivaStellarisPeripheralSupportMenu StellarisPeripheralSupport { get; private set; } = null!;
    public Config<bool> TivaRamvbar { get; private set; } = null!;
    public TivaEnableGpioInterruptsMenu EnableGpioInterrupts { get; private set; } = null!;
    public TivaI2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public TivaTimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public TivaAdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public TivaCanDriverConfigurationMenu CanDriverConfiguration { get; private set; } = null!;
    public Config<bool> TivaWithQemu { get; private set; } = null!;
    public TivaStellarisEthernetConfigurationMenu StellarisEthernetConfiguration { get; private set; } = null!;
    public TivaEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Config<bool> TivaBoardmac { get; private set; } = null!;
    public TivaStellarisSsiConfigurationMenu StellarisSsiConfiguration { get; private set; } = null!;
    public TivaStellarisInternalFlashDriverConfigurationMenu StellarisInternalFlashDriverConfiguration { get; private set; } = null!;

    internal TivaMenu()
    {
        this.Comment("Tiva/Stellaris Configuration Options");

        if (Symbols.ArchChipLm.Value || Symbols.ArchChipTiva.Value || Symbols.ArchChipSimplelink.Value)
        {
            SelectedTivaStellarisChipSelection = this.Choice<TivaStellarisChipSelection>(choice =>
            {
                choice.Prompt("Tiva/Stellaris Chip Selection");
                choice.Default(TivaStellarisChipSelection.Lm3s6965);

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s6918, "ARCH_CHIP_LM3S6918", "LM3S6918");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s6918))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveI2c1.Value = true;
                        Symbols.TivaHaveSsi1.Value = true;
                        Symbols.TivaHaveTimer3.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s9b92, "ARCH_CHIP_LM3S9B92", "LM3S9B92");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s9b92))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveUart3.Value = true;
                        Symbols.TivaHaveI2c1.Value = true;
                        Symbols.TivaHaveSsi1.Value = true;
                        Symbols.TivaHaveTimer3.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s9b96, "ARCH_CHIP_LM3S9B96", "LM3S9B96");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s9b96))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveUart3.Value = true;
                        Symbols.TivaHaveI2c1.Value = true;
                        Symbols.TivaHaveSsi1.Value = true;
                        Symbols.TivaHaveTimer3.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s6432, "ARCH_CHIP_LM3S6432", "LM3S6432");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s6432))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s6965, "ARCH_CHIP_LM3S6965", "LM3S6965");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s6965))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveUart3.Value = true;
                        Symbols.TivaHaveI2c1.Value = true;
                        Symbols.TivaHaveTimer3.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm3s8962, "ARCH_CHIP_LM3S8962", "LM3S8962");
                    if (choice.Is(TivaStellarisChipSelection.Lm3s8962))
                    {
                        Symbols.ArchCortexm3.Value = true;
                        Symbols.ArchChipLm3s.Value = true;
                        Symbols.TivaHaveUart3.Value = true;
                        Symbols.TivaHaveI2c1.Value = true;
                        Symbols.TivaHaveTimer3.Value = true;
                        Symbols.TivaHaveTimer4.Value = true;
                        Symbols.TivaHaveTimer5.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                    }
                }

                if (Symbols.ArchChipLm.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Lm4f120, "ARCH_CHIP_LM4F120", "LM4F120");
                    if (choice.Is(TivaStellarisChipSelection.Lm4f120))
                    {
                        Symbols.ArchCortexm4.Value = true;
                        Symbols.ArchChipLm4f.Value = true;
                        Symbols.ArchHaveFpu.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c123ah6pm, "ARCH_CHIP_TM4C123AH6PM", "TM4C123AH6PM");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c123ah6pm))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c123.Value = true;
                        Symbols.TivaHaveGpioaIrqs.Value = true;
                        Symbols.TivaHaveGpiobIrqs.Value = true;
                        Symbols.TivaHaveGpiocIrqs.Value = true;
                        Symbols.TivaHaveGpiodIrqs.Value = true;
                        Symbols.TivaHaveGpioeIrqs.Value = true;
                        Symbols.TivaHaveGpiofIrqs.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveEeprom.Value = true;
                        Symbols.TivaHaveI2c4.Value = true;
                        Symbols.TivaHaveI2c5.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                        Symbols.TivaHaveQei1.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c123gh6zrb, "ARCH_CHIP_TM4C123GH6ZRB", "TM4C123GH6ZRB");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c123gh6zrb))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c123.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveGpioqIrqs.Value = true;
                        Symbols.TivaHaveI2c4.Value = true;
                        Symbols.TivaHaveI2c5.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                        Symbols.TivaHaveQei1.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c123gh6pm, "ARCH_CHIP_TM4C123GH6PM", "TM4C123GH6PM");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c123gh6pm))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c123.Value = true;
                        Symbols.TivaHaveGpioaIrqs.Value = true;
                        Symbols.TivaHaveGpiobIrqs.Value = true;
                        Symbols.TivaHaveGpiocIrqs.Value = true;
                        Symbols.TivaHaveGpiodIrqs.Value = true;
                        Symbols.TivaHaveGpioeIrqs.Value = true;
                        Symbols.TivaHaveGpiofIrqs.Value = true;
                        Symbols.TivaHaveAdc0.Value = true;
                        Symbols.TivaHaveAdc1.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                        Symbols.TivaHaveQei1.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c123gh6pz, "ARCH_CHIP_TM4C123GH6PZ", "TM4C123GH6PZ");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c123gh6pz))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c123.Value = true;
                        Symbols.TivaHaveGpioaIrqs.Value = true;
                        Symbols.TivaHaveGpiobIrqs.Value = true;
                        Symbols.TivaHaveGpiocIrqs.Value = true;
                        Symbols.TivaHaveGpiodIrqs.Value = true;
                        Symbols.TivaHaveGpioeIrqs.Value = true;
                        Symbols.TivaHaveGpiofIrqs.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveAdc0.Value = true;
                        Symbols.TivaHaveAdc1.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                        Symbols.TivaHaveQei1.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c123gh6pge, "ARCH_CHIP_TM4C123GH6PGE", "TM4C123GH6PGE");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c123gh6pge))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c123.Value = true;
                        Symbols.TivaHaveGpioaIrqs.Value = true;
                        Symbols.TivaHaveGpiobIrqs.Value = true;
                        Symbols.TivaHaveGpiocIrqs.Value = true;
                        Symbols.TivaHaveGpiodIrqs.Value = true;
                        Symbols.TivaHaveGpioeIrqs.Value = true;
                        Symbols.TivaHaveGpiofIrqs.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveGpiolIrqs.Value = true;
                        Symbols.TivaHaveGpiomIrqs.Value = true;
                        Symbols.TivaHaveGpionIrqs.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveAdc0.Value = true;
                        Symbols.TivaHaveAdc1.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                        Symbols.TivaHaveQei1.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c1294ncpdt, "ARCH_CHIP_TM4C1294NCPDT", "TM4C1294NCPDT");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c1294ncpdt))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c129.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveEeprom.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveGpiolIrqs.Value = true;
                        Symbols.TivaHaveGpiomIrqs.Value = true;
                        Symbols.TivaHaveGpionIrqs.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveGpioqIrqs.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c129encpdt, "ARCH_CHIP_TM4C129ENCPDT", "TM4C129ENCPDT");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c129encpdt))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c129.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveEeprom.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveGpiolIrqs.Value = true;
                        Symbols.TivaHaveGpiomIrqs.Value = true;
                        Symbols.TivaHaveGpionIrqs.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveGpioqIrqs.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c129enczad, "ARCH_CHIP_TM4C129ENCZAD", "TM4C129ENCZAD");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c129enczad))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c129.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveEeprom.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveGpiolIrqs.Value = true;
                        Symbols.TivaHaveGpiomIrqs.Value = true;
                        Symbols.TivaHaveGpionIrqs.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveGpioqIrqs.Value = true;
                        Symbols.TivaHaveGpiorIrqs.Value = true;
                        Symbols.TivaHaveGpiosIrqs.Value = true;
                        Symbols.TivaHaveGpiotIrqs.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                    }
                }

                if (Symbols.ArchChipTiva.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Tm4c129xnczad, "ARCH_CHIP_TM4C129XNCZAD", "TM4C129XNCZAD");
                    if (choice.Is(TivaStellarisChipSelection.Tm4c129xnczad))
                    {
                        Symbols.ArchChipTm4c.Value = true;
                        Symbols.ArchChipTm4c129.Value = true;
                        Symbols.TivaHaveEthernet.Value = true;
                        Symbols.TivaHaveGpiogIrqs.Value = true;
                        Symbols.TivaHaveGpiohIrqs.Value = true;
                        Symbols.TivaHaveGpiojIrqs.Value = true;
                        Symbols.TivaHaveGpiokIrqs.Value = true;
                        Symbols.TivaHaveGpiolIrqs.Value = true;
                        Symbols.TivaHaveGpiomIrqs.Value = true;
                        Symbols.TivaHaveGpionIrqs.Value = true;
                        Symbols.TivaHaveGpiopIrqs.Value = true;
                        Symbols.TivaHaveGpioqIrqs.Value = true;
                        Symbols.TivaHaveGpiorIrqs.Value = true;
                        Symbols.TivaHaveGpiosIrqs.Value = true;
                        Symbols.TivaHaveGpiotIrqs.Value = true;
                        Symbols.TivaHaveCan1.Value = true;
                        Symbols.TivaHaveQei0.Value = true;
                    }
                }

                if (Symbols.ArchChipSimplelink.Value || Symbols.Experimental.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Cc1310, "ARCH_CHIP_CC1310", "CC1310 SimpleLink");
                    if (choice.Is(TivaStellarisChipSelection.Cc1310))
                    {
                        Symbols.ArchChipCc13x0.Value = true;
                    }
                }

                if (Symbols.ArchChipSimplelink.Value || Symbols.Experimental.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Cc1312r1, "ARCH_CHIP_CC1312R1", "CC1312R1 SimpleLink");
                    if (choice.Is(TivaStellarisChipSelection.Cc1312r1))
                    {
                        Symbols.ArchChipCc13x2.Value = true;
                    }
                }

                if (Symbols.ArchChipSimplelink.Value || Symbols.Experimental.Value)
                {
                    choice.Option(TivaStellarisChipSelection.Cc1352r1, "ARCH_CHIP_CC1352R1", "CC1352R1 SimpleLink");
                    if (choice.Is(TivaStellarisChipSelection.Cc1352r1))
                    {
                        Symbols.ArchChipCc13x2.Value = true;
                    }
                }
            });
        }

        if (Symbols.ArchChipCc13x0.Value || Symbols.ArchChipCc13x2.Value)
        {
            SelectedCC13xxChipVersion = this.Choice<CC13xxChipVersion>(choice =>
            {
                choice.Prompt("CC13xx Chip Version");
                choice.Default(CC13xxChipVersion.V1);

                if (Symbols.ArchChipCc13x2.Value)
                {
                    choice.Option(CC13xxChipVersion.V1, "ARCH_CHIP_CC13XX_V1", "Version 1");
                }

                choice.Option(CC13xxChipVersion.V2, "ARCH_CHIP_CC13XX_V2", "Version 2");
            });
        }

        ArchChipLm3s = this.Config<bool>("ARCH_CHIP_LM3S");
        if (Symbols.ArchChipLm3s.Value)
        {
            Symbols.TivaHaveGpioaIrqs.Value = true;
            Symbols.TivaHaveGpiobIrqs.Value = true;
            Symbols.TivaHaveGpiocIrqs.Value = true;
            Symbols.TivaHaveGpiodIrqs.Value = true;
            Symbols.TivaHaveGpioeIrqs.Value = true;
            Symbols.TivaHaveGpiofIrqs.Value = true;
            Symbols.TivaHaveGpiogIrqs.Value = true;
            Symbols.TivaHaveSsi0.Value = true;
            Symbols.TivaHaveUart1.Value = true;
            Symbols.TivaHaveUart2.Value = true;
            Symbols.TivaHaveUart3.Value = true;
        }

        ArchChipLm4f = this.Config<bool>("ARCH_CHIP_LM4F");
        if (Symbols.ArchChipLm4f.Value)
        {
            Symbols.TivaHaveGpioaIrqs.Value = true;
            Symbols.TivaHaveGpiobIrqs.Value = true;
            Symbols.TivaHaveGpiocIrqs.Value = true;
            Symbols.TivaHaveGpiodIrqs.Value = true;
            Symbols.TivaHaveGpioeIrqs.Value = true;
            Symbols.TivaHaveGpiofIrqs.Value = true;
            Symbols.TivaHaveGpiogIrqs.Value = true;
            Symbols.TivaHaveGpiohIrqs.Value = true;
            Symbols.TivaHaveI2c1.Value = true;
            Symbols.TivaHaveI2c2.Value = true;
            Symbols.TivaHaveI2c3.Value = true;
            Symbols.TivaHaveUart1.Value = true;
            Symbols.TivaHaveUart2.Value = true;
            Symbols.TivaHaveUart3.Value = true;
            Symbols.TivaHaveUart4.Value = true;
            Symbols.TivaHaveUart5.Value = true;
            Symbols.TivaHaveUart6.Value = true;
            Symbols.TivaHaveUart7.Value = true;
            Symbols.TivaHaveSsi0.Value = true;
            Symbols.TivaHaveSsi1.Value = true;
            Symbols.TivaHaveSsi2.Value = true;
            Symbols.TivaHaveSsi3.Value = true;
            Symbols.TivaHaveTimer3.Value = true;
            Symbols.TivaHaveTimer4.Value = true;
            Symbols.TivaHaveTimer5.Value = true;
        }

        ArchChipTm4c123 = this.Config<bool>("ARCH_CHIP_TM4C123");

        ArchChipTm4c129 = this.Config<bool>("ARCH_CHIP_TM4C129");
        if (Symbols.ArchChipTm4c129.Value)
        {
            Symbols.TivaHaveI2c4.Value = true;
            Symbols.TivaHaveI2c5.Value = true;
            Symbols.TivaHaveI2c6.Value = true;
            Symbols.TivaHaveI2c7.Value = true;
            Symbols.TivaHaveI2c8.Value = true;
            Symbols.TivaHaveI2c9.Value = true;
            Symbols.TivaHaveTimer6.Value = true;
            Symbols.TivaHaveTimer7.Value = true;
            Symbols.TivaHaveUart1.Value = true;
            Symbols.TivaHaveUart2.Value = true;
            Symbols.TivaHaveUart3.Value = true;
        }

        ArchChipTm4c = this.Config<bool>("ARCH_CHIP_TM4C");
        if (Symbols.ArchChipTm4c.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.TivaHaveAdc0.Value = true;
            Symbols.TivaHaveAdc1.Value = true;
            Symbols.TivaHaveCan0.Value = true;
            Symbols.TivaHaveI2c1.Value = true;
            Symbols.TivaHaveI2c2.Value = true;
            Symbols.TivaHaveI2c3.Value = true;
            Symbols.TivaHaveSsi0.Value = true;
            Symbols.TivaHaveSsi1.Value = true;
            Symbols.TivaHaveSsi2.Value = true;
            Symbols.TivaHaveSsi3.Value = true;
            Symbols.TivaHaveTimer0.Value = true;
            Symbols.TivaHaveTimer1.Value = true;
            Symbols.TivaHaveTimer2.Value = true;
            Symbols.TivaHaveTimer3.Value = true;
            Symbols.TivaHaveTimer4.Value = true;
            Symbols.TivaHaveTimer5.Value = true;
            Symbols.TivaHaveUart1.Value = true;
            Symbols.TivaHaveUart2.Value = true;
            Symbols.TivaHaveUart3.Value = true;
            Symbols.TivaHaveUart4.Value = true;
            Symbols.TivaHaveUart5.Value = true;
            Symbols.TivaHaveUart6.Value = true;
            Symbols.TivaHaveUart7.Value = true;
        }

        ArchChipCc13x0 = this.Config<bool>("ARCH_CHIP_CC13X0");
        if (Symbols.ArchChipCc13x0.Value)
        {
            Symbols.ArchCortexm3.Value = true;
            Symbols.TivaHaveAdc0.Value = true;
            Symbols.TivaHaveSsi0.Value = true;
            Symbols.TivaHaveSsi1.Value = true;
            Symbols.TivaHaveTimer0.Value = true;
            Symbols.TivaHaveTimer1.Value = true;
            Symbols.TivaHaveTimer2.Value = true;
            Symbols.TivaHaveTimer3.Value = true;
        }

        ArchChipCc13x2 = this.Config<bool>("ARCH_CHIP_CC13X2");
        if (Symbols.ArchChipCc13x2.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.TivaHaveAdc0.Value = true;
            Symbols.TivaHaveI2c1.Value = true;
            Symbols.TivaHaveSsi0.Value = true;
            Symbols.TivaHaveSsi1.Value = true;
            Symbols.TivaHaveTimer0.Value = true;
            Symbols.TivaHaveTimer1.Value = true;
            Symbols.TivaHaveTimer2.Value = true;
            Symbols.TivaHaveTimer3.Value = true;
            Symbols.TivaHaveUart1.Value = true;
        }

        ArchChipCc26x2 = this.Config<bool>("ARCH_CHIP_CC26X2");

        if (Symbols.ArchChipLm.Value)
        {
            LmReva2 = this.Config<bool>("LM_REVA2")
                .Prompt("Rev A2")
                .Default(false)
                .Help("Some early silicon returned an increase LDO voltage or 2.75V to work\naround a PLL bug");
        }

        StellarisPeripheralSupport = this.Add(new TivaStellarisPeripheralSupportMenu());

        TivaRamvbar = this.Config<bool>("TIVA_RAMVBAR")
            .Prompt("Set VBAR")
            .Default(false)
            .Help("Set the ARM VBAR register to position interrupt vectors at the\nbeginning of RAM (vs the beginning of FLASH).  The beginning of RAM\nis that address defined by CONFIG_RAM_START.");

        EnableGpioInterrupts = this.Add(new TivaEnableGpioInterruptsMenu());

        if (Symbols.TivaI2c.Value)
        {
            I2cConfiguration = this.Add(new TivaI2cConfigurationMenu());
        }

        if (Symbols.TivaTimer.Value)
        {
            TimerConfiguration = this.Add(new TivaTimerConfigurationMenu());
        }

        if (Symbols.TivaAdc.Value)
        {
            AdcConfiguration = this.Add(new TivaAdcConfigurationMenu());
        }

        if (Symbols.TivaCan.Value)
        {
            CanDriverConfiguration = this.Add(new TivaCanDriverConfigurationMenu());
        }

        TivaWithQemu = this.Config<bool>("TIVA_WITH_QEMU")
            .Prompt("Run with qemu")
            .Default(false);

        if (Symbols.TivaEthernet.Value)
        {
            if (ArchChipLm3s.Value)
            {
                StellarisEthernetConfiguration = this.Add(new TivaStellarisEthernetConfigurationMenu());
            }

            if (ArchChipTm4c.Value)
            {
                EthernetConfiguration = this.Add(new TivaEthernetConfigurationMenu());
            }

            TivaBoardmac = this.Config<bool>("TIVA_BOARDMAC")
                .Prompt("Board MAC")
                .Default(false)
                .Help("If the board-specific logic can provide a MAC address (via\ntiva_ethernetmac()), then this should be selected.");
        }

        if (Symbols.TivaSsi.Value)
        {
            StellarisSsiConfiguration = this.Add(new TivaStellarisSsiConfigurationMenu());
        }

        if (Symbols.TivaFlash.Value)
        {
            StellarisInternalFlashDriverConfiguration = this.Add(new TivaStellarisInternalFlashDriverConfigurationMenu());
        }
    }
}

internal sealed class TivaStellarisPeripheralSupportMenu : Menu
{
    public enum Uart0DriverConfiguration { Uart0None, Uart0, Uart0Hciuart }
    public enum Uart1DriverConfiguration { Uart1None, Uart1, Uart1Hciuart }
    public enum Uart2DriverConfiguration { Uart2None, Uart2, Uart2Hciuart }
    public enum Uart3DriverConfiguration { Uart3None, Uart3, Uart3Hciuart }
    public enum Uart4DriverConfiguration { Uart4None, Uart4, Uart4Hciuart }
    public enum Uart5DriverConfiguration { Uart5None, Uart5, Uart5Hciuart }
    public enum Uart6DriverConfiguration { Uart6None, Uart6, Uart6Hciuart }
    public enum Uart7DriverConfiguration { Uart7None, Uart7, Uart7Hciuart }
    public Config<bool> TivaAdc { get; private set; } = null!;
    public Config<bool> TivaHaveAdc0 { get; private set; } = null!;
    public Config<bool> TivaHaveAdc1 { get; private set; } = null!;
    public Config<bool> TivaCan { get; private set; } = null!;
    public Config<bool> TivaHaveCan0 { get; private set; } = null!;
    public Config<bool> TivaHaveCan1 { get; private set; } = null!;
    public Config<bool> TivaQei { get; private set; } = null!;
    public Config<bool> TivaHaveQei0 { get; private set; } = null!;
    public Config<bool> TivaHaveQei1 { get; private set; } = null!;
    public Config<bool> TivaI2c { get; private set; } = null!;
    public Config<bool> TivaHaveI2c1 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c2 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c3 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c4 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c5 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c6 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c7 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c8 { get; private set; } = null!;
    public Config<bool> TivaHaveI2c9 { get; private set; } = null!;
    public Config<bool> TivaHaveUart1 { get; private set; } = null!;
    public Config<bool> TivaHaveUart2 { get; private set; } = null!;
    public Config<bool> TivaHaveUart3 { get; private set; } = null!;
    public Config<bool> TivaHaveUart4 { get; private set; } = null!;
    public Config<bool> TivaHaveUart5 { get; private set; } = null!;
    public Config<bool> TivaHaveUart6 { get; private set; } = null!;
    public Config<bool> TivaHaveUart7 { get; private set; } = null!;
    public Config<bool> TivaHaveSsi0 { get; private set; } = null!;
    public Config<bool> TivaHaveSsi1 { get; private set; } = null!;
    public Config<bool> TivaHaveSsi2 { get; private set; } = null!;
    public Config<bool> TivaHaveSsi3 { get; private set; } = null!;
    public Config<bool> TivaHaveEeprom { get; private set; } = null!;
    public Config<bool> TivaHaveEthernet { get; private set; } = null!;
    public Config<bool> TivaHaveTimer0 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer1 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer2 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer3 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer4 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer5 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer6 { get; private set; } = null!;
    public Config<bool> TivaHaveTimer7 { get; private set; } = null!;
    public Config<bool> TivaSsi { get; private set; } = null!;
    public Config<bool> TivaTimer { get; private set; } = null!;
    public Config<bool> TivaPwm { get; private set; } = null!;
    public Config<bool> TivaPulsecount { get; private set; } = null!;
    public Config<bool> TivaAdc0 { get; private set; } = null!;
    public Config<bool> TivaAdc1 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan0 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan1 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan2 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan3 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan4 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan5 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan6 { get; private set; } = null!;
    public Config<bool> TivaPulsecount0Chan7 { get; private set; } = null!;
    public Config<bool> TivaCan0 { get; private set; } = null!;
    public Config<bool> TivaCan1 { get; private set; } = null!;
    public Config<bool> TivaQei0 { get; private set; } = null!;
    public Config<bool> TivaQei1 { get; private set; } = null!;
    public Config<bool> TivaI2c0 { get; private set; } = null!;
    public Config<bool> TivaI2c1 { get; private set; } = null!;
    public Config<bool> TivaI2c2 { get; private set; } = null!;
    public Config<bool> TivaI2c3 { get; private set; } = null!;
    public Config<bool> TivaI2c4 { get; private set; } = null!;
    public Config<bool> TivaI2c5 { get; private set; } = null!;
    public Config<bool> TivaI2c6 { get; private set; } = null!;
    public Config<bool> TivaI2c7 { get; private set; } = null!;
    public Config<bool> TivaI2c8 { get; private set; } = null!;
    public Config<bool> TivaI2c9 { get; private set; } = null!;
    public Config<bool> TivaHciuart { get; private set; } = null!;
    public Choice<Uart0DriverConfiguration> SelectedUart0DriverConfiguration { get; private set; } = null!;
    public Config<bool> TivaCc26x2Powerlib { get; private set; } = null!;
    public Config<int> TivaHciuart0Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart0Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart0Baud { get; private set; } = null!;
    public Choice<Uart1DriverConfiguration> SelectedUart1DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart1Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart1Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart1Baud { get; private set; } = null!;
    public Choice<Uart2DriverConfiguration> SelectedUart2DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart2Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart2Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart2Baud { get; private set; } = null!;
    public Choice<Uart3DriverConfiguration> SelectedUart3DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart3Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart3Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart3Baud { get; private set; } = null!;
    public Choice<Uart4DriverConfiguration> SelectedUart4DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart4Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart4Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart4Baud { get; private set; } = null!;
    public Choice<Uart5DriverConfiguration> SelectedUart5DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart5Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart5Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart5Baud { get; private set; } = null!;
    public Choice<Uart6DriverConfiguration> SelectedUart6DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart6Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart6Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart6Baud { get; private set; } = null!;
    public Choice<Uart7DriverConfiguration> SelectedUart7DriverConfiguration { get; private set; } = null!;
    public Config<int> TivaHciuart7Rxbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart7Txbufsize { get; private set; } = null!;
    public Config<int> TivaHciuart7Baud { get; private set; } = null!;
    public TivaHciUartDriverConfigurationMenu HciUartDriverConfiguration { get; private set; } = null!;
    public Config<bool> TivaUartBreaks { get; private set; } = null!;
    public Config<bool> TivaSsi0 { get; private set; } = null!;
    public Config<bool> TivaSsi1 { get; private set; } = null!;
    public Config<bool> TivaSsi2 { get; private set; } = null!;
    public Config<bool> TivaSsi3 { get; private set; } = null!;
    public Config<bool> TivaTimer0 { get; private set; } = null!;
    public Config<bool> TivaTimer1 { get; private set; } = null!;
    public Config<bool> TivaTimer2 { get; private set; } = null!;
    public Config<bool> TivaTimer3 { get; private set; } = null!;
    public Config<bool> TivaTimer4 { get; private set; } = null!;
    public Config<bool> TivaTimer5 { get; private set; } = null!;
    public Config<bool> TivaTimer6 { get; private set; } = null!;
    public Config<bool> TivaTimer7 { get; private set; } = null!;
    public Config<bool> TivaEthernet { get; private set; } = null!;
    public Config<bool> TivaFlash { get; private set; } = null!;
    public Config<bool> TivaEeprom { get; private set; } = null!;

    internal TivaStellarisPeripheralSupportMenu() : base("Tiva/Stellaris Peripheral Support")
    {
        TivaAdc = this.Config<bool>("TIVA_ADC")
            .Default(false);

        TivaHaveAdc0 = this.Config<bool>("TIVA_HAVE_ADC0")
            .Default(false);

        TivaHaveAdc1 = this.Config<bool>("TIVA_HAVE_ADC1")
            .Default(false);

        TivaCan = this.Config<bool>("TIVA_CAN")
            .Default(false);
        if (Symbols.TivaCan.Value)
        {
            Symbols.Can.Value = true;
            Symbols.CanTxready.Value = true;
            Symbols.CanUseRtr.Value = true;
        }

        TivaHaveCan0 = this.Config<bool>("TIVA_HAVE_CAN0")
            .Default(false);

        TivaHaveCan1 = this.Config<bool>("TIVA_HAVE_CAN1")
            .Default(false);

        TivaQei = this.Config<bool>("TIVA_QEI")
            .Default(false);

        TivaHaveQei0 = this.Config<bool>("TIVA_HAVE_QEI0")
            .Default(false);

        TivaHaveQei1 = this.Config<bool>("TIVA_HAVE_QEI1")
            .Default(false);

        TivaI2c = this.Config<bool>("TIVA_I2C")
            .Default(false);

        TivaHaveI2c1 = this.Config<bool>("TIVA_HAVE_I2C1")
            .Default(false);

        TivaHaveI2c2 = this.Config<bool>("TIVA_HAVE_I2C2")
            .Default(false);

        TivaHaveI2c3 = this.Config<bool>("TIVA_HAVE_I2C3")
            .Default(false);

        TivaHaveI2c4 = this.Config<bool>("TIVA_HAVE_I2C4")
            .Default(false);

        TivaHaveI2c5 = this.Config<bool>("TIVA_HAVE_I2C5")
            .Default(false);

        TivaHaveI2c6 = this.Config<bool>("TIVA_HAVE_I2C6")
            .Default(false);

        TivaHaveI2c7 = this.Config<bool>("TIVA_HAVE_I2C7")
            .Default(false);

        TivaHaveI2c8 = this.Config<bool>("TIVA_HAVE_I2C8")
            .Default(false);

        TivaHaveI2c9 = this.Config<bool>("TIVA_HAVE_I2C9")
            .Default(false);

        TivaHaveUart1 = this.Config<bool>("TIVA_HAVE_UART1")
            .Default(false);

        TivaHaveUart2 = this.Config<bool>("TIVA_HAVE_UART2")
            .Default(false);

        TivaHaveUart3 = this.Config<bool>("TIVA_HAVE_UART3")
            .Default(false);

        TivaHaveUart4 = this.Config<bool>("TIVA_HAVE_UART4")
            .Default(false);

        TivaHaveUart5 = this.Config<bool>("TIVA_HAVE_UART5")
            .Default(false);

        TivaHaveUart6 = this.Config<bool>("TIVA_HAVE_UART6")
            .Default(false);

        TivaHaveUart7 = this.Config<bool>("TIVA_HAVE_UART7")
            .Default(false);

        TivaHaveSsi0 = this.Config<bool>("TIVA_HAVE_SSI0")
            .Default(false);

        TivaHaveSsi1 = this.Config<bool>("TIVA_HAVE_SSI1")
            .Default(false);

        TivaHaveSsi2 = this.Config<bool>("TIVA_HAVE_SSI2")
            .Default(false);

        TivaHaveSsi3 = this.Config<bool>("TIVA_HAVE_SSI3")
            .Default(false);

        TivaHaveEeprom = this.Config<bool>("TIVA_HAVE_EEPROM")
            .Default(false);

        TivaHaveEthernet = this.Config<bool>("TIVA_HAVE_ETHERNET")
            .Default(false);

        TivaHaveTimer0 = this.Config<bool>("TIVA_HAVE_TIMER0")
            .Default(false);

        TivaHaveTimer1 = this.Config<bool>("TIVA_HAVE_TIMER1")
            .Default(false);

        TivaHaveTimer2 = this.Config<bool>("TIVA_HAVE_TIMER2")
            .Default(false);

        TivaHaveTimer3 = this.Config<bool>("TIVA_HAVE_TIMER3")
            .Default(false);

        TivaHaveTimer4 = this.Config<bool>("TIVA_HAVE_TIMER4")
            .Default(false);

        TivaHaveTimer5 = this.Config<bool>("TIVA_HAVE_TIMER5")
            .Default(false);

        TivaHaveTimer6 = this.Config<bool>("TIVA_HAVE_TIMER6")
            .Default(false);

        TivaHaveTimer7 = this.Config<bool>("TIVA_HAVE_TIMER7")
            .Default(false);

        TivaSsi = this.Config<bool>("TIVA_SSI")
            .Default(false);

        TivaTimer = this.Config<bool>("TIVA_TIMER")
            .Default(false);

        TivaPwm = this.Config<bool>("TIVA_PWM")
            .Default(false);

        TivaPulsecount = this.Config<bool>("TIVA_PULSECOUNT")
            .Prompt("PWM pulse count")
            .Default(false)
            .Help("Enables the Tiva PWM peripheral pulse count lower-half driver.");
        if (Symbols.TivaPulsecount.Value)
        {
            Symbols.ArchHavePulsecount.Value = true;
            Symbols.Pulsecount.Value = true;
        }

        TivaAdc0 = this.Config<bool>("TIVA_ADC0")
            .Prompt("ADC0")
            .Default(false);
        if (Symbols.TivaAdc0.Value)
        {
            Symbols.TivaAdc.Value = true;
        }

        if (TivaHaveAdc0.Value)
        {
            TivaAdc1 = this.Config<bool>("TIVA_ADC1")
                .Prompt("ADC1")
                .Default(false);
            if (Symbols.TivaAdc1.Value)
            {
                Symbols.TivaAdc.Value = true;
            }
        }

        if (TivaPulsecount.Value)
        {
            TivaPulsecount0Chan0 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN0")
                .Prompt("Pulse count 0 channel 0")
                .Default(false);

            TivaPulsecount0Chan1 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN1")
                .Prompt("Pulse count 0 channel 1")
                .Default(false);

            TivaPulsecount0Chan2 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN2")
                .Prompt("Pulse count 0 channel 2")
                .Default(false);

            TivaPulsecount0Chan3 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN3")
                .Prompt("Pulse count 0 channel 3")
                .Default(false);

            TivaPulsecount0Chan4 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN4")
                .Prompt("Pulse count 0 channel 4")
                .Default(false);

            TivaPulsecount0Chan5 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN5")
                .Prompt("Pulse count 0 channel 5")
                .Default(false);

            TivaPulsecount0Chan6 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN6")
                .Prompt("Pulse count 0 channel 6")
                .Default(false);

            TivaPulsecount0Chan7 = this.Config<bool>("TIVA_PULSECOUNT0_CHAN7")
                .Prompt("Pulse count 0 channel 7")
                .Default(false);
        }

        if (TivaHaveCan0.Value)
        {
            TivaCan0 = this.Config<bool>("TIVA_CAN0")
                .Prompt("CAN0")
                .Default(false);
            if (Symbols.TivaCan0.Value)
            {
                Symbols.TivaCan.Value = true;
            }
        }

        if (TivaHaveCan1.Value)
        {
            TivaCan1 = this.Config<bool>("TIVA_CAN1")
                .Prompt("CAN1")
                .Default(false);
            if (Symbols.TivaCan1.Value)
            {
                Symbols.TivaCan.Value = true;
            }
        }

        if (TivaHaveQei0.Value)
        {
            TivaQei0 = this.Config<bool>("TIVA_QEI0")
                .Prompt("QEI0")
                .Default(false);
            if (Symbols.TivaQei0.Value)
            {
                Symbols.TivaQei.Value = true;
            }
        }

        if (TivaHaveQei1.Value)
        {
            TivaQei1 = this.Config<bool>("TIVA_QEI1")
                .Prompt("QEI1")
                .Default(false);
            if (Symbols.TivaQei1.Value)
            {
                Symbols.TivaQei.Value = true;
            }
        }

        TivaI2c0 = this.Config<bool>("TIVA_I2C0")
            .Prompt("I2C0")
            .Default(false);
        if (Symbols.TivaI2c0.Value)
        {
            Symbols.TivaI2c.Value = true;
        }

        TivaI2c1 = this.Config<bool>("TIVA_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.TivaI2c1.Value)
        {
            Symbols.TivaI2c.Value = true;
        }

        if (TivaHaveI2c2.Value)
        {
            TivaI2c2 = this.Config<bool>("TIVA_I2C2")
                .Prompt("I2C2")
                .Default(false);
            if (Symbols.TivaI2c2.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c3.Value)
        {
            TivaI2c3 = this.Config<bool>("TIVA_I2C3")
                .Prompt("I2C3")
                .Default(false);
            if (Symbols.TivaI2c3.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c4.Value)
        {
            TivaI2c4 = this.Config<bool>("TIVA_I2C4")
                .Prompt("I2C4")
                .Default(false);
            if (Symbols.TivaI2c4.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c5.Value)
        {
            TivaI2c5 = this.Config<bool>("TIVA_I2C5")
                .Prompt("I2C5")
                .Default(false);
            if (Symbols.TivaI2c5.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c6.Value)
        {
            TivaI2c6 = this.Config<bool>("TIVA_I2C6")
                .Prompt("I2C6")
                .Default(false);
            if (Symbols.TivaI2c6.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c7.Value)
        {
            TivaI2c7 = this.Config<bool>("TIVA_I2C7")
                .Prompt("I2C7")
                .Default(false);
            if (Symbols.TivaI2c7.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c8.Value)
        {
            TivaI2c8 = this.Config<bool>("TIVA_I2C8")
                .Prompt("I2C8")
                .Default(false);
            if (Symbols.TivaI2c8.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        if (TivaHaveI2c9.Value)
        {
            TivaI2c9 = this.Config<bool>("TIVA_I2C9")
                .Prompt("I2C9")
                .Default(false);
            if (Symbols.TivaI2c9.Value)
            {
                Symbols.TivaI2c.Value = true;
            }
        }

        TivaHciuart = this.Config<bool>("TIVA_HCIUART")
            .Default(false);

        SelectedUart0DriverConfiguration = this.Choice<Uart0DriverConfiguration>(choice =>
        {
            choice.Prompt("UART0 Driver Configuration");
            choice.Default(Uart0DriverConfiguration.Uart0None);

            choice.Option(Uart0DriverConfiguration.Uart0None, "TIVA_UART0_NONE", "Not selected");

            choice.Option(Uart0DriverConfiguration.Uart0, "TIVA_UART0", "Standard serial driver");
            if (choice.Is(Uart0DriverConfiguration.Uart0))
            {
                Symbols.Uart0Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart0DriverConfiguration.Uart0Hciuart, "TIVA_UART0_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart0DriverConfiguration.Uart0Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (Symbols.ArchChipCc26x2.Value)
        {
            TivaCc26x2Powerlib = this.Config<bool>("TIVA_CC26X2_POWERLIB")
                .Prompt("CC26x2 Power Library")
                .Default(false);
        }

        if (SelectedUart0DriverConfiguration.Is(Uart0DriverConfiguration.Uart0Hciuart))
        {
            TivaHciuart0Rxbufsize = this.Config<int>("TIVA_HCIUART0_RXBUFSIZE")
                .Prompt("HCI UART0 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart0Txbufsize = this.Config<int>("TIVA_HCIUART0_TXBUFSIZE")
                .Prompt("HCI UART0 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart0Baud = this.Config<int>("TIVA_HCIUART0_BAUD")
                .Prompt("HCI UART0 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart1DriverConfiguration = this.Choice<Uart1DriverConfiguration>(choice =>
        {
            choice.Prompt("UART1 Driver Configuration");
            choice.Default(Uart1DriverConfiguration.Uart1None);

            choice.Option(Uart1DriverConfiguration.Uart1None, "TIVA_UART1_NONE", "Not selected");

            choice.Option(Uart1DriverConfiguration.Uart1, "TIVA_UART1", "Standard serial driver");
            if (choice.Is(Uart1DriverConfiguration.Uart1))
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart1DriverConfiguration.Uart1Hciuart, "TIVA_UART1_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart1DriverConfiguration.Uart1Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart1DriverConfiguration.Is(Uart1DriverConfiguration.Uart1Hciuart))
        {
            TivaHciuart1Rxbufsize = this.Config<int>("TIVA_HCIUART1_RXBUFSIZE")
                .Prompt("HCI UART1 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart1Txbufsize = this.Config<int>("TIVA_HCIUART1_TXBUFSIZE")
                .Prompt("HCI UART1 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart1Baud = this.Config<int>("TIVA_HCIUART1_BAUD")
                .Prompt("HCI UART1 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart2DriverConfiguration = this.Choice<Uart2DriverConfiguration>(choice =>
        {
            choice.Prompt("UART2 Driver Configuration");
            choice.Default(Uart2DriverConfiguration.Uart2None);

            choice.Option(Uart2DriverConfiguration.Uart2None, "TIVA_UART2_NONE", "Not selected");

            choice.Option(Uart2DriverConfiguration.Uart2, "TIVA_UART2", "Standard serial driver");
            if (choice.Is(Uart2DriverConfiguration.Uart2))
            {
                Symbols.Uart2Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart2DriverConfiguration.Uart2Hciuart, "TIVA_UART2_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart2DriverConfiguration.Uart2Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart2DriverConfiguration.Is(Uart2DriverConfiguration.Uart2Hciuart))
        {
            TivaHciuart2Rxbufsize = this.Config<int>("TIVA_HCIUART2_RXBUFSIZE")
                .Prompt("HCI UART2 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart2Txbufsize = this.Config<int>("TIVA_HCIUART2_TXBUFSIZE")
                .Prompt("HCI UART2 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart2Baud = this.Config<int>("TIVA_HCIUART2_BAUD")
                .Prompt("HCI UART2 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart3DriverConfiguration = this.Choice<Uart3DriverConfiguration>(choice =>
        {
            choice.Prompt("UART3 Driver Configuration");
            choice.Default(Uart3DriverConfiguration.Uart3None);

            choice.Option(Uart3DriverConfiguration.Uart3None, "TIVA_UART3_NONE", "Not selected");

            choice.Option(Uart3DriverConfiguration.Uart3, "TIVA_UART3", "Standard serial driver");
            if (choice.Is(Uart3DriverConfiguration.Uart3))
            {
                Symbols.Uart3Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart3DriverConfiguration.Uart3Hciuart, "TIVA_UART3_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart3DriverConfiguration.Uart3Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart3DriverConfiguration.Is(Uart3DriverConfiguration.Uart3Hciuart))
        {
            TivaHciuart3Rxbufsize = this.Config<int>("TIVA_HCIUART3_RXBUFSIZE")
                .Prompt("HCI UART3 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart3Txbufsize = this.Config<int>("TIVA_HCIUART3_TXBUFSIZE")
                .Prompt("HCI UART3 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart3Baud = this.Config<int>("TIVA_HCIUART3_BAUD")
                .Prompt("HCI UART3 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart4DriverConfiguration = this.Choice<Uart4DriverConfiguration>(choice =>
        {
            choice.Prompt("UART4 Driver Configuration");
            choice.Default(Uart4DriverConfiguration.Uart4None);

            choice.Option(Uart4DriverConfiguration.Uart4None, "TIVA_UART4_NONE", "Not selected");

            choice.Option(Uart4DriverConfiguration.Uart4, "TIVA_UART4", "Standard serial driver");
            if (choice.Is(Uart4DriverConfiguration.Uart4))
            {
                Symbols.Uart4Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart4DriverConfiguration.Uart4Hciuart, "TIVA_UART4_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart4DriverConfiguration.Uart4Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart4DriverConfiguration.Is(Uart4DriverConfiguration.Uart4Hciuart))
        {
            TivaHciuart4Rxbufsize = this.Config<int>("TIVA_HCIUART4_RXBUFSIZE")
                .Prompt("HCI UART4 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart4Txbufsize = this.Config<int>("TIVA_HCIUART4_TXBUFSIZE")
                .Prompt("HCI UART4 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart4Baud = this.Config<int>("TIVA_HCIUART4_BAUD")
                .Prompt("HCI UART4 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart5DriverConfiguration = this.Choice<Uart5DriverConfiguration>(choice =>
        {
            choice.Prompt("UART5 Driver Configuration");
            choice.Default(Uart5DriverConfiguration.Uart5None);

            choice.Option(Uart5DriverConfiguration.Uart5None, "TIVA_UART5_NONE", "Not selected");

            choice.Option(Uart5DriverConfiguration.Uart5, "TIVA_UART5", "Standard serial driver");
            if (choice.Is(Uart5DriverConfiguration.Uart5))
            {
                Symbols.Uart5Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart5DriverConfiguration.Uart5Hciuart, "TIVA_UART5_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart5DriverConfiguration.Uart5Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart5DriverConfiguration.Is(Uart5DriverConfiguration.Uart5Hciuart))
        {
            TivaHciuart5Rxbufsize = this.Config<int>("TIVA_HCIUART5_RXBUFSIZE")
                .Prompt("HCI UART5 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart5Txbufsize = this.Config<int>("TIVA_HCIUART5_TXBUFSIZE")
                .Prompt("HCI UART5 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart5Baud = this.Config<int>("TIVA_HCIUART5_BAUD")
                .Prompt("HCI UART5 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart6DriverConfiguration = this.Choice<Uart6DriverConfiguration>(choice =>
        {
            choice.Prompt("UART6 Driver Configuration");
            choice.Default(Uart6DriverConfiguration.Uart6None);

            choice.Option(Uart6DriverConfiguration.Uart6None, "TIVA_UART6_NONE", "Not selected");

            choice.Option(Uart6DriverConfiguration.Uart6, "TIVA_UART6", "Standard serial driver");
            if (choice.Is(Uart6DriverConfiguration.Uart6))
            {
                Symbols.Uart6Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart6DriverConfiguration.Uart6Hciuart, "TIVA_UART6_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart6DriverConfiguration.Uart6Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart6DriverConfiguration.Is(Uart6DriverConfiguration.Uart6Hciuart))
        {
            TivaHciuart6Rxbufsize = this.Config<int>("TIVA_HCIUART6_RXBUFSIZE")
                .Prompt("HCI UART6 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart6Txbufsize = this.Config<int>("TIVA_HCIUART6_TXBUFSIZE")
                .Prompt("HCI UART6 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart6Baud = this.Config<int>("TIVA_HCIUART6_BAUD")
                .Prompt("HCI UART6 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        SelectedUart7DriverConfiguration = this.Choice<Uart7DriverConfiguration>(choice =>
        {
            choice.Prompt("UART7 Driver Configuration");
            choice.Default(Uart7DriverConfiguration.Uart7None);

            choice.Option(Uart7DriverConfiguration.Uart7None, "TIVA_UART7_NONE", "Not selected");

            choice.Option(Uart7DriverConfiguration.Uart7, "TIVA_UART7", "Standard serial driver");
            if (choice.Is(Uart7DriverConfiguration.Uart7))
            {
                Symbols.Uart7Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            if (Symbols.WirelessBluetooth.Value)
            {
                choice.Option(Uart7DriverConfiguration.Uart7Hciuart, "TIVA_UART7_HCIUART", "Bluetooth HCI-UART");
                if (choice.Is(Uart7DriverConfiguration.Uart7Hciuart))
                {
                    Symbols.TivaHciuart.Value = true;
                }
            }
        });

        if (SelectedUart7DriverConfiguration.Is(Uart7DriverConfiguration.Uart7Hciuart))
        {
            TivaHciuart7Rxbufsize = this.Config<int>("TIVA_HCIUART7_RXBUFSIZE")
                .Prompt("HCI UART7 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            TivaHciuart7Txbufsize = this.Config<int>("TIVA_HCIUART7_TXBUFSIZE")
                .Prompt("HCI UART7 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            TivaHciuart7Baud = this.Config<int>("TIVA_HCIUART7_BAUD")
                .Prompt("HCI UART7 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCI UART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");
        }

        if (TivaHciuart.Value)
        {
            HciUartDriverConfiguration = this.Add(new TivaHciUartDriverConfigurationMenu());
        }

        if (SelectedUart0DriverConfiguration.Is(Uart0DriverConfiguration.Uart0) || SelectedUart1DriverConfiguration.Is(Uart1DriverConfiguration.Uart1) || SelectedUart2DriverConfiguration.Is(Uart2DriverConfiguration.Uart2) || SelectedUart3DriverConfiguration.Is(Uart3DriverConfiguration.Uart3) || SelectedUart4DriverConfiguration.Is(Uart4DriverConfiguration.Uart4) || SelectedUart5DriverConfiguration.Is(Uart5DriverConfiguration.Uart5) || SelectedUart6DriverConfiguration.Is(Uart6DriverConfiguration.Uart6) || SelectedUart7DriverConfiguration.Is(Uart7DriverConfiguration.Uart7))
        {
            TivaUartBreaks = this.Config<bool>("TIVA_UART_BREAKS")
                .Prompt("Add TIOxSBRK to support sending Breaks")
                .Default(false)
                .Help("Add TIOCxBRK routines to send a BSD compatible line break.\nTIOCSBRK will start the break and TIOCCBRK will end the break.\nThis implementation uses the BRK bit (bit 0) of the UART Line\nControl register (UARTLCRH) to send the break. The break begins\nafter the UART finishes shifting out the current character in\nprogress, if any, including its stop bit(s), and continues\nindefinitely until stopped by software.");
        }

        if (TivaHaveSsi0.Value)
        {
            TivaSsi0 = this.Config<bool>("TIVA_SSI0")
                .Prompt("SSI0")
                .Default(false);
            if (Symbols.TivaSsi0.Value)
            {
                Symbols.TivaSsi.Value = true;
            }
        }

        if (TivaHaveSsi1.Value)
        {
            TivaSsi1 = this.Config<bool>("TIVA_SSI1")
                .Prompt("SSI1")
                .Default(false);
            if (Symbols.TivaSsi1.Value)
            {
                Symbols.TivaSsi.Value = true;
            }
        }

        if (TivaHaveSsi2.Value)
        {
            TivaSsi2 = this.Config<bool>("TIVA_SSI2")
                .Prompt("SSI2")
                .Default(false);
            if (Symbols.TivaSsi2.Value)
            {
                Symbols.TivaSsi.Value = true;
            }
        }

        if (TivaHaveSsi3.Value)
        {
            TivaSsi3 = this.Config<bool>("TIVA_SSI3")
                .Prompt("SSI3")
                .Default(false);
            if (Symbols.TivaSsi3.Value)
            {
                Symbols.TivaSsi.Value = true;
            }
        }

        if (TivaHaveTimer0.Value)
        {
            TivaTimer0 = this.Config<bool>("TIVA_TIMER0")
                .Prompt("16-/32-bit Timer 0")
                .Default(false);
            if (Symbols.TivaTimer0.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer1.Value)
        {
            TivaTimer1 = this.Config<bool>("TIVA_TIMER1")
                .Prompt("16-/32-bit Timer 1")
                .Default(false);
            if (Symbols.TivaTimer1.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer2.Value)
        {
            TivaTimer2 = this.Config<bool>("TIVA_TIMER2")
                .Prompt("16-/32-bit Timer 2")
                .Default(false);
            if (Symbols.TivaTimer2.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer3.Value)
        {
            TivaTimer3 = this.Config<bool>("TIVA_TIMER3")
                .Prompt("16-/32-bit Timer 3")
                .Default(false);
            if (Symbols.TivaTimer3.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer4.Value)
        {
            TivaTimer4 = this.Config<bool>("TIVA_TIMER4")
                .Prompt("16-/32-bit Timer 4")
                .Default(false);
            if (Symbols.TivaTimer4.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer5.Value)
        {
            TivaTimer5 = this.Config<bool>("TIVA_TIMER5")
                .Prompt("16-/32-bit Timer 5")
                .Default(false);
            if (Symbols.TivaTimer5.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer6.Value)
        {
            TivaTimer6 = this.Config<bool>("TIVA_TIMER6")
                .Prompt("16-/32-bit Timer 6")
                .Default(false);
            if (Symbols.TivaTimer6.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveTimer7.Value)
        {
            TivaTimer7 = this.Config<bool>("TIVA_TIMER7")
                .Prompt("16-/32-bit Timer 7")
                .Default(false);
            if (Symbols.TivaTimer7.Value)
            {
                Symbols.TivaTimer.Value = true;
            }
        }

        if (TivaHaveEthernet.Value)
        {
            TivaEthernet = this.Config<bool>("TIVA_ETHERNET")
                .Prompt("Ethernet")
                .Default(false)
                .Help("This must be set (along with NET) to build the Stellaris Ethernet driver.");
            if (Symbols.TivaEthernet.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
                if (Symbols.ArchChipLm3s.Value || Symbols.ArchChipLm4f.Value)
                {
                    Symbols.ArchHaveNetdevStatistics.Value = true;
                }
            }
        }

        TivaFlash = this.Config<bool>("TIVA_FLASH")
            .Prompt("Internal FLASH driver")
            .Default(false)
            .Help("Enable MTD driver support for internal FLASH.");

        if (TivaHaveEeprom.Value && Symbols.Experimental.Value)
        {
            TivaEeprom = this.Config<bool>("TIVA_EEPROM")
                .Prompt("Internal EEPROM driver")
                .Default(false)
                .Help("Enable MTD driver support for internal EEPROM.");
        }
    }
}

internal sealed class TivaEnableGpioInterruptsMenu : Menu
{
    public Config<bool> TivaGpioIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpioaIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiobIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiocIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiodIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpioeIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiofIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiogIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiohIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiojIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiokIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiolIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiomIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpionIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiopIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpioqIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiorIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiosIrqs { get; private set; } = null!;
    public Config<bool> TivaHaveGpiotIrqs { get; private set; } = null!;
    public Config<bool> TivaGpioaIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiobIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiocIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiodIrqs { get; private set; } = null!;
    public Config<bool> TivaGpioeIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiofIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiogIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiohIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiojIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiokIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiolIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiomIrqs { get; private set; } = null!;
    public Config<bool> TivaGpionIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiopIrqs { get; private set; } = null!;
    public Config<bool> TivaGpioqIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiorIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiosIrqs { get; private set; } = null!;
    public Config<bool> TivaGpiotIrqs { get; private set; } = null!;

    internal TivaEnableGpioInterruptsMenu() : base("Enable GPIO Interrupts")
    {
        TivaGpioIrqs = this.Config<bool>("TIVA_GPIO_IRQS")
            .Default(false);

        TivaHaveGpioaIrqs = this.Config<bool>("TIVA_HAVE_GPIOA_IRQS")
            .Default(false);

        TivaHaveGpiobIrqs = this.Config<bool>("TIVA_HAVE_GPIOB_IRQS")
            .Default(false);

        TivaHaveGpiocIrqs = this.Config<bool>("TIVA_HAVE_GPIOC_IRQS")
            .Default(false);

        TivaHaveGpiodIrqs = this.Config<bool>("TIVA_HAVE_GPIOD_IRQS")
            .Default(false);

        TivaHaveGpioeIrqs = this.Config<bool>("TIVA_HAVE_GPIOE_IRQS")
            .Default(false);

        TivaHaveGpiofIrqs = this.Config<bool>("TIVA_HAVE_GPIOF_IRQS")
            .Default(false);

        TivaHaveGpiogIrqs = this.Config<bool>("TIVA_HAVE_GPIOG_IRQS")
            .Default(false);

        TivaHaveGpiohIrqs = this.Config<bool>("TIVA_HAVE_GPIOH_IRQS")
            .Default(false);

        TivaHaveGpiojIrqs = this.Config<bool>("TIVA_HAVE_GPIOJ_IRQS")
            .Default(false);

        TivaHaveGpiokIrqs = this.Config<bool>("TIVA_HAVE_GPIOK_IRQS")
            .Default(false);

        TivaHaveGpiolIrqs = this.Config<bool>("TIVA_HAVE_GPIOL_IRQS")
            .Default(false);

        TivaHaveGpiomIrqs = this.Config<bool>("TIVA_HAVE_GPIOM_IRQS")
            .Default(false);

        TivaHaveGpionIrqs = this.Config<bool>("TIVA_HAVE_GPION_IRQS")
            .Default(false);

        TivaHaveGpiopIrqs = this.Config<bool>("TIVA_HAVE_GPIOP_IRQS")
            .Default(false);

        TivaHaveGpioqIrqs = this.Config<bool>("TIVA_HAVE_GPIOQ_IRQS")
            .Default(false);

        TivaHaveGpiorIrqs = this.Config<bool>("TIVA_HAVE_GPIOR_IRQS")
            .Default(false);

        TivaHaveGpiosIrqs = this.Config<bool>("TIVA_HAVE_GPIOS_IRQS")
            .Default(false);

        TivaHaveGpiotIrqs = this.Config<bool>("TIVA_HAVE_GPIOT_IRQS")
            .Default(false);

        if (TivaHaveGpioaIrqs.Value)
        {
            TivaGpioaIrqs = this.Config<bool>("TIVA_GPIOA_IRQS")
                .Prompt("Enable GPIOA IRQs")
                .Default(false);
            if (Symbols.TivaGpioaIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiobIrqs.Value)
        {
            TivaGpiobIrqs = this.Config<bool>("TIVA_GPIOB_IRQS")
                .Prompt("Enable GPIOB IRQs")
                .Default(false);
            if (Symbols.TivaGpiobIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiocIrqs.Value)
        {
            TivaGpiocIrqs = this.Config<bool>("TIVA_GPIOC_IRQS")
                .Prompt("Enable GPIOC IRQs")
                .Default(false);
            if (Symbols.TivaGpiocIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiodIrqs.Value)
        {
            TivaGpiodIrqs = this.Config<bool>("TIVA_GPIOD_IRQS")
                .Prompt("Enable GPIOD IRQs")
                .Default(false);
            if (Symbols.TivaGpiodIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpioeIrqs.Value)
        {
            TivaGpioeIrqs = this.Config<bool>("TIVA_GPIOE_IRQS")
                .Prompt("Enable GPIOE IRQs")
                .Default(false);
            if (Symbols.TivaGpioeIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiofIrqs.Value)
        {
            TivaGpiofIrqs = this.Config<bool>("TIVA_GPIOF_IRQS")
                .Prompt("Enable GPIOF IRQs")
                .Default(false);
            if (Symbols.TivaGpiofIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiogIrqs.Value)
        {
            TivaGpiogIrqs = this.Config<bool>("TIVA_GPIOG_IRQS")
                .Prompt("Enable GPIOG IRQs")
                .Default(false);
            if (Symbols.TivaGpiogIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiohIrqs.Value)
        {
            TivaGpiohIrqs = this.Config<bool>("TIVA_GPIOH_IRQS")
                .Prompt("Enable GPIOH IRQs")
                .Default(false);
            if (Symbols.TivaGpiohIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiojIrqs.Value)
        {
            TivaGpiojIrqs = this.Config<bool>("TIVA_GPIOJ_IRQS")
                .Prompt("Enable GPIOJ IRQs")
                .Default(false);
            if (Symbols.TivaGpiojIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiokIrqs.Value)
        {
            TivaGpiokIrqs = this.Config<bool>("TIVA_GPIOK_IRQS")
                .Prompt("Enable GPIOK IRQs")
                .Default(false);
            if (Symbols.TivaGpiokIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiolIrqs.Value)
        {
            TivaGpiolIrqs = this.Config<bool>("TIVA_GPIOL_IRQS")
                .Prompt("Enable GPIOL IRQs")
                .Default(false);
            if (Symbols.TivaGpiolIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiomIrqs.Value)
        {
            TivaGpiomIrqs = this.Config<bool>("TIVA_GPIOM_IRQS")
                .Prompt("Enable GPIOM IRQs")
                .Default(false);
            if (Symbols.TivaGpiomIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpionIrqs.Value)
        {
            TivaGpionIrqs = this.Config<bool>("TIVA_GPION_IRQS")
                .Prompt("Enable GPION IRQs")
                .Default(false);
            if (Symbols.TivaGpionIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiopIrqs.Value)
        {
            TivaGpiopIrqs = this.Config<bool>("TIVA_GPIOP_IRQS")
                .Prompt("Enable GPIOP IRQs")
                .Default(false);
            if (Symbols.TivaGpiopIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpioqIrqs.Value)
        {
            TivaGpioqIrqs = this.Config<bool>("TIVA_GPIOQ_IRQS")
                .Prompt("Enable GPIOQ IRQs")
                .Default(false);
            if (Symbols.TivaGpioqIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiorIrqs.Value)
        {
            TivaGpiorIrqs = this.Config<bool>("TIVA_GPIOR_IRQS")
                .Prompt("Enable GPIOR IRQs")
                .Default(false);
            if (Symbols.TivaGpiorIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiosIrqs.Value)
        {
            TivaGpiosIrqs = this.Config<bool>("TIVA_GPIOS_IRQS")
                .Prompt("Enable GPIOS IRQs")
                .Default(false);
            if (Symbols.TivaGpiosIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }

        if (TivaHaveGpiotIrqs.Value)
        {
            TivaGpiotIrqs = this.Config<bool>("TIVA_GPIOT_IRQS")
                .Prompt("Enable GPIOT IRQs")
                .Default(false);
            if (Symbols.TivaGpiotIrqs.Value)
            {
                Symbols.TivaGpioIrqs.Value = true;
            }
        }
    }
}

internal sealed class TivaI2cConfigurationMenu : Menu
{
    public Config<bool> TivaI2cDyntimeo { get; private set; } = null!;
    public Config<int> TivaI2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> TivaI2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> TivaI2cTimeosec { get; private set; } = null!;
    public Config<int> TivaI2cTimeoms { get; private set; } = null!;
    public Config<int> TivaI2cTimeoticks { get; private set; } = null!;
    public Config<bool> TivaI2cHighspeed { get; private set; } = null!;
    public Config<bool> TivaI2cRegdebug { get; private set; } = null!;

    internal TivaI2cConfigurationMenu() : base("I2C Configuration")
    {
        TivaI2cDyntimeo = this.Config<bool>("TIVA_I2C_DYNTIMEO")
            .Prompt("Use dynamic timeouts")
            .Default(false);

        if (TivaI2cDyntimeo.Value)
        {
            TivaI2cDyntimeoUsecperbyte = this.Config<int>("TIVA_I2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);

            TivaI2cDyntimeoStartstop = this.Config<int>("TIVA_I2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        TivaI2cTimeosec = this.Config<int>("TIVA_I2C_TIMEOSEC")
            .Prompt("Timeout seconds")
            .Default(0);

        if (!TivaI2cDyntimeo.Value)
        {
            if (!TivaI2cDyntimeo.Value)
            {
                TivaI2cTimeoms = this.Config<int>("TIVA_I2C_TIMEOMS")
                    .Prompt("Timeout Milliseconds")
                    .Default(500);
            }

            if (!TivaI2cDyntimeo.Value)
            {
                TivaI2cTimeoticks = this.Config<int>("TIVA_I2C_TIMEOTICKS")
                    .Prompt("Timeout for Done and Stop (ticks)")
                    .Default(500);
            }
        }

        if (Symbols.ArchChipTm4c.Value && Symbols.Experimental.Value)
        {
            TivaI2cHighspeed = this.Config<bool>("TIVA_I2C_HIGHSPEED")
                .Prompt("High speed support")
                .Default(false)
                .Help("Enable support for high speed I2C transfers.\nOnly partially implemented and completely untested.");
        }

        if (Symbols.DebugI2cInfo.Value)
        {
            TivaI2cRegdebug = this.Config<bool>("TIVA_I2C_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enables extremely detailed register access debug output.");
        }
    }
}

internal sealed class TivaTimerConfigurationMenu : Menu
{
    public Config<bool> TivaTimer32bit { get; private set; } = null!;
    public Config<bool> TivaTimer32Periodic { get; private set; } = null!;
    public Config<bool> TivaTimer32Rtc { get; private set; } = null!;
    public Config<bool> TivaTimer16bit { get; private set; } = null!;
    public Config<bool> TivaTimer16Periodic { get; private set; } = null!;
    public Config<bool> TivaTimer16Edgecount { get; private set; } = null!;
    public Config<bool> TivaTimer16Timecap { get; private set; } = null!;
    public Config<bool> TivaTimer16Pwm { get; private set; } = null!;
    public Config<bool> TivaTimerRegdebug { get; private set; } = null!;

    internal TivaTimerConfigurationMenu() : base("Timer Configuration")
    {
        TivaTimer32bit = this.Config<bool>("TIVA_TIMER_32BIT")
            .Prompt("32-bit timer support")
            .Default(false);

        if (TivaTimer32bit.Value)
        {
            TivaTimer32Periodic = this.Config<bool>("TIVA_TIMER32_PERIODIC")
                .Prompt("32-bit one-shot/periodic timer support")
                .Default(false);

            TivaTimer32Rtc = this.Config<bool>("TIVA_TIMER32_RTC")
                .Prompt("32-bit RTC (needs 32.768-KHz input)")
                .Default(false);
        }

        TivaTimer16bit = this.Config<bool>("TIVA_TIMER_16BIT")
            .Prompt("16-bit timer support")
            .Default(false);

        if (TivaTimer16bit.Value)
        {
            TivaTimer16Periodic = this.Config<bool>("TIVA_TIMER16_PERIODIC")
                .Prompt("16-bit one-shot/periodic timer support")
                .Default(false);

            if (Symbols.Experimental.Value)
            {
                TivaTimer16Edgecount = this.Config<bool>("TIVA_TIMER16_EDGECOUNT")
                    .Prompt("16-bit input edge-count capture support")
                    .Default(false);
            }

            if (Symbols.Experimental.Value)
            {
                TivaTimer16Timecap = this.Config<bool>("TIVA_TIMER16_TIMECAP")
                    .Prompt("16-bit input time capture support")
                    .Default(false);
            }

            TivaTimer16Pwm = this.Config<bool>("TIVA_TIMER16_PWM")
                .Prompt("16-bit PWM output support")
                .Default(false)
                .Help("Enables 24-bit PWM mode using a 16-bit half-timer of a\nTiva 16/32-bit General Purpose Timer Module (GPTM) block.\nThe 24-bit resolution is achieved by using the prescaler\nas the high 8 bits.");
        }

        if (Symbols.DebugTimerInfo.Value)
        {
            TivaTimerRegdebug = this.Config<bool>("TIVA_TIMER_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enables extremely detailed register access debug output.");
        }
    }
}

internal sealed class TivaAdcConfigurationMenu : Menu
{
    public Config<bool> TivaAdcRegdebug { get; private set; } = null!;

    internal TivaAdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.DebugAnalogInfo.Value)
        {
            TivaAdcRegdebug = this.Config<bool>("TIVA_ADC_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enables extremely detailed register access debug output.");
        }
    }
}

internal sealed class TivaCanDriverConfigurationMenu : Menu
{
    public enum CanBusDriverSelection { SocketCan, CharDevCan }
    public Choice<CanBusDriverSelection> SelectedCanBusDriverSelection { get; private set; } = null!;
    public Config<int> TivaCan0Prio { get; private set; } = null!;
    public Config<int> TivaCan0Baud { get; private set; } = null!;
    public Config<int> TivaCan1Baud { get; private set; } = null!;
    public Config<int> TivaCan1Prio { get; private set; } = null!;
    public Config<bool> TivaCanRegdebug { get; private set; } = null!;
    public Config<int> TivaCanTxFifoDepth { get; private set; } = null!;
    public Config<int> TivaCanDefaultFifoDepth { get; private set; } = null!;
    public Config<int> TivaCanFiltersMax { get; private set; } = null!;
    public Config<int> TivaCanErrHandlerPer { get; private set; } = null!;

    internal TivaCanDriverConfigurationMenu() : base("CAN Driver Configuration")
    {
        SelectedCanBusDriverSelection = this.Choice<CanBusDriverSelection>(choice =>
        {
            choice.Prompt("CAN bus driver selection");
            choice.Default(CanBusDriverSelection.SocketCan);

            if ((Symbols.TivaCan0.Value || Symbols.TivaCan1.Value) && Symbols.NetCan.Value)
            {
                choice.Option(CanBusDriverSelection.SocketCan, "TIVA_SOCKET_CAN", "Use SocketCAN driver");
                if (choice.Is(CanBusDriverSelection.SocketCan))
                {
                    Symbols.NetCanHaveErrors.Value = true;
                }
            }

            if ((Symbols.TivaCan0.Value || Symbols.TivaCan1.Value) && !Symbols.NetCan.Value)
            {
                choice.Option(CanBusDriverSelection.CharDevCan, "TIVA_CHAR_DEV_CAN", "Character device driver");
                if (choice.Is(CanBusDriverSelection.CharDevCan))
                {
                    Symbols.ArchHaveCanErrors.Value = true;
                }
            }
        });

        if (Symbols.TivaCan0.Value && SelectedCanBusDriverSelection.Is(CanBusDriverSelection.CharDevCan))
        {
            TivaCan0Prio = this.Config<int>("TIVA_CAN0_PRIO")
                .Prompt("CAN0 kthread priority")
                .Default(300)
                .Help("The Tiva CAN driver retrieves messages using a kthread rather\nthan in the ISR or using a work queue. The ISR signals the\nkthread, but the kthread can be preempted if needed. This\noption sets the thread priority for CAN module 0.");
        }

        if (Symbols.TivaCan0.Value && SelectedCanBusDriverSelection.Is(CanBusDriverSelection.SocketCan))
        {
            TivaCan0Baud = this.Config<int>("TIVA_CAN0_BAUD")
                .Prompt("CAN0 baud rate kb/s")
                .Default(125);
        }

        if (Symbols.TivaCan1.Value && SelectedCanBusDriverSelection.Is(CanBusDriverSelection.SocketCan))
        {
            TivaCan1Baud = this.Config<int>("TIVA_CAN1_BAUD")
                .Prompt("CAN1 baud rate kb/s")
                .Default(125);
        }

        if (Symbols.TivaCan1.Value && SelectedCanBusDriverSelection.Is(CanBusDriverSelection.CharDevCan))
        {
            TivaCan1Prio = this.Config<int>("TIVA_CAN1_PRIO")
                .Prompt("CAN1 kthread priority")
                .Default(300)
                .Help("The Tiva CAN driver retrieves messages using a kthread rather\nthan in the ISR or using a work queue. The ISR signals the\nkthread, but the kthread can be preempted if needed. This\noption sets the thread priority for CAN module 1.");
        }

        if (Symbols.DebugCanInfo.Value && SelectedCanBusDriverSelection.Is(CanBusDriverSelection.CharDevCan))
        {
            TivaCanRegdebug = this.Config<bool>("TIVA_CAN_REGDEBUG")
                .Prompt("CAN register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }

        TivaCanTxFifoDepth = this.Config<int>("TIVA_CAN_TX_FIFO_DEPTH")
            .Prompt("Size of the hardware TX FIFO")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"))
            .Default(8)
            .Help("This number determines the depth of the hardware transmit\nFIFO, which cannot be resized. Using a transmit FIFO allows\nthe application to transmit messages at maximum speed and\nreduces jitter caused by excessive interrupts. However, it\noccupies extra mailboxes that might be used for more fine-\ngrained filtering; hence there is a trade-off.\n\nBecause the mailboxes on the Tiva chips cannot be used as\na ring buffer for outbound messages, a larger TX FIFO\ndirectly increases the maximum number of messages that\ncan be sent in a \"burst\" at maximum speed.\n\nHowever, the TX FIFO makes implementation of\n\"pre-arbitration\" more difficult. Although the classic\ncharacter device CAN model does not support this anyway,\ntransmission of a higher-priority message would require\ncancelling and reenqueuing of the low-priority messages\nalready in the hardware.");

        TivaCanDefaultFifoDepth = this.Config<int>("TIVA_CAN_DEFAULT_FIFO_DEPTH")
            .Prompt("Default CAN message RX FIFO depth")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"))
            .Default(6)
            .Help("This number determines the default depth for all RX\nhardware FIFOs in the CAN module. The size of a FIFO can be\nadjusted at any time (and made deeper than this number if\nneeded) via the various CANIOC_TIVA ioctls. However, this\noption is limited to 31 because the driver must allocate\nat least one mailbox for outbound (TX) messages. The default\nRX filter FIFO is set to allow any messages, but is\nreconfigured as soon as an application uses the\nCANIOC_ADD_STDFILTER or CANIOC_ADD_EXTFILTER.");

        TivaCanFiltersMax = this.Config<int>("TIVA_CAN_FILTERS_MAX")
            .Prompt("Maximum number of CAN RX filters")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"))
            .Default(4)
            .Help("This number applies to both CAN0 and CAN1, if the chip has\nboth. (This is the number of filters for each module, not the\ntotal for both CAN modules.)\nThe Tiva CAN modules have 32 message objects. Only one is\nused for TX, so it is possible to have up to 31 unique\nRX filters. However, increasing the FIFO depth of a filter\nuses up message objects and reduces this number. Additionally,\nsince the driver has to keep track of the message objects\nassigned to each filter, increasing the number of available\nfilters increases the memory footprint even if the filters\nare not used (internally, it is a statically-allocated array).");

        if (Symbols.CanErrors.Value || Symbols.NetCanErrors.Value)
        {
            TivaCanErrHandlerPer = this.Config<int>("TIVA_CAN_ERR_HANDLER_PER")
                .Prompt("Rate-limited error handling period (milliseconds)")
                .Range(static () => RuleValue.From("10"), static () => RuleValue.From("1000"))
                .Default(100)
                .Help("When error messages (CAN_ERRORS) are enabled, the Tiva\nCAN driver will disable interrupts for individual errors\nwhen the application fails to call read() quickly enough\nto keep up. This can easily happen during testing if no\ntransceiver is connected and the application is trying\nto print error messages to a serial console.\n\nWhen this happens, the driver defers error reporting to\na periodic task in the high-priority work queue. The task\nchecks for errors and reports them at the specified\ninterval. It is unlikely that the bus would be disturbed\nbadly enough to cause interrupt overload and yet be usable\nfor real-time communication, so successful transmission or\nreception of a message will return the driver to the\nnormal interrupt handling mode.");
        }
    }
}

internal sealed class TivaStellarisEthernetConfigurationMenu : Menu
{
    public Config<bool> TivaEthleds { get; private set; } = null!;
    public Config<bool> TivaEthhduplex { get; private set; } = null!;
    public Config<bool> TivaEthnoautocrc { get; private set; } = null!;
    public Config<bool> TivaEthnopad { get; private set; } = null!;
    public Config<bool> TivaMulticast { get; private set; } = null!;
    public Config<bool> TivaPromiscuous { get; private set; } = null!;
    public Config<bool> TivaTimestamp { get; private set; } = null!;
    public Config<bool> TivaBadcrc { get; private set; } = null!;
    public Config<bool> TivaDumppacket { get; private set; } = null!;

    internal TivaStellarisEthernetConfigurationMenu() : base("Stellaris Ethernet Configuration")
    {
        TivaEthleds = this.Config<bool>("TIVA_ETHLEDS")
            .Prompt("Ethernet LEDs")
            .Default(false)
            .Help("Enable to use Ethernet LEDs on the board.");

        TivaEthhduplex = this.Config<bool>("TIVA_ETHHDUPLEX")
            .Prompt("Force Half Duplex")
            .Default(false)
            .Help("Set to force half duplex operation");

        TivaEthnoautocrc = this.Config<bool>("TIVA_ETHNOAUTOCRC")
            .Prompt("Disable auto-CRC")
            .Default(false)
            .Help("Set to suppress auto-CRC generation");

        TivaEthnopad = this.Config<bool>("TIVA_ETHNOPAD")
            .Prompt("Disable Tx Padding")
            .Default(false)
            .Help("Set to suppress Tx padding");

        TivaMulticast = this.Config<bool>("TIVA_MULTICAST")
            .Prompt("Enable Multicast")
            .Default(false)
            .Help("Set to enable multicast frames");

        TivaPromiscuous = this.Config<bool>("TIVA_PROMISCUOUS")
            .Prompt("Enable Promiscuous Mode")
            .Default(false)
            .Help("Set to enable promiscuous mode");

        TivaTimestamp = this.Config<bool>("TIVA_TIMESTAMP")
            .Prompt("Enable Timestamping")
            .Default(false);

        TivaBadcrc = this.Config<bool>("TIVA_BADCRC")
            .Prompt("Enable Bad CRC Rejection")
            .Default(false)
            .Help("Set to enable bad CRC rejection.");

        TivaDumppacket = this.Config<bool>("TIVA_DUMPPACKET")
            .Prompt("Dump Packets")
            .Default(false)
            .Help("Dump each packet received/sent to the console.");
    }
}

internal sealed class TivaEthernetConfigurationMenu : Menu
{
    public enum PhySelection { Internal, Mii, Rmii }
    public Choice<PhySelection> SelectedPhySelection { get; private set; } = null!;
    public Config<bool> TivaAutoneg { get; private set; } = null!;
    public Config<int> TivaPhyaddr { get; private set; } = null!;
    public Config<bool> TivaEthfd { get; private set; } = null!;
    public Config<bool> TivaEth100mbps { get; private set; } = null!;
    public Config<int> TivaPhysr { get; private set; } = null!;
    public Config<bool> TivaPhysrAltconfig { get; private set; } = null!;
    public Config<Hex> TivaPhysrSpeed { get; private set; } = null!;
    public Config<Hex> TivaPhysr100mbps { get; private set; } = null!;
    public Config<Hex> TivaPhysrMode { get; private set; } = null!;
    public Config<Hex> TivaPhysrFullduplex { get; private set; } = null!;
    public Config<Hex> TivaPhysrAltmode { get; private set; } = null!;
    public Config<Hex> TivaPhysr10hd { get; private set; } = null!;
    public Config<Hex> TivaPhysr100hd { get; private set; } = null!;
    public Config<Hex> TivaPhysr10fd { get; private set; } = null!;
    public Config<Hex> TivaPhysr100fd { get; private set; } = null!;
    public Config<bool> TivaPhyInterrupts { get; private set; } = null!;
    public Config<int> TivaEmacNrxdesc { get; private set; } = null!;
    public Config<int> TivaEmacNtxdesc { get; private set; } = null!;
    public Config<bool> TivaEmacEnhanceddesc { get; private set; } = null!;
    public Config<bool> TivaEmacPtp { get; private set; } = null!;
    public Config<bool> TivaEmacHwchecksum { get; private set; } = null!;
    public Config<bool> TivaEthernetRegdebug { get; private set; } = null!;

    internal TivaEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        SelectedPhySelection = this.Choice<PhySelection>(choice =>
        {
            choice.Prompt("PHY selection");
            choice.Default(PhySelection.Internal);

            choice.Option(PhySelection.Internal, "TIVA_PHY_INTERNAL", "Internal PHY")
                .Help("Use the built-in, internal Tiva PHY");

            if (Symbols.Experimental.Value)
            {
                choice.Option(PhySelection.Mii, "TIVA_PHY_MII", "External MII interface")
                    .Help("Support external PHY MII interface.");
            }

            if (Symbols.Experimental.Value)
            {
                choice.Option(PhySelection.Rmii, "TIVA_PHY_RMII", "External RMII interface")
                    .Help("Support external PHY RMII interface.");
            }
        });

        TivaAutoneg = this.Config<bool>("TIVA_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!SelectedPhySelection.Is(PhySelection.Internal))
        {
            TivaPhyaddr = this.Config<int>("TIVA_PHYADDR")
                .Prompt("PHY address")
                .Default(1)
                .Help("The 5-bit address of the PHY on the board.  Default: 1");

            if (!TivaAutoneg.Value)
            {
                TivaEthfd = this.Config<bool>("TIVA_ETHFD")
                    .Prompt("Full duplex")
                    .Default(false)
                    .Help("If TIVA_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");

                TivaEth100mbps = this.Config<bool>("TIVA_ETH100MBPS")
                    .Prompt("100 Mbps")
                    .Default(false)
                    .Help("If TIVA_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
            }

            if (TivaAutoneg.Value)
            {
                TivaPhysr = this.Config<int>("TIVA_PHYSR")
                    .Prompt("PHY Status Register Address (decimal)")
                    .Help("This must be provided if TIVA_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");

                TivaPhysrAltconfig = this.Config<bool>("TIVA_PHYSR_ALTCONFIG")
                    .Prompt("PHY Status Alternate Bit Layout")
                    .Default(false)
                    .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");

                if (!TivaPhysrAltconfig.Value)
                {
                    TivaPhysrSpeed = this.Config<Hex>("TIVA_PHYSR_SPEED")
                        .Prompt("PHY Speed Mask")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                    TivaPhysr100mbps = this.Config<Hex>("TIVA_PHYSR_100MBPS")
                        .Prompt("PHY 100Mbps Speed Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                    TivaPhysrMode = this.Config<Hex>("TIVA_PHYSR_MODE")
                        .Prompt("PHY Mode Mask")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");

                    TivaPhysrFullduplex = this.Config<Hex>("TIVA_PHYSR_FULLDUPLEX")
                        .Prompt("PHY Full Duplex Mode Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
                }

                if (TivaPhysrAltconfig.Value)
                {
                    TivaPhysrAltmode = this.Config<Hex>("TIVA_PHYSR_ALTMODE")
                        .Prompt("PHY Mode Mask")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                    TivaPhysr10hd = this.Config<Hex>("TIVA_PHYSR_10HD")
                        .Prompt("10MBase-T Half Duplex Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                    TivaPhysr100hd = this.Config<Hex>("TIVA_PHYSR_100HD")
                        .Prompt("100Base-T Half Duplex Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                    TivaPhysr10fd = this.Config<Hex>("TIVA_PHYSR_10FD")
                        .Prompt("10Base-T Full Duplex Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                    TivaPhysr100fd = this.Config<Hex>("TIVA_PHYSR_100FD")
                        .Prompt("100Base-T Full Duplex Value")
                        .Help("This must be provided if TIVA_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
                }
            }
        }

        TivaPhyInterrupts = this.Config<bool>("TIVA_PHY_INTERRUPTS")
            .Prompt("PHY interrupt support")
            .Default(false)
            .Help("Enable logic to signal user tasks when a PHY interrupt occurs.  The\nPHY interrupt may indicate a change in the link status such as, for\nexample, when a cable is plugged in or unplugged.");
        if (Symbols.TivaPhyInterrupts.Value)
        {
            Symbols.ArchPhyInterrupt.Value = true;
            Symbols.NetdevPhyIoctl.Value = true;
        }

        TivaEmacNrxdesc = this.Config<int>("TIVA_EMAC_NRXDESC")
            .Prompt("Number of RX descriptors")
            .Default(8)
            .Help("Number of RX DMA descriptors to use.");

        TivaEmacNtxdesc = this.Config<int>("TIVA_EMAC_NTXDESC")
            .Prompt("Number of TX descriptors")
            .Default(4)
            .Help("Number of TX DMA descriptors to use.");

        TivaEmacEnhanceddesc = this.Config<bool>("TIVA_EMAC_ENHANCEDDESC")
            .Default(false);

        if (Symbols.Experimental.Value)
        {
            TivaEmacPtp = this.Config<bool>("TIVA_EMAC_PTP")
                .Prompt("Precision Time Protocol (PTP)")
                .Default(false)
                .Help("Precision Time Protocol (PTP).  Not supported but some hooks are indicated\nwith this condition.");
            if (Symbols.TivaEmacPtp.Value)
            {
                Symbols.TivaEmacEnhanceddesc.Value = true;
            }
        }

        if (Symbols.Experimental.Value)
        {
            TivaEmacHwchecksum = this.Config<bool>("TIVA_EMAC_HWCHECKSUM")
                .Prompt("Use hardware checksums")
                .Default(false)
                .Help("Use the hardware checksum capabilities of the Tiva chip");
        }

        if (Symbols.DebugNetInfo.Value)
        {
            TivaEthernetRegdebug = this.Config<bool>("TIVA_ETHERNET_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class TivaStellarisSsiConfigurationMenu : Menu
{
    public Config<bool> SsiPollwait { get; private set; } = null!;
    public Config<int> SsiTxlimit { get; private set; } = null!;

    internal TivaStellarisSsiConfigurationMenu() : base("Tiva/Stellaris SSI Configuration")
    {
        SsiPollwait = this.Config<bool>("SSI_POLLWAIT")
            .Prompt("Poll Wait (No-Interrupt) Mode")
            .Default(true);

        SsiTxlimit = this.Config<int>("SSI_TXLIMIT")
            .Prompt("Tx Limit")
            .Default(4)
            .Help("Default of 4 assumes half of the 8 entry FIFO");
    }
}

internal sealed class TivaStellarisInternalFlashDriverConfigurationMenu : Menu
{
    public Config<int> TivaFlashStartpage { get; private set; } = null!;

    internal TivaStellarisInternalFlashDriverConfigurationMenu() : base("Tiva/Stellaris Internal Flash Driver Configuration")
    {
        TivaFlashStartpage = this.Config<int>("TIVA_FLASH_STARTPAGE")
            .Prompt("First page accessible by the MTD driver")
            .Default(250)
            .Help("To prevent accessing FLASH sections where code is stored.");
    }
}

internal sealed class TivaHciUartDriverConfigurationMenu : Menu
{
    public Config<bool> TivaHciuartSwRxflow { get; private set; } = null!;
    public Config<bool> TivaHciuartSwTxflow { get; private set; } = null!;

    internal TivaHciUartDriverConfigurationMenu() : base("HCI UART Driver Configuration")
    {
        TivaHciuartSwRxflow = this.Config<bool>("TIVA_HCIUART_SW_RXFLOW")
            .Prompt("Use Software UART RTS flow control")
            .Default(false)
            .Help("Enable UART RTS flow control using Software.");

        TivaHciuartSwTxflow = this.Config<bool>("TIVA_HCIUART_SW_TXFLOW")
            .Prompt("Use Software UART CTS flow control")
            .Default(false)
            .Help("Enable UART CTS flow control using Software.");
    }
}
