using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers;

internal sealed class DriversMenu : Menu
{

    internal DriversMenu()
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Crypto.CryptoMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.TypedMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Loop.LoopMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Bch.BchMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Misc.MiscMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Mtd.MtdMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Net.NetMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Note.NoteMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Pipes.PipesMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Syslog.SyslogMenu>();

        this.Mount(ConfigMount.PlatformDrivers);

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Usrsock.UsrsockMenu>();
    }
}
