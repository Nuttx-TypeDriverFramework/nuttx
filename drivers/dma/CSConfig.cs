using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Dma;

internal sealed class DmaMenu : Menu
{
    public Config<bool> Dma { get; private set; } = null!;
    public Config<bool> DmaLink { get; private set; } = null!;

    internal DmaMenu()
    {
        Dma = this.Config<bool>("DMA", isMenu: true)
            .Prompt("DMA driver interfaces")
            .Default(false)
            .Help("Drivers for various DMA devices.");
        if (Symbols.Dma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Dma.Value)
        {
            DmaLink = this.Config<bool>("DMA_LINK")
                .Prompt("Support DMA link configure");
        }
    }
}
