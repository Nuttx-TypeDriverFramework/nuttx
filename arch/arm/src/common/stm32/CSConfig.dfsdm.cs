using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32DfsdmMenu : Menu
{
    public Config<bool> Stm32Adc1DfsdmL4Chip { get; private set; } = null!;
    public Config<bool> Stm32Adc1DfsdmL5Chip { get; private set; } = null!;
    public Config<bool> Stm32Adc1DfsdmU5Chip { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1Flt0 { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1Flt1 { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1Flt2 { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1Flt3 { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1Dma { get; private set; } = null!;

    internal Stm32DfsdmMenu()
    {
        Stm32Adc1DfsdmL4Chip = this.Config<bool>("STM32_ADC1_DFSDM_L4_CHIP")
            .Default(true, when: static () => Symbols.Stm32Stm32l496xx.Value || Symbols.Stm32Stm32l4xr.Value);
        if (Symbols.Stm32Adc1DfsdmL4Chip.Value)
        {
            Symbols.Stm32Adc1HaveOutputDfsdm.Value = true;
        }

        Stm32Adc1DfsdmL5Chip = this.Config<bool>("STM32_ADC1_DFSDM_L5_CHIP")
            .Default(true, when: static () => Symbols.Stm32Stm32l596xx.Raw | Symbols.Stm32Stm32l5xr.Raw);
        if (Symbols.Stm32Adc1DfsdmL5Chip.Value)
        {
            Symbols.Stm32Adc1HaveOutputDfsdm.Value = true;
        }

        Stm32Adc1DfsdmU5Chip = this.Config<bool>("STM32_ADC1_DFSDM_U5_CHIP")
            .Default(true, when: static () => Symbols.Stm32Stm32u596xx.Raw | Symbols.Stm32Stm32u5xr.Raw);
        if (Symbols.Stm32Adc1DfsdmU5Chip.Value)
        {
            Symbols.Stm32Adc1HaveOutputDfsdm.Value = true;
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dfsdm1.Value)
        {
            Stm32Dfsdm1Flt0 = this.Config<bool>("STM32_DFSDM1_FLT0")
                .Prompt("DFSDM1 Filter 0");
            if (Symbols.Stm32Dfsdm1Flt0.Value)
            {
                Symbols.Stm32Dfsdm.Value = true;
            }
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dfsdm1.Value)
        {
            Stm32Dfsdm1Flt1 = this.Config<bool>("STM32_DFSDM1_FLT1")
                .Prompt("DFSDM1 Filter 1");
            if (Symbols.Stm32Dfsdm1Flt1.Value)
            {
                Symbols.Stm32Dfsdm.Value = true;
            }
        }

        if ((RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Dfsdm1.Value && !Symbols.Stm32Stm32l4x3.Value) | (RuleValue)(Symbols.ArchChipStm32l5.Value && Symbols.Stm32Dfsdm1.Value) & !Symbols.Stm32Stm32l5x3.Raw | (RuleValue)(Symbols.ArchChipStm32u5.Value && Symbols.Stm32Dfsdm1.Value) & !Symbols.Stm32Stm32u5x3.Raw)
        {
            Stm32Dfsdm1Flt2 = this.Config<bool>("STM32_DFSDM1_FLT2")
                .Prompt("DFSDM1 Filter 2");
            if (Symbols.Stm32Dfsdm1Flt2.Value)
            {
                Symbols.Stm32Dfsdm.Value = true;
            }
        }

        if ((RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32Dfsdm1.Value && !Symbols.Stm32Stm32l4x3.Value) | (RuleValue)(Symbols.ArchChipStm32l5.Value && Symbols.Stm32Dfsdm1.Value) & !Symbols.Stm32Stm32l5x3.Raw | (RuleValue)(Symbols.ArchChipStm32u5.Value && Symbols.Stm32Dfsdm1.Value) & !Symbols.Stm32Stm32u5x3.Raw)
        {
            Stm32Dfsdm1Flt3 = this.Config<bool>("STM32_DFSDM1_FLT3")
                .Prompt("DFSDM1 Filter 3");
            if (Symbols.Stm32Dfsdm1Flt3.Value)
            {
                Symbols.Stm32Dfsdm.Value = true;
            }
        }

        if (Symbols.Stm32CommonL4L5U5.Value && Symbols.Stm32Dfsdm1.Value && Symbols.Stm32Dfsdm.Value)
        {
            Stm32Dfsdm1Dma = this.Config<bool>("STM32_DFSDM1_DMA")
                .Prompt("DFSDM1 DMA")
                .Help("If DMA is selected, then the DFSDM may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }
    }
}
