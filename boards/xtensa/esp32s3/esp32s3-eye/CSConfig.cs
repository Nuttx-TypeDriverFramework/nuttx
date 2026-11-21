using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Eye;

internal sealed class Esp32s3EyeMenu : Menu
{
    public Config<bool> Esp32s3EyeLcd { get; private set; } = null!;

    internal Esp32s3EyeMenu()
    {
        if (Symbols.ArchBoardEsp32s3Eye.Value)
        {
            Esp32s3EyeLcd = this.Config<bool>("ESP32S3_EYE_LCD")
                .Prompt("Enable ESP32-S3 LCD")
                .Default(false)
                .Help("Enable board LCD support, IC is LCD_ST7789V.");
            if (Symbols.Esp32s3EyeLcd.Value)
            {
                Symbols.Esp32s3Spi2.Value = true;
                Symbols.SpiCmddata.Value = true;
                Symbols.Lcd.Value = true;
                Symbols.LcdDev.Value = true;
                Symbols.LcdSt7789.Value = true;
            }
        }
    }
}
