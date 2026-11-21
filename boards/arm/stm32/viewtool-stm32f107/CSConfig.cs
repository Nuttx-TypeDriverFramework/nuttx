using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.ViewtoolStm32f107;

internal sealed class ViewtoolStm32f107Menu : Menu
{
    public enum FT80xSpiSelection { Spi1, Spi2 }
    public enum Max3421eSpiSelection { Spi1, Spi2 }
    public Config<bool> ViewtoolHighpri { get; private set; } = null!;
    public Config<int> ViewtoolTim6Frequency { get; private set; } = null!;
    public Config<int> ViewtoolTim6Period { get; private set; } = null!;
    public Choice<FT80xSpiSelection> SelectedFT80xSpiSelection { get; private set; } = null!;
    public Config<int> ViewtoolFt80xInitfrequency { get; private set; } = null!;
    public Config<int> ViewtoolFt80xOpfrequency { get; private set; } = null!;
    public Choice<Max3421eSpiSelection> SelectedMax3421eSpiSelection { get; private set; } = null!;
    public Config<int> ViewtoolMax3421eFrequency { get; private set; } = null!;
    public Config<bool> ViewtoolMax3421eRst { get; private set; } = null!;
    public Config<bool> ViewtoolMax3421ePwr { get; private set; } = null!;
    public Config<int> ViewtoolMax3421eConnmonStacksize { get; private set; } = null!;
    public Config<int> ViewtoolMax3421eConnmonPriority { get; private set; } = null!;

    internal ViewtoolStm32f107Menu()
    {
        if (Symbols.ArchBoardViewtoolStm32f107.Value)
        {
            if (Symbols.ArchChipStm32f103vc.Value && Symbols.ArchHipriInterrupt.Value)
            {
                ViewtoolHighpri = this.Config<bool>("VIEWTOOL_HIGHPRI")
                    .Prompt("High priority interrupt test")
                    .Default(false)
                    .Help("This selection enables building of the custom test for the Cortex-M\nhigh priority, nested interrupts.  ARCH_HIPRI_INTERRUPT must first\nbe enabled.  This test is only implemented on the STM32F103VCT6\n(ARCH_CHIP_STM32F103VC) but should be easily ported to other STM32\narchitectures.");
            }

            if (ViewtoolHighpri.Value)
            {
                ViewtoolTim6Frequency = this.Config<int>("VIEWTOOL_TIM6_FREQUENCY")
                    .Prompt("TIM6 Frequency")
                    .Default(36000000)
                    .Help("TIM6 is used to drive the high priority, nested interrupt in the\ntest enabled with VIEWTOOL_HIGHPRI.  This setting specifies the\nfrequency of the TIM6 input clock.");

                ViewtoolTim6Period = this.Config<int>("VIEWTOOL_TIM6_PERIOD")
                    .Prompt("TIM6 Period")
                    .Default(36000)
                    .Help("TIM6 is used to drive the high priority, nested interrupt in the\ntest enabled with VIEWTOOL_HIGHPRI.  This setting specifies\nperiod of the TIM6 interrupt in units of VIEWTOOL_TIM6_FREQUENCY.");
            }

            if (Symbols.LcdFt80xSpi.Value && (Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value || Symbols.Stm32Spi2.Value))
            {
                SelectedFT80xSpiSelection = this.Choice<FT80xSpiSelection>(choice =>
                {
                    choice.Prompt("FT80x SPI Selection");
                    choice.Default(FT80xSpiSelection.Spi1, when: static () => Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value);
                    choice.Default(FT80xSpiSelection.Spi2, when: static () => Symbols.Stm32Spi2.Value && (!Symbols.Stm32Spi1.Value || Symbols.Stm32Spi1Remap.Value));

                    if (Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value)
                    {
                        choice.Option(FT80xSpiSelection.Spi1, "VIEWTOOL_FT80X_SPI1", "FT80x on SPI1");
                    }

                    if (Symbols.Stm32Spi2.Value)
                    {
                        choice.Option(FT80xSpiSelection.Spi2, "VIEWTOOL_FT80X_SPI2", "FT80x on SPI2");
                    }
                });

                ViewtoolFt80xInitfrequency = this.Config<int>("VIEWTOOL_FT80X_INITFREQUENCY")
                    .Prompt("FT80x initialization frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("400000"), static () => RuleValue.From("11000000"));

                ViewtoolFt80xOpfrequency = this.Config<int>("VIEWTOOL_FT80X_OPFREQUENCY")
                    .Prompt("FT80x operational frequency")
                    .Default(20000000)
                    .Range(static () => RuleValue.From("400000"), static () => RuleValue.From("30000000"));
            }

            if (Symbols.UsbhostMax3421e.Value && (Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value || Symbols.Stm32Spi2.Value))
            {
                SelectedMax3421eSpiSelection = this.Choice<Max3421eSpiSelection>(choice =>
                {
                    choice.Prompt("MAX3421E SPI Selection");
                    choice.Default(Max3421eSpiSelection.Spi1, when: () => Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value && !SelectedFT80xSpiSelection.Is(FT80xSpiSelection.Spi1));
                    choice.Default(Max3421eSpiSelection.Spi2, when: () => Symbols.Stm32Spi2.Value && (!Symbols.Stm32Spi1.Value || Symbols.Stm32Spi1Remap.Value) && !SelectedFT80xSpiSelection.Is(FT80xSpiSelection.Spi2));

                    if (Symbols.Stm32Spi1.Value && !Symbols.Stm32Spi1Remap.Value && !SelectedFT80xSpiSelection.Is(FT80xSpiSelection.Spi1))
                    {
                        choice.Option(Max3421eSpiSelection.Spi1, "VIEWTOOL_MAX3421E_SPI1", "MAX3421E on SPI1");
                    }

                    if (Symbols.Stm32Spi2.Value && !SelectedFT80xSpiSelection.Is(FT80xSpiSelection.Spi2))
                    {
                        choice.Option(Max3421eSpiSelection.Spi2, "VIEWTOOL_MAX3421E_SPI2", "MAX3421E on SPI2");
                    }
                });

                ViewtoolMax3421eFrequency = this.Config<int>("VIEWTOOL_MAX3421E_FREQUENCY")
                    .Prompt("MAX3421E operational frequency")
                    .Default(20000000)
                    .Range(static () => RuleValue.From("400000"), static () => RuleValue.From("26000000"));

                ViewtoolMax3421eRst = this.Config<bool>("VIEWTOOL_MAX3421E_RST")
                    .Prompt("MAX3421E reset pin")
                    .Default(true);

                ViewtoolMax3421ePwr = this.Config<bool>("VIEWTOOL_MAX3421E_PWR")
                    .Prompt("USB Host power control")
                    .Default(false);

                ViewtoolMax3421eConnmonStacksize = this.Config<int>("VIEWTOOL_MAX3421E_CONNMON_STACKSIZE")
                    .Prompt("MAX3421E USB connection monitor stack size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw);

                ViewtoolMax3421eConnmonPriority = this.Config<int>("VIEWTOOL_MAX3421E_CONNMON_PRIORITY")
                    .Prompt("MAX3421E USB connection monitor priority")
                    .Default(100)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"));
            }
        }
    }
}
