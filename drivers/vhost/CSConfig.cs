using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Vhost;

internal sealed class VhostMenu : Menu
{
    public Config<bool> DriversVhost { get; private set; } = null!;
    public Config<bool> DriversVhostRng { get; private set; } = null!;
    public Config<bool> DriversVhostRpmsg { get; private set; } = null!;

    internal VhostMenu()
    {
        DriversVhost = this.Config<bool>("DRIVERS_VHOST")
            .Default(false);
        if (Symbols.DriversVhost.Value)
        {
            Symbols.Openamp.Value = true;
            Symbols.SchedWorkqueue.Value = true;
        }

        DriversVhostRng = this.Config<bool>("DRIVERS_VHOST_RNG")
            .Prompt("Virtual Host Rng Device Support")
            .Default(false);
        if (Symbols.DriversVhostRng.Value)
        {
            Symbols.DriversVhost.Value = true;
        }

        DriversVhostRpmsg = this.Config<bool>("DRIVERS_VHOST_RPMSG")
            .Prompt("Virtual Host Rpmsg Device Support")
            .Default(false);
        if (Symbols.DriversVhostRpmsg.Value)
        {
            Symbols.RpmsgVirtio.Value = true;
            Symbols.DriversVhost.Value = true;
        }
    }
}
