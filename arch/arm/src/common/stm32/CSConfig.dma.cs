using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32DmaMenu : Menu
{
    public Config<bool> Stm32Dma1HaveChan8 { get; private set; } = null!;
    public Config<bool> Stm32Dma2HaveChan678 { get; private set; } = null!;
    public Config<bool> Stm32Dmacapable { get; private set; } = null!;
    public Config<int> Stm32Dma2dNlayers { get; private set; } = null!;
    public Config<bool> Stm32Dma2dLayerShared { get; private set; } = null!;
    public Config<int> Stm32Dma2dLayerPpline { get; private set; } = null!;
    public Config<Hex> Stm32Dma2dFbBase { get; private set; } = null!;
    public Config<int> Stm32Dma2dFbSize { get; private set; } = null!;
    public Config<bool> Stm32Dma2dL8 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dAl44 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dAl88 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dRgb565 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dArgb4444 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dArgb1555 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dRgb888 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dArgb8888 { get; private set; } = null!;
    public Config<bool> Stm32Dma2dRegdebug { get; private set; } = null!;
    public Config<bool> Stm32DmacapableAssumeCacheAligned { get; private set; } = null!;

    internal Stm32DmaMenu()
    {
        Stm32Dma1HaveChan8 = this.Config<bool>("STM32_DMA1_HAVE_CHAN8")
            .Default(true, when: static () => Symbols.Stm32Stm32g47xx.Value);

        Stm32Dma2HaveChan678 = this.Config<bool>("STM32_DMA2_HAVE_CHAN678")
            .Default(true, when: static () => Symbols.Stm32Stm32g47xx.Value);

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7.Value) && Symbols.ArchDma.Value)
        {
            Stm32Dmacapable = this.Config<bool>("STM32_DMACAPABLE")
                .Prompt("Workaround non-DMA capable memory")
                .Default(static () => Symbols.Stm32Stm32f4xxx.Value && !Symbols.Stm32Ccmexclude.Value, when: static () => Symbols.Stm32CommonLegacy.Value && Symbols.ArchDma.Value)
                .Help("This option enables the DMA interface stm32_dmacapable that can be\nused to check if it is possible to do DMA from the selected address.\nDrivers then may use this information to determine if they should\nattempt the DMA or fall back to a different transfer method.");
        }

        if (Symbols.Stm32Dma2d.Value)
        {
            Stm32Dma2dNlayers = this.Config<int>("STM32_DMA2D_NLAYERS")
                .Prompt("Number DMA2D overlays")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Help("Number of supported DMA2D layer.");

            Stm32Dma2dLayerShared = this.Config<bool>("STM32_DMA2D_LAYER_SHARED")
                .Prompt("Overlays shared memory region")
                .Help("Several overlays can share the same memory region.\nSetup a whole memory area (usually multiple size of the visible screen)\nallows image preprocessing before they become visible by blit operation.");

            Stm32Dma2dLayerPpline = this.Config<int>("STM32_DMA2D_LAYER_PPLINE")
                .Prompt("Pixel per line")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("65535"))
                .Help("If you are using the DMA2D, then you must provide the pixel per line or\nwidth of the overlay.");

            Stm32Dma2dFbBase = this.Config<Hex>("STM32_DMA2D_FB_BASE")
                .Prompt("Framebuffer memory start address")
                .Default(static () => RuleValue.From("0"))
                .Help("If you are using the DMA2D, then you must provide the address\nof the start of the DMA2D overlays framebuffer. This address will typically\nbe in the SRAM or SDRAM memory region of the FSMC/FMC.");

            Stm32Dma2dFbSize = this.Config<int>("STM32_DMA2D_FB_SIZE")
                .Prompt("Framebuffer memory size (bytes)")
                .Default(0)
                .Help("Must be the whole size of all DMA2D overlays.");

            if (Symbols.Stm32FbCmap.Value && Symbols.Stm32LtdcL1L8.Value)
            {
                Stm32Dma2dL8 = this.Config<bool>("STM32_DMA2D_L8")
                    .Prompt("8 bpp L8 (8-bit CLUT)")
                    .Default(true);
            }

            if (Symbols.Stm32FbCmap.Value && Symbols.Stm32LtdcL1Al44.Value)
            {
                Stm32Dma2dAl44 = this.Config<bool>("STM32_DMA2D_AL44")
                    .Prompt("8 bpp AL44 (4-bit alpha + 4-bit CLUT)")
                    .Default(true);
            }

            if (Symbols.Stm32FbCmap.Value && Symbols.Stm32LtdcL1Al88.Value)
            {
                Stm32Dma2dAl88 = this.Config<bool>("STM32_DMA2D_AL88")
                    .Prompt("16 bpp AL88 (8-bit alpha + 8-bit CLUT)")
                    .Default(true);
            }

            if (Symbols.Stm32LtdcL1Rgb565.Value)
            {
                Stm32Dma2dRgb565 = this.Config<bool>("STM32_DMA2D_RGB565")
                    .Prompt("16 bpp RGB 565")
                    .Default(true);
            }

            if (Symbols.Stm32LtdcL1Argb4444.Value)
            {
                Stm32Dma2dArgb4444 = this.Config<bool>("STM32_DMA2D_ARGB4444")
                    .Prompt("16 bpp ARGB 4444")
                    .Default(true);
            }

            if (Symbols.Stm32LtdcL1Argb15555.Raw)
            {
                Stm32Dma2dArgb1555 = this.Config<bool>("STM32_DMA2D_ARGB1555")
                    .Prompt("16 bpp ARGB 1555")
                    .Default(true);
            }

            if (Symbols.Stm32LtdcL1Rgb888.Value)
            {
                Stm32Dma2dRgb888 = this.Config<bool>("STM32_DMA2D_RGB888")
                    .Prompt("24 bpp RGB 888")
                    .Default(true);
            }

            if (Symbols.Stm32LtdcL1Argb8888.Value)
            {
                Stm32Dma2dArgb8888 = this.Config<bool>("STM32_DMA2D_ARGB8888")
                    .Prompt("32 bpp ARGB 8888")
                    .Default(true);
            }

            if (Symbols.DebugInfo.Value && Symbols.DebugLcd.Value)
            {
                Stm32Dma2dRegdebug = this.Config<bool>("STM32_DMA2D_REGDEBUG")
                    .Prompt("DMA2D Register level debug")
                    .Help("Output detailed register-level DMA2D device debug information.");
            }
        }

        if (Symbols.Stm32CommonF7H7.Value && Stm32Dmacapable.Value && Symbols.Armv7mDcache.Value && !Symbols.Armv7mDcacheWritethrough.Value)
        {
            Stm32DmacapableAssumeCacheAligned = this.Config<bool>("STM32_DMACAPABLE_ASSUME_CACHE_ALIGNED")
                .Prompt("Do not disqualify DMA capability based on cache alignment")
                .Help("This option configures the stm32_dmacapable to not disqualify\nDMA operations on memory that is not dcache aligned based solely\non the starting address and byte count.\n\nUse this when ALL buffer extents are known to be aligned, but the\nthe count does not use the complete buffer.");
        }
    }
}
