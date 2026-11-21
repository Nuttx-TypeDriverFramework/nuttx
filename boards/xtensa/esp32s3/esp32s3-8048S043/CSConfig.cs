using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s38048S043;

internal sealed class Esp32s38048s043Menu : Menu
{
    public Config<bool> Esp32s3BoardLcd { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreen { get; private set; } = null!;
    public Esp32s38048s043BoardTouchscreenConfigurationMenu BoardTouchscreenConfiguration { get; private set; } = null!;

    internal Esp32s38048s043Menu()
    {
        if (Symbols.ArchBoardEsp32s38048S043.Value)
        {
            if (Symbols.Esp32s3Lcd.Value)
            {
                Esp32s3BoardLcd = this.Config<bool>("ESP32S3_BOARD_LCD")
                    .Prompt("Enable Board LCD")
                    .Default(false)
                    .Help("Enable board LCD support.");
            }

            Esp32s3BoardTouchscreen = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN")
                .Prompt("Enable Board Touchscreen")
                .Default(false)
                .Help("Enable board touchscreen support, IC is: GT911");
            if (Symbols.Esp32s3BoardTouchscreen.Value)
            {
                Symbols.Esp32s3I2c0.Value = true;
                Symbols.Input.Value = true;
                Symbols.InputTouchscreen.Value = true;
                Symbols.InputGt9xx.Value = true;
            }

            if (Esp32s3BoardTouchscreen.Value)
            {
                BoardTouchscreenConfiguration = this.Add(new Esp32s38048s043BoardTouchscreenConfigurationMenu());
            }
        }
    }
}

internal sealed class Esp32s38048s043BoardTouchscreenConfigurationMenu : Menu
{
    public Config<string> Esp32s3BoardTouchscreenPath { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenWidth { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenHeight { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenSampleCaches { get; private set; } = null!;
    public Config<int> Esp32s3BoardTouchscreenSampleDelays { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreenXMirror { get; private set; } = null!;
    public Config<bool> Esp32s3BoardTouchscreenYMirror { get; private set; } = null!;

    internal Esp32s38048s043BoardTouchscreenConfigurationMenu() : base("Board Touchscreen Configuration")
    {
        Esp32s3BoardTouchscreenPath = this.Config<string>("ESP32S3_BOARD_TOUCHSCREEN_PATH")
            .Prompt("Touchscreen Path for VFS")
            .Default("/dev/input0");

        if (Symbols.Esp32s38048S043.Raw)
        {
            Esp32s3BoardTouchscreenWidth = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_WIDTH")
                .Prompt("Touchscreen Width")
                .Default(800);
        }

        if (Symbols.Esp32s38048S043.Raw)
        {
            Esp32s3BoardTouchscreenHeight = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_HEIGHT")
                .Prompt("Touchscreen Height")
                .Default(480);
        }

        Esp32s3BoardTouchscreenSampleCaches = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_SAMPLE_CACHES")
            .Prompt("Touchscreen Sample Cache Number")
            .Default(64);

        Esp32s3BoardTouchscreenSampleDelays = this.Config<int>("ESP32S3_BOARD_TOUCHSCREEN_SAMPLE_DELAYS")
            .Prompt("Touchscreen Sample Delay Ticks")
            .Default(20);

        if (Symbols.Esp32s38048S043.Raw)
        {
            Esp32s3BoardTouchscreenXMirror = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN_X_MIRROR")
                .Prompt("Touchscreen X Mirror")
                .Default(true);
        }

        if (Symbols.Esp32s38048S043.Raw)
        {
            Esp32s3BoardTouchscreenYMirror = this.Config<bool>("ESP32S3_BOARD_TOUCHSCREEN_Y_MIRROR")
                .Prompt("Touchscreen Y Mirror")
                .Default(false);
        }
    }
}
