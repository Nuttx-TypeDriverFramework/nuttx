using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Modem.Alt1250;

internal sealed class Alt1250Menu : Menu
{
    public Config<bool> ModemAlt1250 { get; private set; } = null!;
    public Config<bool> ModemAlt1250Restrictions { get; private set; } = null!;
    public Config<bool> ModemAlt1250DisablePv1 { get; private set; } = null!;
    public Config<bool> ModemAlt1250DisablePv4 { get; private set; } = null!;
    public Config<bool> ModemAlt1250AdditionalFunc { get; private set; } = null!;
    public Config<bool> ModemAlt1250LogAccess { get; private set; } = null!;
    public Config<bool> ModemAlt1250Debug { get; private set; } = null!;

    internal Alt1250Menu()
    {
        ModemAlt1250 = this.Config<bool>("MODEM_ALT1250", isMenu: true)
            .Prompt("ALT1250 modem support")
            .Default(false)
            .Help("Enable driver for the ALT1250 modem.");
        if (Symbols.ModemAlt1250.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.Net.Value = true;
            Symbols.NetdevModemLteIoctl.Value = true;
        }

        if (ModemAlt1250.Value)
        {
            ModemAlt1250Restrictions = this.Config<bool>("MODEM_ALT1250_RESTRICTIONS", isMenu: true)
                .Prompt("ALT1250 modem restrictions [Attention. See help]")
                .Default(false)
                .Help("Enable restrict the modem function is at your own risk.\nIf you don't have enough knowledge of this firmware,\nyou may get unexpected situation.");

            if (ModemAlt1250Restrictions.Value)
            {
                ModemAlt1250DisablePv1 = this.Config<bool>("MODEM_ALT1250_DISABLE_PV1")
                    .Prompt("Disable PV1")
                    .Default(false)
                    .Help("Enable restrict the modem function is at your own risk.\nIf you don't have enough knowledge of this firmware,\nyou may get unexpected situation.");

                ModemAlt1250DisablePv4 = this.Config<bool>("MODEM_ALT1250_DISABLE_PV4")
                    .Prompt("Disable PV4")
                    .Default(false)
                    .Help("Enable restrict the modem function is at your own risk.\nIf you don't have enough knowledge of this firmware,\nyou may get unexpected situation.");
            }

            ModemAlt1250AdditionalFunc = this.Config<bool>("MODEM_ALT1250_ADDITIONAL_FUNC")
                .Default(false);

            ModemAlt1250LogAccess = this.Config<bool>("MODEM_ALT1250_LOG_ACCESS")
                .Prompt("Enable modem log access")
                .Default(false)
                .Help("Enables the feature to access the modem logs.");

            ModemAlt1250Debug = this.Config<bool>("MODEM_ALT1250_DEBUG")
                .Prompt("Enable debug mode for ALT1250 modem driver")
                .Default(false)
                .Help("Allow the ALT1250 modem driver print debug information.");
        }
    }
}
