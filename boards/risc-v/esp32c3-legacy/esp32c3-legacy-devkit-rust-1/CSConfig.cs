using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Esp32c3LegacyDevkitRust1;

internal sealed class Esp32c3LegacyDevkitRust1Menu : Menu
{
    public Config<bool> Esp32c3DevkitRust1RunIram { get; private set; } = null!;

    internal Esp32c3LegacyDevkitRust1Menu()
    {
        if (Symbols.ArchBoardEsp32c3LegacyDevkitRust1.Value)
        {
            Esp32c3DevkitRust1RunIram = this.Config<bool>("ESP32C3_DEVKIT_RUST1_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false);
        }
    }
}
