using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32SdioMenu : Menu
{
    public Config<bool> Stm32Sdmmc2HaveDmaprio { get; private set; } = null!;
    public Config<bool> Stm32SdioCard { get; private set; } = null!;
    public Config<bool> Stm32SdioPullup { get; private set; } = null!;
    public Config<bool> Stm32SdioDma { get; private set; } = null!;
    public Config<Hex> Stm32SdioDmaprio { get; private set; } = null!;
    public Config<bool> Stm32SdioWidthD1Only { get; private set; } = null!;
    public Config<bool> Stm32SdmmcIdma { get; private set; } = null!;
    public Config<bool> Stm32SdmmcXfrdebug { get; private set; } = null!;
    public Config<bool> Stm32SdmmcDma { get; private set; } = null!;
    public Config<Hex> Stm32Sdmmc1Dmaprio { get; private set; } = null!;
    public Config<bool> Sdmmc1WidthD1Only { get; private set; } = null!;
    public Config<bool> Sdmmc1SdioMode { get; private set; } = null!;
    public Config<bool> Sdmmc1SdioPullup { get; private set; } = null!;
    public Config<bool> Sdmmc2WidthD1Only { get; private set; } = null!;
    public Config<bool> Sdmmc2SdioMode { get; private set; } = null!;
    public Config<bool> Sdmmc2SdioPullup { get; private set; } = null!;
    public Config<Hex> Stm32Sdmmc2Dmaprio { get; private set; } = null!;

    internal Stm32SdioMenu()
    {
        Stm32Sdmmc2HaveDmaprio = this.Config<bool>("STM32_SDMMC2_HAVE_DMAPRIO")
            .Default(true, when: static () => Symbols.ArchChipStm32f7.Value);

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Sdio.Value)
        {
            Stm32SdioCard = this.Config<bool>("STM32_SDIO_CARD")
                .Prompt("SDIO Card support")
                .Default(false)
                .Help("Build in additional support needed only for SDIO cards (vs. SD\nmemory cards)");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Sdio.Value)
        {
            Stm32SdioPullup = this.Config<bool>("STM32_SDIO_PULLUP")
                .Prompt("Enable internal Pull-Ups")
                .Default(false)
                .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Sdio.Value)
        {
            if (Symbols.Stm32Dma2.Value)
            {
                Stm32SdioDma = this.Config<bool>("STM32_SDIO_DMA")
                    .Prompt("Support DMA data transfers")
                    .Default(static () => Symbols.Stm32Dma2.Value)
                    .Help("Support DMA data transfers.  Requires STM32_SDIO and config STM32_DMA2.");
                if (Symbols.Stm32SdioDma.Value)
                {
                    Symbols.SdioDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Sdio.Value)
        {
            Stm32SdioDmaprio = this.Config<Hex>("STM32_SDIO_DMAPRIO")
                .Prompt("SDIO DMA priority")
                .Default(static () => RuleValue.From("0x00001000"), when: static () => Symbols.Stm32Stm32f10xx.Value)
                .Default(static () => RuleValue.From("0x00010000"), when: static () => !Symbols.Stm32Stm32f10xx.Value)
                .Help("Select SDIO DMA priority.\n\nFor STM32 F1 family, options are: 0x00000000 low, 0x00001000 medium,\n0x00002000 high, 0x00003000 very high.  Default: medium.\n\nFor other STM32's, options are: 0x00000000 low, 0x00010000 medium,\n0x00020000 high, 0x00030000 very high.  Default: medium.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Sdio.Value)
        {
            Stm32SdioWidthD1Only = this.Config<bool>("STM32_SDIO_WIDTH_D1_ONLY")
                .Prompt("Use D1 only")
                .Default(false)
                .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");
        }

        if (Symbols.ArchChipStm32h7.Raw & Symbols.Stm32Sdmmc.Raw)
        {
            Stm32SdmmcIdma = this.Config<bool>("STM32_SDMMC_IDMA")
                .Prompt("Support IDMA data transfers")
                .Default(true)
                .Help("Support IDMA data transfers.");
            if (Symbols.Stm32SdmmcIdma.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        if (Symbols.Stm32Sdmmc.Value)
        {
            if (Symbols.DebugFsInfo.Value)
            {
                Stm32SdmmcXfrdebug = this.Config<bool>("STM32_SDMMC_XFRDEBUG")
                    .Prompt("SDMMC transfer debug")
                    .Help("Enable special debug instrumentation analyze SDMMC data transfers.\nThis logic is as non-invasive as possible:  It samples SDMMC\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.  If DEBUG_DMA is also\nenabled, then DMA register will be collected as well.  Requires also\nDEBUG_FS and CONFIG_DEBUG_INFO.");
            }

            if ((Symbols.ArchChipStm32f7.Value || Symbols.Stm32CommonL4L5U5.Value) && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Dma.Value)
            {
                Stm32SdmmcDma = this.Config<bool>("STM32_SDMMC_DMA")
                    .Prompt("Support DMA data transfers")
                    .Help("Support DMA data transfers.");
                if (Symbols.Stm32SdmmcDma.Value)
                {
                    Symbols.SdioDma.Value = true;
                }
            }

            if ((Symbols.ArchChipStm32f7.Value || Symbols.Stm32CommonL4L5U5.Value) && Symbols.Stm32Sdmmc1.Value)
            {
                Stm32Sdmmc1Dmaprio = this.Config<Hex>("STM32_SDMMC1_DMAPRIO")
                    .Prompt("SDMMC1 DMA priority")
                    .Default(static () => RuleValue.From("0x00010000"), when: static () => Symbols.ArchChipStm32f7.Value)
                    .Default(static () => RuleValue.From("0x00001000"))
                    .Help("Select SDMMC1 DMA priority.\n\nOptions are: 0x00000000 low, 0x00010000 medium,\n0x00020000 high, 0x00030000 very high.  Default: medium.");
            }

            if (Symbols.Stm32Sdmmc1.Value)
            {
                Sdmmc1WidthD1Only = this.Config<bool>("SDMMC1_WIDTH_D1_ONLY")
                    .Prompt("Use D1 only on SDMMC1")
                    .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");
            }

            if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Sdmmc1.Value)
            {
                Sdmmc1SdioMode = this.Config<bool>("SDMMC1_SDIO_MODE")
                    .Prompt("SDIO Card Support")
                    .Help("Build in additional support needed only for SDIO cards (vs. SD\nmemory cards)");
            }

            if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Sdmmc1.Value)
            {
                Sdmmc1SdioPullup = this.Config<bool>("SDMMC1_SDIO_PULLUP")
                    .Prompt("Enable internal Pull-Ups")
                    .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");
            }

            if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Sdmmc2.Value)
            {
                Sdmmc2WidthD1Only = this.Config<bool>("SDMMC2_WIDTH_D1_ONLY")
                    .Prompt("Use D1 only on SDMMC2")
                    .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");
            }

            if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Sdmmc2.Value)
            {
                Sdmmc2SdioMode = this.Config<bool>("SDMMC2_SDIO_MODE")
                    .Prompt("SDIO Card Support")
                    .Help("Build in additional support needed only for SDIO cards (vs. SD\nmemory cards)");
            }

            if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Sdmmc.Value && Symbols.Stm32Sdmmc2.Value)
            {
                Sdmmc2SdioPullup = this.Config<bool>("SDMMC2_SDIO_PULLUP")
                    .Prompt("Enable internal Pull-Ups")
                    .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");
            }

            if (Symbols.Stm32Sdmmc2.Value && Stm32Sdmmc2HaveDmaprio.Value)
            {
                Stm32Sdmmc2Dmaprio = this.Config<Hex>("STM32_SDMMC2_DMAPRIO")
                    .Prompt("SDMMC2 DMA priority")
                    .Default(static () => RuleValue.From("0x00010000"))
                    .Help("Select SDMMC2 DMA priority.\n\nOptions are: 0x00000000 low, 0x00010000 medium,\n0x00020000 high, 0x00030000 very high.  Default: medium.");
            }
        }
    }
}
