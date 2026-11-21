using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3WsLcd128;

internal sealed class Esp32s3WsLcd128Menu : Menu
{
    public enum BoardVariant { Notouch, Touch }
    public Choice<BoardVariant> SelectedBoardVariant { get; private set; } = null!;

    internal Esp32s3WsLcd128Menu()
    {
        if (Symbols.ArchBoardEsp32s3WsLcd128.Value)
        {
            SelectedBoardVariant = this.Choice<BoardVariant>(choice =>
            {
                choice.Prompt("BOARD VARIANT");
                choice.Default(BoardVariant.Notouch);
                choice.Help("There are two variants of the board with [1] and without [2] touch screen.\nThese boards also have slightly different signals and capabilities.\nNon-touch variant has two connectors with many more GPIO available.\n\n[1] https://www.waveshare.com/esp32-s3-touch-lcd-1.28.htm\n[2] https://www.waveshare.com/esp32-s3-lcd-1.28.htm\n\nNOTE: Touch screen driver is not yet implemented!");

                choice.Option(BoardVariant.Notouch, "ARCH_BOARD_ESP32S3_WS_LCD128_NOTOUCH", "NO-TOUCH ESP32-S3-LCD-1.28")
                    .Help("Mark this choice if your board has no touch screen module installed.\nwww.waveshare.com/esp32-s3-lcd-1.28.htm");
                if (choice.Is(BoardVariant.Notouch))
                {
                    Symbols.Lcd.Value = true;
                }

                choice.Option(BoardVariant.Touch, "ARCH_BOARD_ESP32S3_WS_LCD128_TOUCH", "TOUCH ESP32-S3-Touch-LCD-1.28")
                    .Help("Mark this choice if your board has touch screen module installed.\nwww.waveshare.com/esp32-s3-touch-lcd-1.28.htm\n\nNOTE: Touch screen driver is not yet implemented!");
            });
        }
    }
}
