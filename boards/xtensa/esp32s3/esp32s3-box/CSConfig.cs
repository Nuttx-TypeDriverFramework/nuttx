using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Box;

internal sealed class Esp32s3BoxMenu : Menu
{
    public enum Esp32S3BoxVersion { Box, Box3 }
    public Choice<Esp32S3BoxVersion> SelectedEsp32S3BoxVersion { get; private set; } = null!;
    public Config<bool> Esp32s3BoxLcd { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreen { get; private set; } = null!;
    public Esp32s3BoxBoardTouchscreenConfigurationMenu BoardTouchscreenConfiguration { get; private set; } = null!;

    internal Esp32s3BoxMenu()
    {
        if (Symbols.ArchBoardEsp32s3Box.Value)
        {
            SelectedEsp32S3BoxVersion = this.Choice<Esp32S3BoxVersion>(choice =>
            {
                choice.Prompt("ESP32-S3-BOX Version");
                choice.Default(Esp32S3BoxVersion.Box3);

                choice.Option(Esp32S3BoxVersion.Box, "ESP32_S3_BOX", "ESP32-S3-BOX(old)");

                choice.Option(Esp32S3BoxVersion.Box3, "ESP32_S3_BOX_3", "ESP32-S3-BOX-3");
            });

            Esp32s3BoxLcd = this.Config<bool>("ESP32S3_BOX_LCD")
                .Prompt("Enable ESP32-S3 LCD")
                .Default(false)
                .Help("Enable board LCD support, IC is:\n\n        ESP32-S3-BOX:   ST7789V\n        ESP32-S3-BOX-3: ILI9342C");
            if (Symbols.Esp32s3BoxLcd.Value)
            {
                Symbols.Esp32s3Spi2.Value = true;
                Symbols.Lcd.Value = true;
                Symbols.LcdDev.Value = true;
                Symbols.LcdSt7789.Value = true;
            }

            Esp32s3BoardTouchscreen = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN")
                .Prompt("Enable Board Touchscreen")
                .Default(false)
                .Help("Enable board touchscreen support, IC is:\n\n        ESP32-S3-BOX:   TT21100\n        ESP32-S3-BOX-3: GT911");
            if (Symbols.Esp32s3BoardTouchscreen.Value)
            {
                Symbols.Esp32s3I2c0.Value = true;
                Symbols.Input.Value = true;
                Symbols.InputTouchscreen.Value = true;
            }

            if (Esp32s3BoardTouchscreen.Value)
            {
                BoardTouchscreenConfiguration = this.Add(new Esp32s3BoxBoardTouchscreenConfigurationMenu());
            }
        }
    }
}

internal sealed class Esp32s3BoxBoardTouchscreenConfigurationMenu : Menu
{
    public Config<string> Esp32s3BoardTouchscreenPath { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenWidth { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenHeight { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenSampleCaches { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenSampleDelays { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreenXMirror { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreenYMirror { get; private set; } = null!;

    internal Esp32s3BoxBoardTouchscreenConfigurationMenu() : base("Board Touchscreen Configuration")
    {
        Esp32s3BoardTouchscreenPath = this.Config<string>("ESP32S3_BOARD_TOUCHSCREEN_PATH")
            .Prompt("Touchscreen Path for VFS")
            .Default("/dev/input0");

        if (Symbols.Esp32S3Box.Value)
        {
            Esp32s3BoardTouchscreenWidth = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_WIDTH")
                .Prompt("Touchscreen Width")
                .Default(320);
        }

        if (Symbols.Esp32S3Box.Value)
        {
            Esp32s3BoardTouchscreenHeight = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_HEIGHT")
                .Prompt("Touchscreen Height")
                .Default(240);
        }

        Esp32s3BoardTouchscreenSampleCaches = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_SAMPLE_CACHES")
            .Prompt("Touchscreen Sample Cache Number")
            .Default(64);

        Esp32s3BoardTouchscreenSampleDelays = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_SAMPLE_DELAYS")
            .Prompt("Touchscreen Sample Delay Ticks")
            .Default(20);

        if (Symbols.Esp32S3Box.Value)
        {
            Esp32s3BoardTouchscreenXMirror = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN_X_MIRROR")
                .Prompt("Touchscreen X Mirror")
                .Default(true);
        }

        if (Symbols.Esp32S3Box.Value)
        {
            Esp32s3BoardTouchscreenYMirror = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN_Y_MIRROR")
                .Prompt("Touchscreen Y Mirror")
                .Default(false);
        }
    }
}
