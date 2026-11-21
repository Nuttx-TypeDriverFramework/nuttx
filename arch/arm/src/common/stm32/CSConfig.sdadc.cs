using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32SdadcMenu : Menu
{
    public Config<bool> Stm32Sdadc1HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Sdadc2HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Sdadc3HaveDma { get; private set; } = null!;
    public Config<bool> Stm32Sdadc1Dma { get; private set; } = null!;
    public Config<bool> Stm32Sdadc2Dma { get; private set; } = null!;
    public Config<bool> Stm32Sdadc3Dma { get; private set; } = null!;

    internal Stm32SdadcMenu()
    {
        Stm32Sdadc1HaveDma = this.Config<bool>("STM32_SDADC1_HAVE_DMA");

        Stm32Sdadc2HaveDma = this.Config<bool>("STM32_SDADC2_HAVE_DMA");

        Stm32Sdadc3HaveDma = this.Config<bool>("STM32_SDADC3_HAVE_DMA");

        if (Symbols.Stm32Sdadc1.Value && Stm32Sdadc1HaveDma.Value)
        {
            Stm32Sdadc1Dma = this.Config<bool>("STM32_SDADC1_DMA")
                .Prompt("SDADC1 DMA")
                .Default(false)
                .Help("If DMA is selected, then the SDADC may be configured to support\nDMA transfer, which is advisable if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Symbols.Stm32Sdadc2.Value && Stm32Sdadc2HaveDma.Value)
        {
            Stm32Sdadc2Dma = this.Config<bool>("STM32_SDADC2_DMA")
                .Prompt("SDADC2 DMA")
                .Default(false)
                .Help("If DMA is selected, then the SDADC may be configured to support\nDMA transfer, which is advisable if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Symbols.Stm32Sdadc3.Value && Stm32Sdadc3HaveDma.Value)
        {
            Stm32Sdadc3Dma = this.Config<bool>("STM32_SDADC3_DMA")
                .Prompt("SDADC3 DMA")
                .Default(false)
                .Help("If DMA is selected, then the SDADC may be configured to support\nDMA transfer, which is advisable if multiple channels are read\nor if very high trigger frequencies are used.");
        }
    }
}
