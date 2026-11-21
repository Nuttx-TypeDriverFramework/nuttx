using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Esp32s3Devkit;

internal sealed class Esp32s3DevkitMenu : Menu
{
    public enum Esp32S3DevKitC1Version { V10, V11 }
    public Choice<Esp32S3DevKitC1Version> SelectedEsp32S3DevKitC1Version { get; private set; } = null!;

    internal Esp32s3DevkitMenu()
    {
        if (Symbols.ArchBoardEsp32s3Devkit.Value)
        {
            SelectedEsp32S3DevKitC1Version = this.Choice<Esp32S3DevKitC1Version>(choice =>
            {
                choice.Prompt("ESP32-S3-DevKitC-1 version");
                choice.Default(Esp32S3DevKitC1Version.V10);

                choice.Option(Esp32S3DevKitC1Version.V10, "ESP32S3_DEVKITC_1_V10", "ESP32-S3-DevKitC-1 v1.0");

                choice.Option(Esp32S3DevKitC1Version.V11, "ESP32S3_DEVKITC_1_V11", "ESP32-S3-DevKitC-1 v1.1");
            });
        }
    }
}
