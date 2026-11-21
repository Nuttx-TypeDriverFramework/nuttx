using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32h2;

internal sealed class Esp32h2Menu : Menu
{

    internal Esp32h2Menu()
    {
        if (Symbols.ArchChipEsp32h2.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Common.Espressif.EspressifMenu>();
        }
    }
}
