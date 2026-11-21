using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3LcdEv;

internal sealed class Esp32s3LcdEvMenu : Menu
{
    public enum Esp32s3LcdEvBoardVersion { V14, V15 }
    public Choice<Esp32s3LcdEvBoardVersion> SelectedEsp32s3LcdEvBoardVersion { get; private set; } = null!;
    public Config<bool> Esp32s3BoardIoexpander { get; private set; } = null!;
    public Config<bool> Esp32s3BoardLcd { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchpad { get; private set; } = null!;

    internal Esp32s3LcdEvMenu()
    {
        if (Symbols.ArchBoardEsp32s3LcdEv.Value)
        {
            SelectedEsp32s3LcdEvBoardVersion = this.Choice<Esp32s3LcdEvBoardVersion>("ESP32S3_LCD_EV_BOARD_VERSION", choice =>
            {
                choice.Prompt("ESP32-S3-LCD-EV-BOARD version");
                choice.Default(Esp32s3LcdEvBoardVersion.V14, when: static () => Symbols.ArchChipEsp32s3wroom2n16r8v.Value);
                choice.Default(Esp32s3LcdEvBoardVersion.V15, when: static () => Symbols.ArchChipEsp32s3wroom1n16r16v.Value);

                if (Symbols.ArchChipEsp32s3wroom2n16r8v.Value)
                {
                    choice.Option(Esp32s3LcdEvBoardVersion.V14, "ESP32S3_LCD_EV_BOARD_V14", "ESP32-S3-LCD-EV-BOARD v1.4");
                }

                if (Symbols.ArchChipEsp32s3wroom1n16r16v.Value)
                {
                    choice.Option(Esp32s3LcdEvBoardVersion.V15, "ESP32S3_LCD_EV_BOARD_V15", "ESP32-S3-LCD-EV-BOARD v1.5");
                }
            });

            if (Symbols.Esp32s3BoardI2c.Value)
            {
                Esp32s3BoardIoexpander = this.Config<bool>("ESP32S3_BOARD_IOEXPANDER")
                    .Prompt("Enable Board IO Expander")
                    .Default(false)
                    .Help("Enable board IO expander support, IC is TC9554.");
            }

            if (Symbols.Esp32s3Lcd.Value)
            {
                Esp32s3BoardLcd = this.Config<bool>("ESP32S3_BOARD_LCD")
                    .Prompt("Enable Board LCD")
                    .Default(false)
                    .Help("Enable board LCD support, IC is GC9503CV.");
                if (Symbols.Esp32s3BoardLcd.Value)
                {
                    Symbols.Esp32s3BoardIoexpander.Value = true;
                }
            }

            if (Symbols.Esp32s3BoardI2c.Value)
            {
                Esp32s3BoardTouchpad = this.Config<bool>("ESP32S3_BOARD_TOUCHPAD")
                    .Prompt("Enable Board Touchpad")
                    .Default(false)
                    .Help("Enable board touchpad support, IC is FT5X06.");
            }
        }
    }
}
