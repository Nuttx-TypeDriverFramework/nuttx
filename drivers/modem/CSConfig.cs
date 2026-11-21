using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Modem;

internal sealed class ModemMenu : Menu
{
    public Config<bool> Modem { get; private set; } = null!;
    public Config<bool> ModemUBlox { get; private set; } = null!;
    public Config<bool> ModemUBloxDebug { get; private set; } = null!;

    internal ModemMenu()
    {
        Modem = this.Config<bool>("MODEM", isMenu: true)
            .Prompt("Modem Support")
            .Default(false)
            .Help("Enable modem support.");

        if (Modem.Value)
        {
            if (Symbols.AllowBsdComponents.Value)
            {
                ModemUBlox = this.Config<bool>("MODEM_U_BLOX")
                    .Prompt("Enable u-blox modem driver")
                    .Default(false)
                    .Help("Compile the u-blox serial modem driver. The driver consists of\nthe upper half in the OS and the lower half with implementation\nin the chosen board.");
            }

            if (ModemUBlox.Value)
            {
                ModemUBloxDebug = this.Config<bool>("MODEM_U_BLOX_DEBUG")
                    .Prompt("Debug u-blox modem driver")
                    .Default(false)
                    .Help("Allow the u-blox modem driver print debug information.");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Modem.Alt1250.Alt1250Menu>();
        }
    }
}
