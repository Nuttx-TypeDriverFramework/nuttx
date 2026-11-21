using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32LtdcMenu : Menu
{
    public enum Layer1ColorFormat { L8, Al44, Al88, Rgb565, Argb4444, Argb1555, Rgb888, Argb8888 }
    public enum Layer2TopLayerColorFormat { L8, Al44, Al88, Rgb565, Argb4444, Argb1555, Rgb888, Argb8888 }
    public enum SegmentLcdClockSource { Lsiclock, Lseclock, Hseclock }
    public Choice<Layer1ColorFormat> SelectedLayer1ColorFormat { get; private set; } = null!;
    public Choice<Layer2TopLayerColorFormat> SelectedLayer2TopLayerColorFormat { get; private set; } = null!;
    public Config<bool> Stm32LtdcBacklight { get; private set; } = null!;
    public Config<Hex> Stm32LtdcDefbacklight { get; private set; } = null!;
    public Config<Hex> Stm32LtdcBackcolor { get; private set; } = null!;
    public Config<bool> Stm32LtdcDither { get; private set; } = null!;
    public Config<bool> Stm32LtdcFbDoubleBuffer { get; private set; } = null!;
    public Config<int> Stm32LtdcDitherRed { get; private set; } = null!;
    public Config<int> Stm32LtdcDitherGreen { get; private set; } = null!;
    public Config<int> Stm32LtdcDitherBlue { get; private set; } = null!;
    public Config<Hex> Stm32LtdcFbBase { get; private set; } = null!;
    public Config<int> Stm32LtdcFbSize { get; private set; } = null!;
    public Config<bool> Stm32LtdcL1Chromakeyen { get; private set; } = null!;
    public Config<Hex> Stm32LtdcL1Chromakey { get; private set; } = null!;
    public Config<Hex> Stm32LtdcL1Color { get; private set; } = null!;
    public Config<bool> Stm32LtdcL2 { get; private set; } = null!;
    public Config<Hex> Stm32LtdcL2Color { get; private set; } = null!;
    public Config<bool> Stm32LtdcL2Chromakeyen { get; private set; } = null!;
    public Config<Hex> Stm32LtdcL2Chromakey { get; private set; } = null!;
    public Config<bool> Stm32FbCmap { get; private set; } = null!;
    public Config<bool> Stm32FbTransparency { get; private set; } = null!;
    public Config<bool> Stm32LtdcRegdebug { get; private set; } = null!;
    public Config<bool> Stm32LtdcUseDsi { get; private set; } = null!;
    public Choice<SegmentLcdClockSource> SelectedSegmentLcdClockSource { get; private set; } = null!;

    internal Stm32LtdcMenu()
    {
        if (Symbols.Stm32Ltdc.Value)
        {
            SelectedLayer1ColorFormat = this.Choice<Layer1ColorFormat>(choice =>
            {
                choice.Prompt("Layer 1 color format");
                choice.Default(Layer1ColorFormat.Rgb565);

                if (Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.L8, "STM32_LTDC_L1_L8", "8 bpp L8 (8-bit CLUT)");
                }

                if (Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Al44, "STM32_LTDC_L1_AL44", "8 bpp AL44 (4-bit alpha + 4-bit CLUT)");
                }

                if (Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Al88, "STM32_LTDC_L1_AL88", "16 bpp AL88 (8-bit alpha + 8-bit CLUT)");
                }

                if (!Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Rgb565, "STM32_LTDC_L1_RGB565", "16 bpp RGB 565");
                }

                if (!Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Argb4444, "STM32_LTDC_L1_ARGB4444", "16 bpp ARGB 4444");
                }

                if (!Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Argb1555, "STM32_LTDC_L1_ARGB1555", "16 bpp ARGB 1555");
                }

                if (!Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Rgb888, "STM32_LTDC_L1_RGB888", "24 bpp RGB 888");
                }

                if (!Symbols.Stm32FbCmap.Value)
                {
                    choice.Option(Layer1ColorFormat.Argb8888, "STM32_LTDC_L1_ARGB8888", "32 bpp ARGB 8888");
                }
            });
        }

        if (Symbols.Stm32Ltdc.Value && Symbols.Stm32LtdcL2.Value)
        {
            SelectedLayer2TopLayerColorFormat = this.Choice<Layer2TopLayerColorFormat>(choice =>
            {
                choice.Prompt("Layer 2 (top layer) color format");
                choice.Default(Layer2TopLayerColorFormat.Rgb565);

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.L8))
                {
                    choice.Option(Layer2TopLayerColorFormat.L8, "STM32_LTDC_L2_L8", "8 bpp L8 (8-bit CLUT)");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Al44))
                {
                    choice.Option(Layer2TopLayerColorFormat.Al44, "STM32_LTDC_L2_AL44", "8 bpp AL44 (4-bit alpha + 4-bit CLUT)");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Al88))
                {
                    choice.Option(Layer2TopLayerColorFormat.Al88, "STM32_LTDC_L2_AL88", "16 bpp AL88 (8-bit alpha + 8-bit CLUT)");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Rgb565))
                {
                    choice.Option(Layer2TopLayerColorFormat.Rgb565, "STM32_LTDC_L2_RGB565", "16 bpp RGB 565");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Argb4444))
                {
                    choice.Option(Layer2TopLayerColorFormat.Argb4444, "STM32_LTDC_L2_ARGB4444", "16 bpp ARGB 4444");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Argb1555))
                {
                    choice.Option(Layer2TopLayerColorFormat.Argb1555, "STM32_LTDC_L2_ARGB1555", "16 bpp ARGB 1555");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Rgb888))
                {
                    choice.Option(Layer2TopLayerColorFormat.Rgb888, "STM32_LTDC_L2_RGB888", "24 bpp RGB 888");
                }

                if (SelectedLayer1ColorFormat.Is(Layer1ColorFormat.Argb8888))
                {
                    choice.Option(Layer2TopLayerColorFormat.Argb8888, "STM32_LTDC_L2_ARGB8888", "32 bpp ARGB 8888");
                }
            });
        }

        if (Symbols.Stm32Ltdc.Value)
        {
            Stm32LtdcBacklight = this.Config<bool>("STM32_LTDC_BACKLIGHT")
                .Prompt("Backlight support")
                .Default(true);

            Stm32LtdcDefbacklight = this.Config<Hex>("STM32_LTDC_DEFBACKLIGHT")
                .Prompt("Default backlight level")
                .Default(static () => RuleValue.From("0xf0"));

            Stm32LtdcBackcolor = this.Config<Hex>("STM32_LTDC_BACKCOLOR")
                .Prompt("Background color")
                .Default(static () => RuleValue.From("0x0"))
                .Help("This is the background color that will be used as the LTDC\nbackground layer color.  It is an RGB888 format value.");

            Stm32LtdcDither = this.Config<bool>("STM32_LTDC_DITHER")
                .Prompt("Dither support");

            if (Symbols.ArchChipStm32h7.Raw)
            {
                Stm32LtdcFbDoubleBuffer = this.Config<bool>("STM32_LTDC_FB_DOUBLE_BUFFER")
                    .Prompt("Enable double buffering")
                    .Default(false)
                    .Help("Enable double buffering to allow updates to the framebuffer while\nthe display is being refreshed.  This configuration requires two\nframebuffers: one active and one inactive.  When the display\nrefreshes, the active and inactive framebuffers are swapped,\nenabling smooth and flicker-free updates.");
            }

            if (Stm32LtdcDither.Value)
            {
                Stm32LtdcDitherRed = this.Config<int>("STM32_LTDC_DITHER_RED")
                    .Prompt("Dither red width")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(2)
                    .Help("This is the dither red width.");

                Stm32LtdcDitherGreen = this.Config<int>("STM32_LTDC_DITHER_GREEN")
                    .Prompt("Dither green width")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(2)
                    .Help("This is the dither green width.");

                Stm32LtdcDitherBlue = this.Config<int>("STM32_LTDC_DITHER_BLUE")
                    .Prompt("Dither blue width")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Default(2)
                    .Help("This is the dither blue width.");
            }

            Stm32LtdcFbBase = this.Config<Hex>("STM32_LTDC_FB_BASE")
                .Prompt("Framebuffer memory start address")
                .Default(static () => RuleValue.From("0"))
                .Help("If you are using the LTDC, then you must provide the address\nof the start of the framebuffer.  This address will typically\nbe in the SRAM or SDRAM memory region of the FSMC/FMC.");

            Stm32LtdcFbSize = this.Config<int>("STM32_LTDC_FB_SIZE")
                .Prompt("Framebuffer memory size (bytes)")
                .Default(0)
                .Help("Must be the whole size of the active LTDC layer.");

            Stm32LtdcL1Chromakeyen = this.Config<bool>("STM32_LTDC_L1_CHROMAKEYEN")
                .Prompt("Enable chromakey support for layer 1")
                .Default(true);

            Stm32LtdcL1Chromakey = this.Config<Hex>("STM32_LTDC_L1_CHROMAKEY")
                .Prompt("Layer L1 initial chroma key")
                .Default(static () => RuleValue.From("0x00000000"));

            Stm32LtdcL1Color = this.Config<Hex>("STM32_LTDC_L1_COLOR")
                .Prompt("Layer L1 default color")
                .Default(static () => RuleValue.From("0x00000000"));

            Stm32LtdcL2 = this.Config<bool>("STM32_LTDC_L2")
                .Prompt("Enable Layer 2 support")
                .Default(true);

            if (Stm32LtdcL2.Value)
            {
                Stm32LtdcL2Color = this.Config<Hex>("STM32_LTDC_L2_COLOR")
                    .Prompt("Layer L2 default color")
                    .Default(static () => RuleValue.From("0x00000000"));

                Stm32LtdcL2Chromakeyen = this.Config<bool>("STM32_LTDC_L2_CHROMAKEYEN")
                    .Prompt("Enable chromakey support for layer 2")
                    .Default(true);

                Stm32LtdcL2Chromakey = this.Config<Hex>("STM32_LTDC_L2_CHROMAKEY")
                    .Prompt("Layer L2 initial chroma key")
                    .Default(static () => RuleValue.From("0x00000000"));
            }

            Stm32FbCmap = this.Config<bool>("STM32_FB_CMAP")
                .Prompt("Color map support")
                .Default(true)
                .Help("Enabling color map support is necessary for LTDC L8 format.");
            if (Symbols.Stm32FbCmap.Value)
            {
                Symbols.FbCmap.Value = true;
            }

            if (Stm32FbCmap.Value)
            {
                Stm32FbTransparency = this.Config<bool>("STM32_FB_TRANSPARENCY")
                    .Prompt("Transparency color map support")
                    .Default(true)
                    .Help("Enabling transparency color map support is necessary for LTDC L8 format.");
                if (Symbols.Stm32FbTransparency.Value)
                {
                    Symbols.FbTransparency.Value = true;
                }
            }

            if (Symbols.Stm32CommonLegacy.Value && Symbols.DebugInfo.Value && Symbols.DebugLcd.Value || Symbols.Stm32CommonF7H7.Value)
            {
                Stm32LtdcRegdebug = this.Config<bool>("STM32_LTDC_REGDEBUG")
                    .Prompt("LTDC Register level debug")
                    .Help("Output detailed register-level LTDC device debug information.");
            }
        }

        if (Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Ltdc.Value && Symbols.Stm32Dsihost.Value)
        {
            Stm32LtdcUseDsi = this.Config<bool>("STM32_LTDC_USE_DSI")
                .Prompt("Use DSI as display connection")
                .Help("Select this if your display is connected via DSI.\nDeselect option if your display is connected via digital\nRGB+HSYNC+VSYNC");
        }

        if (Symbols.Stm32Lcd.Value)
        {
            SelectedSegmentLcdClockSource = this.Choice<SegmentLcdClockSource>(choice =>
            {
                choice.Prompt("Segment LCD Clock Source");
                choice.Default(SegmentLcdClockSource.Lseclock);

                choice.Option(SegmentLcdClockSource.Lsiclock, "LCD_LSICLOCK", "Internal Low Speed Clock");

                choice.Option(SegmentLcdClockSource.Lseclock, "LCD_LSECLOCK", "External Low Speed Clock");

                choice.Option(SegmentLcdClockSource.Hseclock, "LCD_HSECLOCK", "External High Speed Clock");
            });
        }
    }
}
