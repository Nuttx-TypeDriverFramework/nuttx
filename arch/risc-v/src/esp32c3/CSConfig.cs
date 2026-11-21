using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c3;

internal sealed class Esp32c3Menu : Menu
{

    internal Esp32c3Menu()
    {
        if (Symbols.ArchChipEsp32c3.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Common.Espressif.EspressifMenu>();
        }
    }
}
