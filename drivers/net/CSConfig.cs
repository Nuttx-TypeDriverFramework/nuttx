using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Net;

internal sealed class NetMenu : Menu
{
    public Config<bool> Netdevices { get; private set; } = null!;
    public Config<bool> NetdevTelnet { get; private set; } = null!;
    public Config<int> TelnetRxbufferSize { get; private set; } = null!;
    public Config<int> TelnetTxbufferSize { get; private set; } = null!;
    public Config<int> TelnetMaxlclients { get; private set; } = null!;
    public Config<bool> TelnetSupportNaws { get; private set; } = null!;
    public Config<bool> TelnetDumpbuffer { get; private set; } = null!;

    internal NetMenu()
    {
        if (Symbols.Net.Value)
        {
            Netdevices = this.Config<bool>("NETDEVICES", isMenu: true)
                .Prompt("Network Device/PHY Support")
                .Default(true)
                .Help("Network interface driver and PHY selections.  This options enables\nselection of drivers for external Ethernet MAC chips.  The majority\nof MCUs, however, have built-in, internal Ethernet MAC peripherals\nand that Ethernet support is selected in the MCU-specific\nconfiguration menus.\n\nMost Ethernet MAC drivers, whether internal or external, will\nrequire configuration of an external PHY device.  That external PHY\ndevice is also selected via this menu.");
        }

        if (Netdevices.Value)
        {
            this.Comment("Upper-half Network Device Driver Options");

            this.Comment("General Ethernet MAC Driver Options");

            if (Symbols.Net.Value && Symbols.NetTcp.Value)
            {
                NetdevTelnet = this.Config<bool>("NETDEV_TELNET")
                    .Prompt("Telnet driver")
                    .Default(false)
                    .Help("The Telnet driver generates a character driver instance to support a\nTelnet session.  This driver is used by the Telnet daemon.  The\nTelnet daemon will instantiate a new Telnet driver to support\nstandard I/O on the new Telnet session.");
            }

            if (NetdevTelnet.Value)
            {
                TelnetRxbufferSize = this.Config<int>("TELNET_RXBUFFER_SIZE")
                    .Prompt("Telnet RX buffer size")
                    .Default(256);

                TelnetTxbufferSize = this.Config<int>("TELNET_TXBUFFER_SIZE")
                    .Prompt("Telnet TX buffer size")
                    .Default(256);

                TelnetMaxlclients = this.Config<int>("TELNET_MAXLCLIENTS")
                    .Prompt("Maximum Telnet clients")
                    .Default(8)
                    .Help("The maximum number of Telnet clients tasks is limited by this\nnumber.  This limitation is somewhat artificial since it only\ndetermines the size of a fixed-size, preallocated, internal array.");

                TelnetSupportNaws = this.Config<bool>("TELNET_SUPPORT_NAWS")
                    .Prompt("Support NAWS (Negotiate About Window Size)")
                    .Default(false);

                if (Symbols.DebugNet.Value)
                {
                    TelnetDumpbuffer = this.Config<bool>("TELNET_DUMPBUFFER")
                        .Prompt("Dump Telnet buffers")
                        .Default(false);
                }
            }

            this.Comment("External Ethernet MAC Device Support");
        }
    }
}
