using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c6;

internal sealed class Esp32c6Menu : Menu
{
    public enum Esp32C6ChipSelection { Esp32c6x, Esp32c6fx4, Esp32c6mini1, Esp32c6wroom1 }
    public Choice<Esp32C6ChipSelection> SelectedEsp32C6ChipSelection { get; private set; } = null!;

    internal Esp32c6Menu()
    {
        if (Symbols.ArchChipEsp32c6.Value)
        {
            this.Comment("ESP32-C6 Configuration Options");

            if (Symbols.ArchChipEsp32c6.Value)
            {
                SelectedEsp32C6ChipSelection = this.Choice<Esp32C6ChipSelection>(choice =>
                {
                    choice.Prompt("ESP32-C6 Chip Selection");
                    choice.Default(Esp32C6ChipSelection.Esp32c6wroom1);

                    choice.Option(Esp32C6ChipSelection.Esp32c6x, "ARCH_CHIP_ESP32C6X", "ESP32-C6")
                        .Help("ESP32 chip with a single RISC-V IMC core, no embedded Flash memory");

                    choice.Option(Esp32C6ChipSelection.Esp32c6fx4, "ARCH_CHIP_ESP32C6FX4", "ESP32-C6Fx4")
                        .Help("ESP32 chip with a single RISC-V IMC core, 4 MB of in-package Flash memory");

                    choice.Option(Esp32C6ChipSelection.Esp32c6mini1, "ARCH_CHIP_ESP32C6MINI1", "ESP32-C6-MINI-1")
                        .Help("Generic module with an embedded ESP32-C6Fx4 chip");

                    choice.Option(Esp32C6ChipSelection.Esp32c6wroom1, "ARCH_CHIP_ESP32C6WROOM1", "ESP32-C6-WROOM-1")
                        .Help("Generic module with an embedded ESP32-C6 chip, 4/8 MB of Flash memory");
                });
            }

            if (SelectedEsp32C6ChipSelection.Is(Esp32C6ChipSelection.Esp32c6x))
            {
                this.Comment("Selected ESP32-C6 chip without embedded Flash, an external Flash memory is required.");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Common.Espressif.EspressifMenu>();
        }
    }
}
