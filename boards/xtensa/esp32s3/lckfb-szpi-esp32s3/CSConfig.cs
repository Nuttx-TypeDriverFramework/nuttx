using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.LckfbSzpiEsp32s3;

internal sealed class LckfbSzpiEsp32s3Menu : Menu
{
    public Config<int> ArchBoardEsp32s3LckfbSzpiDisplayXres { get; private set; } = null!;
    public Config<int> ArchBoardEsp32s3LckfbSzpiDisplayYres { get; private set; } = null!;
    public Config<bool> ArchBoardEsp32s3LckfbSzpiTouchscreenMirrory { get; private set; } = null!;
    public Config<bool> ArchBoardEsp32s3LckfbSzpiTouchscreenSwapxy { get; private set; } = null!;

    internal LckfbSzpiEsp32s3Menu()
    {
        if (Symbols.ArchBoardEsp32s3LckfbSzpi.Value)
        {
            if (Symbols.LcdSt7789.Value)
            {
                ArchBoardEsp32s3LckfbSzpiDisplayXres = this.Config<int>("ARCH_BOARD_ESP32S3_LCKFB_SZPI_DISPLAY_XRES")
                    .Default(static () => Symbols.LcdSt7789Xres.Raw);
            }

            if (Symbols.LcdSt7789.Value)
            {
                ArchBoardEsp32s3LckfbSzpiDisplayYres = this.Config<int>("ARCH_BOARD_ESP32S3_LCKFB_SZPI_DISPLAY_YRES")
                    .Default(static () => Symbols.LcdSt7789Yres.Raw);
            }

            if (Symbols.InputTouchscreen.Value)
            {
                ArchBoardEsp32s3LckfbSzpiTouchscreenMirrory = this.Config<bool>("ARCH_BOARD_ESP32S3_LCKFB_SZPI_TOUCHSCREEN_MIRRORY")
                    .Prompt("SZPI-ESP32-S3 Touchscreen mirror Y");
            }

            if (Symbols.InputTouchscreen.Value)
            {
                ArchBoardEsp32s3LckfbSzpiTouchscreenSwapxy = this.Config<bool>("ARCH_BOARD_ESP32S3_LCKFB_SZPI_TOUCHSCREEN_SWAPXY")
                    .Prompt("SZPI-ESP32-S3 Touchscreen sway X/Y");
            }
        }
    }
}
