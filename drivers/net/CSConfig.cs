using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Net;

internal sealed class NetMenu : Menu
{
    public enum DM90x0BusWidth { Buswidth8, Buswidth16, Buswidth32 }
    public enum DM90x0Mode { Auto, Value10mhd, Value10mfd, Value100mhd, Value100mfd }
    public enum ManagementBusForTheKzs9477Switch { I2c, Spi }
    public enum Lan9250Interface { Spi, Sqi }
    public enum BoardPhySelectionEth0 { None, Multi, Am79c874, Ar8031, Ks8721, Ksz8041, Ksz8051, Ksz8061, Ksz8081, KSZ90x1, Dp83848c, Dp83825i, Tja1100, Tja1101, Tja1103, Lan8720, Lan8740, Lan8740a, Lan8742a, Rtl8211f, Dm9161, Yt8512 }
    public enum BoardPhySelectionEth1 { None, Am79c874, Ks8721, Ksz8041, Ksz8051, Ksz8081, KSZ90x1, Dp83848c, Dp83825i, Tja1100, Tja1101, Lan8720, Rtl8211f, Dm9161, Yt8512 }
    public enum AutomotiveEthernet100baseT1MasterSlaveMode { Master, Slave }
    public Config<bool> Netdevices { get; private set; } = null!;
    public Config<bool> NetdevWirelessHandler { get; private set; } = null!;
    public Config<bool> MdioBus { get; private set; } = null!;
    public Config<bool> MdioClause45 { get; private set; } = null!;
    public Config<bool> NetRpmsgDrv { get; private set; } = null!;
    public Config<int> NetRpmsgPriority { get; private set; } = null!;
    public Config<int> NetRpmsgStacksize { get; private set; } = null!;
    public Config<bool> NetRpmsgDrvServer { get; private set; } = null!;
    public Config<bool> NetdevTelnet { get; private set; } = null!;
    public Config<int> TelnetRxbufferSize { get; private set; } = null!;
    public Config<int> TelnetTxbufferSize { get; private set; } = null!;
    public Config<int> TelnetMaxlclients { get; private set; } = null!;
    public Config<bool> TelnetSupportNaws { get; private set; } = null!;
    public Config<bool> TelnetDumpbuffer { get; private set; } = null!;
    public Config<bool> NetdevStatistics { get; private set; } = null!;
    public Config<int> NetdevStatisticsLogPeriod { get; private set; } = null!;
    public Config<bool> NetDumppacket { get; private set; } = null!;
    public Config<bool> NetDM90x0 { get; private set; } = null!;
    public Config<Hex> Dm9xBase { get; private set; } = null!;
    public Config<int> Dm9xIrq { get; private set; } = null!;
    public Choice<DM90x0BusWidth> SelectedDM90x0BusWidth { get; private set; } = null!;
    public Config<bool> Dm9xChecksum { get; private set; } = null!;
    public Config<bool> Dm9xEtrans { get; private set; } = null!;
    public Choice<DM90x0Mode> SelectedDM90x0Mode { get; private set; } = null!;
    public Config<int> Dm9xNinterfaces { get; private set; } = null!;
    public Config<bool> Enc28j60 { get; private set; } = null!;
    public Config<int> Enc28j60Ninterfaces { get; private set; } = null!;
    public Config<int> Enc28j60Spimode { get; private set; } = null!;
    public Config<int> Enc28j60Frequency { get; private set; } = null!;
    public Config<bool> Enc28j60Halfdupplex { get; private set; } = null!;
    public Config<bool> Enc28j60Dumppacket { get; private set; } = null!;
    public Config<bool> Enc28j60Regdebug { get; private set; } = null!;
    public Config<bool> Encx24j600 { get; private set; } = null!;
    public Config<int> Encx24j600Ninterfaces { get; private set; } = null!;
    public Config<int> Encx24j600Spimode { get; private set; } = null!;
    public Config<int> Encx24j600Frequency { get; private set; } = null!;
    public Config<int> Encx24j600Nrxdescr { get; private set; } = null!;
    public Config<bool> Encx24j600Dumppacket { get; private set; } = null!;
    public Config<bool> Encx24j600Regdebug { get; private set; } = null!;
    public Config<bool> NetFtmac100 { get; private set; } = null!;
    public Config<Hex> Ftmac100Base { get; private set; } = null!;
    public Config<int> Ftmac100Irq { get; private set; } = null!;
    public Config<int> Ftmac100RxDesc { get; private set; } = null!;
    public Config<int> Ftmac100TxDesc { get; private set; } = null!;
    public Config<Hex> Ftmac100Mac0EnvAddr { get; private set; } = null!;
    public Config<bool> NetLan91c111 { get; private set; } = null!;
    public Config<bool> NetSkeleton { get; private set; } = null!;
    public Config<int> NetSkeletonIrq { get; private set; } = null!;
    public Config<int> NetSkeletonNinterfaces { get; private set; } = null!;
    public Config<bool> NetW5500 { get; private set; } = null!;
    public Config<int> NetW5500Ninterfaces { get; private set; } = null!;
    public Config<bool> NetKsz9477 { get; private set; } = null!;
    public Choice<ManagementBusForTheKzs9477Switch> SelectedManagementBusForTheKzs9477Switch { get; private set; } = null!;
    public Config<bool> NetKsz9477PortVlan { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanPhy1 { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanPhy2 { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanPhy3 { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanPhy4 { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanPhy5 { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanRmii { get; private set; } = null!;
    public Config<Hex> NetKsz9477PortVlanSgmii { get; private set; } = null!;
    public Config<bool> NetKsz9477PortSniff { get; private set; } = null!;
    public Config<bool> NetLan9250 { get; private set; } = null!;
    public Choice<Lan9250Interface> SelectedLan9250Interface { get; private set; } = null!;
    public Config<bool> Lan9250SpiExclusive { get; private set; } = null!;
    public Config<int> Lan9250Spimode { get; private set; } = null!;
    public Config<int> Lan9250Frequency { get; private set; } = null!;
    public Config<bool> Lan9250Halfdupplex { get; private set; } = null!;
    public Config<bool> Lan9250Dumppacket { get; private set; } = null!;
    public Config<bool> Lan9250Regdebug { get; private set; } = null!;
    public Choice<BoardPhySelectionEth0> SelectedBoardPhySelectionEth0 { get; private set; } = null!;
    public Choice<BoardPhySelectionEth1> SelectedBoardPhySelectionEth1 { get; private set; } = null!;
    public Config<bool> ArchPhy100baseT1 { get; private set; } = null!;
    public Choice<AutomotiveEthernet100baseT1MasterSlaveMode> SelectedAutomotiveEthernet100baseT1MasterSlaveMode { get; private set; } = null!;
    public Config<bool> NetdevPhyDebug { get; private set; } = null!;
    public Config<bool> DriversWifiSim { get; private set; } = null!;
    public Config<string> WifiSimConfdir { get; private set; } = null!;
    public Config<int> WifiSimNumber { get; private set; } = null!;
    public Config<bool> NetE1000 { get; private set; } = null!;
    public Config<int> NetE1000Txdesc { get; private set; } = null!;
    public Config<int> NetE1000Rxdesc { get; private set; } = null!;
    public Config<int> NetE1000Rxspare { get; private set; } = null!;
    public Config<bool> NetIgb { get; private set; } = null!;
    public Config<int> NetIgbTxdesc { get; private set; } = null!;
    public Config<int> NetIgbRxdesc { get; private set; } = null!;
    public Config<int> NetIgbRxspare { get; private set; } = null!;
    public Config<int> NetIgbIntInterval { get; private set; } = null!;
    public Config<bool> NetIgc { get; private set; } = null!;
    public Config<int> NetIgcTxdesc { get; private set; } = null!;
    public Config<int> NetIgcRxdesc { get; private set; } = null!;
    public Config<int> NetIgcRxspare { get; private set; } = null!;
    public Config<int> NetIgcIntInterval { get; private set; } = null!;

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

            if (Symbols.NetdevWirelessIoctl.Value)
            {
                NetdevWirelessHandler = this.Config<bool>("NETDEV_WIRELESS_HANDLER")
                    .Prompt("Support wireless handler in upper-half driver")
                    .Default(true)
                    .Help("Enable the wireless handler support in upper-half driver.");
            }

            MdioBus = this.Config<bool>("MDIO_BUS", isMenu: true)
                .Prompt("Upper-half MDIO Bus Driver Options")
                .Default(true);

            if (MdioBus.Value)
            {
                this.Comment("IEEE 802.3 Ethernet MDIO Clauses Support");

                MdioClause45 = this.Config<bool>("MDIO_CLAUSE_45")
                    .Prompt("MDIO bus supports Clause 45")
                    .Default(false);
            }

            this.Comment("General Ethernet MAC Driver Options");

            if (Symbols.Rpmsg.Value)
            {
                NetRpmsgDrv = this.Config<bool>("NET_RPMSG_DRV")
                    .Prompt("RPMSG net driver")
                    .Help("Use the RPMSG as net device, transfer packet between remoteproc.");
                if (Symbols.NetRpmsgDrv.Value)
                {
                    Symbols.ArchHaveNetdevStatistics.Value = true;
                }
            }

            if (NetRpmsgDrv.Value)
            {
                NetRpmsgPriority = this.Config<int>("NET_RPMSG_PRIORITY")
                    .Prompt("net prmsg priority")
                    .Default(100)
                    .Help("The priority for net rmpsg task.");

                NetRpmsgStacksize = this.Config<int>("NET_RPMSG_STACKSIZE")
                    .Prompt("net RPMSG stack size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("The stack size allocated for the net RPMSG task.");

                NetRpmsgDrvServer = this.Config<bool>("NET_RPMSG_DRV_SERVER")
                    .Prompt("Net rpmsg default server")
                    .Default(false)
                    .Help("Enable the net rpmsg default server.");
            }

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

            if (Symbols.NetStatistics.Value && Symbols.ArchHaveNetdevStatistics.Value)
            {
                NetdevStatistics = this.Config<bool>("NETDEV_STATISTICS")
                    .Prompt("Network device driver statistics")
                    .Help("Enable to collect statistics from the network drivers (if supported\nby the network driver).");
            }

            if (NetdevStatistics.Value && Symbols.DebugFeatures.Value)
            {
                NetdevStatisticsLogPeriod = this.Config<int>("NETDEV_STATISTICS_LOG_PERIOD")
                    .Prompt("Network device statistics log period")
                    .Default(0)
                    .Help("Period in seconds to log network device statistics.  Zero means\ndisable logging.");
            }

            if (Symbols.DebugFeatures.Value)
            {
                NetDumppacket = this.Config<bool>("NET_DUMPPACKET")
                    .Prompt("Enable packet dumping")
                    .Default(false)
                    .Help("Some Ethernet MAC drivers supporting dumping of received and\ntransmitted packets as a debug option.  This setting enables that\ndebug option. Also needs CONFIG_DEBUG_FEATURES.");
            }

            this.Comment("External Ethernet MAC Device Support");

            NetDM90x0 = this.Config<bool>("NET_DM90x0", isMenu: true)
                .Prompt("Davicom dm9000/dm9010 support")
                .Default(false)
                .Help("References: Davicom data sheets (DM9000-DS-F03-041906.pdf,\nDM9010-DS-F01-103006.pdf) and looking at lots of other DM90x0\ndrivers.");
            if (Symbols.NetDm90x0.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (NetDM90x0.Value)
            {
                Dm9xBase = this.Config<Hex>("DM9X_BASE")
                    .Prompt("DM90x0 base address")
                    .Default(static () => RuleValue.From("0x0"));

                Dm9xIrq = this.Config<int>("DM9X_IRQ")
                    .Prompt("DM90x0 IRQ number")
                    .Default(0);

                SelectedDM90x0BusWidth = this.Choice<DM90x0BusWidth>(choice =>
                {
                    choice.Prompt("DM90x0 bus width");
                    choice.Default(DM90x0BusWidth.Buswidth16);

                    choice.Option(DM90x0BusWidth.Buswidth8, "DM9X_BUSWIDTH8", "8-bits");

                    choice.Option(DM90x0BusWidth.Buswidth16, "DM9X_BUSWIDTH16", "16-bits");

                    choice.Option(DM90x0BusWidth.Buswidth32, "DM9X_BUSWIDTH32", "32-bits");
                });

                Dm9xChecksum = this.Config<bool>("DM9X_CHECKSUM")
                    .Prompt("Checksum enable")
                    .Default(false);

                Dm9xEtrans = this.Config<bool>("DM9X_ETRANS")
                    .Prompt("TX poll")
                    .Default(false);

                SelectedDM90x0Mode = this.Choice<DM90x0Mode>(choice =>
                {
                    choice.Prompt("DM90x0 mode");
                    choice.Default(DM90x0Mode.Auto);

                    choice.Option(DM90x0Mode.Auto, "DM9X_MODE_AUTO", "Autonegotiation");

                    choice.Option(DM90x0Mode.Value10mhd, "DM9X_MODE_10MHD", "10BaseT half duplex");

                    choice.Option(DM90x0Mode.Value10mfd, "DM9X_MODE_10MFD", "10BaseT full duplex");

                    choice.Option(DM90x0Mode.Value100mhd, "DM9X_MODE_100MHD", "100BaseT half duplex");

                    choice.Option(DM90x0Mode.Value100mfd, "DM9X_MODE_100MFD", "100BaseT full duplex");
                });

                if (Symbols.Experimental.Value)
                {
                    Dm9xNinterfaces = this.Config<int>("DM9X_NINTERFACES")
                        .Prompt("Number of DM90x0 interfaces")
                        .Default(1);
                }
            }

            Enc28j60 = this.Config<bool>("ENC28J60", isMenu: true)
                .Prompt("Microchip ENC28J60 support")
                .Default(false)
                .Help("References:\nENC28J60 Data Sheet, Stand-Alone Ethernet Controller with SPI Interface,\nDS39662C, 2008 Microchip Technology Inc.");
            if (Symbols.Enc28j60.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (Enc28j60.Value)
            {
                Enc28j60Ninterfaces = this.Config<int>("ENC28J60_NINTERFACES")
                    .Prompt("Number of physical ENC28J60")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("Specifies the number of physical ENC28J60\ndevices that will be supported.");

                Enc28j60Spimode = this.Config<int>("ENC28J60_SPIMODE")
                    .Prompt("SPI mode")
                    .Default(0)
                    .Help("Controls the SPI mode.  The ENC28J60 spec says that it supports SPI\nmode 0,0 only: \"The implementation used on this device supports SPI\nmode 0,0 only. In addition, the SPI port requires that SCK be at Idle\nin a low state; selectable clock polarity is not supported.\"\nHowever, sometimes you need to tinker with these things.");

                Enc28j60Frequency = this.Config<int>("ENC28J60_FREQUENCY")
                    .Prompt("SPI frequency")
                    .Default(20000000)
                    .Help("Define to use a different bus frequency");

                Enc28j60Halfdupplex = this.Config<bool>("ENC28J60_HALFDUPPLEX")
                    .Prompt("Enable half dupplex")
                    .Default(false)
                    .Help("Default is full duplex");

                Enc28j60Dumppacket = this.Config<bool>("ENC28J60_DUMPPACKET")
                    .Prompt("Dump Packets")
                    .Default(false)
                    .Help("If selected, the ENC28J60 driver  will dump the contents of each\npacket to the console.");

                if (Symbols.DebugFeatures.Value && Symbols.DebugNet.Value)
                {
                    Enc28j60Regdebug = this.Config<bool>("ENC28J60_REGDEBUG")
                        .Prompt("Register-Level Debug")
                        .Default(false)
                        .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_FEATURES and CONFIG_DEBUG_NET.");
                }
            }

            Encx24j600 = this.Config<bool>("ENCX24J600", isMenu: true)
                .Prompt("Microchip ENCX24J600 support")
                .Default(false)
                .Help("References:\nENC424J600/624J600 Data Sheet Stand-Alone 10/100 Ethernet Controller\nwith SPI or Parallel Interface DS39935B, 2009 Microchip Technology Inc.");
            if (Symbols.Encx24j600.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (Encx24j600.Value)
            {
                Encx24j600Ninterfaces = this.Config<int>("ENCX24J600_NINTERFACES")
                    .Prompt("Number of physical ENCX24J600")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("Specifies the number of physical ENCX24J600\ndevices that will be supported.");

                Encx24j600Spimode = this.Config<int>("ENCX24J600_SPIMODE")
                    .Prompt("SPI mode")
                    .Default(0)
                    .Help("Controls the SPI mode.  The ENCX24J600 spec says that it supports SPI\nmode 0,0 only: \"The implementation used on this device supports SPI\nmode 0,0 only. In addition, the SPI port requires that SCK be at Idle\nin a low state; selectable clock polarity is not supported.\"\nHowever, sometimes you need to tinker with these things.");

                Encx24j600Frequency = this.Config<int>("ENCX24J600_FREQUENCY")
                    .Prompt("SPI frequency")
                    .Default(14000000)
                    .Help("Define to use a different bus frequency");

                Encx24j600Nrxdescr = this.Config<int>("ENCX24J600_NRXDESCR")
                    .Prompt("Descriptor Count")
                    .Default(8)
                    .Help("Defines how many descriptors are preallocated for the\ntransmission and reception queues.\nThe ENC has a relative large packet buffer of 24kB which can\nbe used to buffer multiple packets simultaneously");

                Encx24j600Dumppacket = this.Config<bool>("ENCX24J600_DUMPPACKET")
                    .Prompt("Dump Packets")
                    .Default(false)
                    .Help("If selected, the ENCX24J600 driver  will dump the contents of each\npacket to the console.");

                if (Symbols.DebugFeatures.Value && Symbols.DebugNet.Value)
                {
                    Encx24j600Regdebug = this.Config<bool>("ENCX24J600_REGDEBUG")
                        .Prompt("Register-Level Debug")
                        .Default(false)
                        .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_FEATURES and CONFIG_DEBUG_NET.");
                }
            }

            NetFtmac100 = this.Config<bool>("NET_FTMAC100", isMenu: true)
                .Prompt("Faraday 10/100 Ethernet")
                .Default(false)
                .Help("Faraday 10/100 Ethernet support.");

            if (NetFtmac100.Value)
            {
                Ftmac100Base = this.Config<Hex>("FTMAC100_BASE")
                    .Prompt("FTMAC100 base address")
                    .Default(static () => RuleValue.From("0x0"));

                Ftmac100Irq = this.Config<int>("FTMAC100_IRQ")
                    .Prompt("FTMAC100 IRQ number")
                    .Default(0);

                Ftmac100RxDesc = this.Config<int>("FTMAC100_RX_DESC")
                    .Prompt("Number of RX descriptors")
                    .Default(64);

                Ftmac100TxDesc = this.Config<int>("FTMAC100_TX_DESC")
                    .Prompt("Number of TX descriptors")
                    .Default(32);

                Ftmac100Mac0EnvAddr = this.Config<Hex>("FTMAC100_MAC0_ENV_ADDR")
                    .Prompt("MAC0 address location")
                    .Default(static () => RuleValue.From("0"));
            }

            NetLan91c111 = this.Config<bool>("NET_LAN91C111", isMenu: true)
                .Prompt("Microchip LAN91C111 Support")
                .Help("References:\nLAN91C111 Data Sheet, 10/100 Non-PCI Ethernet Single Chip MAC + PHY\nDS00002276A, 2016 Microchip Technology Inc.");
            if (Symbols.NetLan91c111.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (NetLan91c111.Value)
            {
            }

            NetSkeleton = this.Config<bool>("NET_SKELETON", isMenu: true)
                .Prompt("Skeleton network support")
                .Default(false)
                .Help("NuttX skeleton network driver");
            if (Symbols.NetSkeleton.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (NetSkeleton.Value)
            {
                NetSkeletonIrq = this.Config<int>("NET_SKELETON_IRQ")
                    .Prompt("Skeleton IRQ number")
                    .Default(0);

                NetSkeletonNinterfaces = this.Config<int>("NET_SKELETON_NINTERFACES")
                    .Prompt("Number of physical skeleton devices")
                    .Default(1);
            }

            NetW5500 = this.Config<bool>("NET_W5500", isMenu: true)
                .Prompt("WIZnet W5500 Support")
                .Default(false)
                .Help("References:\nW5500 Datasheet, Version 1.0.9, 2013 WIZnet Co., Ltd.");
            if (Symbols.NetW5500.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (NetW5500.Value)
            {
                NetW5500Ninterfaces = this.Config<int>("NET_W5500_NINTERFACES")
                    .Prompt("Number of physical W5500 devices")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("Specifies the number of physical WIZnet W5500\ndevices that will be supported.");
            }

            NetKsz9477 = this.Config<bool>("NET_KSZ9477")
                .Prompt("Management interface for ksz9477 ethernet switch")
                .Default(false)
                .Help("Support for Microchip/Micrel KSZ9477 managed switch. To use this,\none must also select the management interface (I2C / SPI) and\ncall the driver's init from board initialization code or from the\nethernet driver.");

            if (NetKsz9477.Value)
            {
                SelectedManagementBusForTheKzs9477Switch = this.Choice<ManagementBusForTheKzs9477Switch>(choice =>
                {
                    choice.Prompt("Management bus for the kzs9477 switch");
                    choice.Default(ManagementBusForTheKzs9477Switch.I2c);
                    choice.Help("Select the used management interface");

                    choice.Option(ManagementBusForTheKzs9477Switch.I2c, "NET_KSZ9477_I2C", "Use I2C management interface");

                    choice.Option(ManagementBusForTheKzs9477Switch.Spi, "NET_KSZ9477_SPI", "Use SPI management interface");
                });
            }

            if (NetKsz9477.Value)
            {
                NetKsz9477PortVlan = this.Config<bool>("NET_KSZ9477_PORT_VLAN")
                    .Prompt("Use simple port-based VLAN configuration by default")
                    .Default(false)
                    .Help("Set connections between switch ports by default at switch init.\nFor each port, set a bit mask indicating to which ports it is allowed\nto forward packets. Bit 0 is for PHY1 port, bit 1 for PHY2 port etc.");
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanPhy1 = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_PHY1")
                    .Prompt("Bitmask for PHY1 port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanPhy2 = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_PHY2")
                    .Prompt("Bitmask for PHY2 port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanPhy3 = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_PHY3")
                    .Prompt("Bitmask for PHY3 port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanPhy4 = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_PHY4")
                    .Prompt("Bitmask for PHY4 port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanPhy5 = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_PHY5")
                    .Prompt("Bitmask for PHY4 port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanRmii = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_RMII")
                    .Prompt("Bitmask for RMII port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477PortVlan.Value)
            {
                NetKsz9477PortVlanSgmii = this.Config<Hex>("NET_KSZ9477_PORT_VLAN_SGMII")
                    .Prompt("Bitmask for SGMII port connections")
                    .Default(static () => RuleValue.From("0x1f"));
            }

            if (NetKsz9477.Value)
            {
                NetKsz9477PortSniff = this.Config<bool>("NET_KSZ9477_PORT_SNIFF")
                    .Prompt("Enable support for the port mirroring and snooping")
                    .Default(false)
                    .Help("Enables possibility to set rx/tx mirroring and sniffer port.\nAll the packets received on port A and/or transmitted on port B\ncan be mirrored on the sniffer port.");
            }

            NetLan9250 = this.Config<bool>("NET_LAN9250", isMenu: true)
                .Prompt("Microchip LAN9250 support")
                .Default(false)
                .Help("Enable LAN9250 SPI Ethernet driver.");
            if (Symbols.NetLan9250.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (NetLan9250.Value)
            {
                SelectedLan9250Interface = this.Choice<Lan9250Interface>("LAN9250_INTERFACE", choice =>
                {
                    choice.Prompt("Select interface");
                    choice.Default(Lan9250Interface.Spi);
                    choice.Help("Select LAN9250 interface: SPI(4-line) or SQI(6-line).");

                    choice.Option(Lan9250Interface.Spi, "LAN9250_SPI", "SPI");

                    choice.Option(Lan9250Interface.Sqi, "LAN9250_SQI", "SQI");
                });

                Lan9250SpiExclusive = this.Config<bool>("LAN9250_SPI_EXCLUSIVE")
                    .Prompt("SPI Exclusive")
                    .Default(false)
                    .Help("The SPI is exclusive for LAN9250.");

                Lan9250Spimode = this.Config<int>("LAN9250_SPIMODE")
                    .Prompt("SPI mode")
                    .Default(0)
                    .Help("Controls the SPI mode.");

                Lan9250Frequency = this.Config<int>("LAN9250_FREQUENCY")
                    .Prompt("SPI frequency")
                    .Default(10000000)
                    .Help("Define to use a different bus frequency.");

                Lan9250Halfdupplex = this.Config<bool>("LAN9250_HALFDUPPLEX")
                    .Prompt("Enable half duplex")
                    .Default(false)
                    .Help("Default is full duplex.");

                Lan9250Dumppacket = this.Config<bool>("LAN9250_DUMPPACKET")
                    .Prompt("Dump Packets")
                    .Default(false)
                    .Help("If selected, the LAN9250 driver will dump the contents of each\npacket to the console.");

                if (Symbols.DebugFeatures.Value && Symbols.DebugNet.Value)
                {
                    Lan9250Regdebug = this.Config<bool>("LAN9250_REGDEBUG")
                        .Prompt("Register-Level Debug")
                        .Default(false)
                        .Help("Enable very low-level register access debug.");
                }
            }

            if (Symbols.ArchHavePhy.Value)
            {
                this.Comment("External Ethernet PHY Device Support");

                SelectedBoardPhySelectionEth0 = this.Choice<BoardPhySelectionEth0>(choice =>
                {
                    choice.Prompt("Board PHY Selection (ETH0)");
                    choice.Default(BoardPhySelectionEth0.None);
                    choice.Help("Identify the PHY on your board.  This setting is not used by all Ethernet\ndrivers nor do all Ethernet drivers support all PHYs.");

                    choice.Option(BoardPhySelectionEth0.None, "ETH0_PHY_NONE", "No PHY support");

                    choice.Option(BoardPhySelectionEth0.Multi, "ETH0_PHY_MULTI", "Multiple PHYs are supported")
                        .Help("The Board will provide a list of PHYs to probe for.\nThe first one found on the bpard will be used.\nThis setting is not supported by all Ethernet drivers.");

                    choice.Option(BoardPhySelectionEth0.Am79c874, "ETH0_PHY_AM79C874", "AMD Am79C874 PHY");

                    choice.Option(BoardPhySelectionEth0.Ar8031, "ETH0_PHY_AR8031", "Atheros AR8031 PHY");

                    choice.Option(BoardPhySelectionEth0.Ks8721, "ETH0_PHY_KS8721", "Micrel KS8721 PHY");

                    choice.Option(BoardPhySelectionEth0.Ksz8041, "ETH0_PHY_KSZ8041", "Micrel KSZ8041 PHY");

                    choice.Option(BoardPhySelectionEth0.Ksz8051, "ETH0_PHY_KSZ8051", "Micrel KSZ8051 PHY");

                    choice.Option(BoardPhySelectionEth0.Ksz8061, "ETH0_PHY_KSZ8061", "Micrel KSZ8061 PHY");

                    choice.Option(BoardPhySelectionEth0.Ksz8081, "ETH0_PHY_KSZ8081", "Micrel KSZ8081 PHY");

                    choice.Option(BoardPhySelectionEth0.KSZ90x1, "ETH0_PHY_KSZ90x1", "Micrel KSZ9021/31 PHY");

                    choice.Option(BoardPhySelectionEth0.Dp83848c, "ETH0_PHY_DP83848C", "National Semiconductor DP83848C PHY");

                    choice.Option(BoardPhySelectionEth0.Dp83825i, "ETH0_PHY_DP83825I", "Texas Instruments DP83825I PHY");

                    choice.Option(BoardPhySelectionEth0.Tja1100, "ETH0_PHY_TJA1100", "NXP TJA1100 PHY");
                    if (choice.Is(BoardPhySelectionEth0.Tja1100))
                    {
                        Symbols.ArchPhy100BaseT1.Value = true;
                    }

                    choice.Option(BoardPhySelectionEth0.Tja1101, "ETH0_PHY_TJA1101", "NXP TJA1101 PHY");
                    if (choice.Is(BoardPhySelectionEth0.Tja1101))
                    {
                        Symbols.ArchPhy100BaseT1.Value = true;
                    }

                    choice.Option(BoardPhySelectionEth0.Tja1103, "ETH0_PHY_TJA1103", "NXP TJA1103 PHY");
                    if (choice.Is(BoardPhySelectionEth0.Tja1103))
                    {
                        Symbols.ArchPhy100BaseT1.Value = true;
                    }

                    choice.Option(BoardPhySelectionEth0.Lan8720, "ETH0_PHY_LAN8720", "SMSC LAN8720 PHY");

                    choice.Option(BoardPhySelectionEth0.Lan8740, "ETH0_PHY_LAN8740", "SMSC LAN8740 PHY");

                    choice.Option(BoardPhySelectionEth0.Lan8740a, "ETH0_PHY_LAN8740A", "SMSC LAN8740A PHY");

                    choice.Option(BoardPhySelectionEth0.Lan8742a, "ETH0_PHY_LAN8742A", "SMSC LAN8742A PHY");

                    choice.Option(BoardPhySelectionEth0.Rtl8211f, "ETH0_PHY_RTL8211F", "Realtek RTL8211F PHY");

                    choice.Option(BoardPhySelectionEth0.Dm9161, "ETH0_PHY_DM9161", "Davicom DM9161 PHY");

                    choice.Option(BoardPhySelectionEth0.Yt8512, "ETH0_PHY_YT8512", "Motorcomm YT8512 PHY");
                });

                SelectedBoardPhySelectionEth1 = this.Choice<BoardPhySelectionEth1>(choice =>
                {
                    choice.Prompt("Board PHY Selection (ETH1)");
                    choice.Default(BoardPhySelectionEth1.None);
                    choice.Help("Identify the PHY on your board.  This setting is not used by all Ethernet\ndrivers nor do all Ethernet drivers support all PHYs.");

                    choice.Option(BoardPhySelectionEth1.None, "ETH1_PHY_NONE", "No PHY support");

                    choice.Option(BoardPhySelectionEth1.Am79c874, "ETH1_PHY_AM79C874", "AMD Am79C874 PHY");

                    choice.Option(BoardPhySelectionEth1.Ks8721, "ETH1_PHY_KS8721", "Micrel KS8721 PHY");

                    choice.Option(BoardPhySelectionEth1.Ksz8041, "ETH1_PHY_KSZ8041", "Micrel KSZ8041 PHY");

                    choice.Option(BoardPhySelectionEth1.Ksz8051, "ETH1_PHY_KSZ8051", "Micrel KSZ8051 PHY");

                    choice.Option(BoardPhySelectionEth1.Ksz8081, "ETH1_PHY_KSZ8081", "Micrel KSZ8081 PHY");

                    choice.Option(BoardPhySelectionEth1.KSZ90x1, "ETH1_PHY_KSZ90x1", "Micrel KSZ9021/31 PHY");

                    choice.Option(BoardPhySelectionEth1.Dp83848c, "ETH1_PHY_DP83848C", "National Semiconductor DP83848C PHY");

                    choice.Option(BoardPhySelectionEth1.Dp83825i, "ETH1_PHY_DP83825I", "Texas Instruments DP83825I PHY");

                    choice.Option(BoardPhySelectionEth1.Tja1100, "ETH1_PHY_TJA1100", "NXP TJA1100 PHY");
                    if (choice.Is(BoardPhySelectionEth1.Tja1100))
                    {
                        Symbols.ArchPhy100BaseT1.Value = true;
                    }

                    choice.Option(BoardPhySelectionEth1.Tja1101, "ETH1_PHY_TJA1101", "NXP TJA1101 PHY");
                    if (choice.Is(BoardPhySelectionEth1.Tja1101))
                    {
                        Symbols.ArchPhy100BaseT1.Value = true;
                    }

                    choice.Option(BoardPhySelectionEth1.Lan8720, "ETH1_PHY_LAN8720", "SMSC LAN8720 PHY");

                    choice.Option(BoardPhySelectionEth1.Rtl8211f, "ETH1_PHY_RTL8211F", "Realtek RTL8211F PHY");

                    choice.Option(BoardPhySelectionEth1.Dm9161, "ETH1_PHY_DM9161", "Davicom DM9161 PHY");

                    choice.Option(BoardPhySelectionEth1.Yt8512, "ETH1_PHY_YT8512", "Motorcomm YT8512 PHY");
                });

                ArchPhy100baseT1 = this.Config<bool>("ARCH_PHY_100BASE_T1")
                    .Default(false);

                if (ArchPhy100baseT1.Value)
                {
                    SelectedAutomotiveEthernet100baseT1MasterSlaveMode = this.Choice<AutomotiveEthernet100baseT1MasterSlaveMode>(choice =>
                    {
                        choice.Prompt("Automotive Ethernet 100BASE-T1 master/slave mode");
                        choice.Default(AutomotiveEthernet100baseT1MasterSlaveMode.Slave);
                        choice.Help("Automotive Ethernet 100BASE-T1 requires the PHY to be configured\nin either master or slave mode.");

                        choice.Option(AutomotiveEthernet100baseT1MasterSlaveMode.Master, "PHY_100BASE_T1_MASTER", "Master");

                        choice.Option(AutomotiveEthernet100baseT1MasterSlaveMode.Slave, "PHY_100BASE_T1_SLAVE", "Slave");
                    });
                }

                if (Symbols.DebugFeatures.Value)
                {
                    NetdevPhyDebug = this.Config<bool>("NETDEV_PHY_DEBUG")
                        .Prompt("PHY debug")
                        .Default(false)
                        .Help("Normally debug output is controlled by DEBUG_NET.  However, that\nmay generate a LOT of debug output, especially if CONFIG_DEBUG_INFO is\nalso selected.  This option is intended to force VERVOSE debug\noutput from certain PHY-related even if DEBUG_NET or CONFIG_DEBUG_INFO\nare not selected.  This allows for focused, unit-level debug of\nthe NSH network initialization logic.");
                }
            }

            if (Symbols.NetdevWirelessIoctl.Value)
            {
                DriversWifiSim = this.Config<bool>("DRIVERS_WIFI_SIM")
                    .Prompt("WiFi SIM support")
                    .Default(false);
            }

            if (DriversWifiSim.Value)
            {
                WifiSimConfdir = this.Config<string>("WIFI_SIM_CONFDIR")
                    .Prompt("Virt WiFi configuration directory")
                    .Default("/etc/wifi")
                    .Help("Provides the full path to location in the file system where WiFi-SIM\nBSS configuration will be accessed.  This is a string and should not\ninclude any trailing '/'.");
            }

            if (DriversWifiSim.Value)
            {
                WifiSimNumber = this.Config<int>("WIFI_SIM_NUMBER")
                    .Prompt("Number of Simulated WiFi Device")
                    .Default(0)
                    .Help("The number of simulated wifi network devices.");
            }

            if (Symbols.Pci.Value)
            {
                NetE1000 = this.Config<bool>("NET_E1000", isMenu: true)
                    .Prompt("Intel E1000 support")
                    .Default(false)
                    .Help("Enable E1000 PCI Ethernet driver.");
            }

            if (NetE1000.Value)
            {
                NetE1000Txdesc = this.Config<int>("NET_E1000_TXDESC")
                    .Prompt("Intel E1000 TX descriptors")
                    .Default(256);

                NetE1000Rxdesc = this.Config<int>("NET_E1000_RXDESC")
                    .Prompt("Intel E1000 RX descriptors")
                    .Default(256);

                NetE1000Rxspare = this.Config<int>("NET_E1000_RXSPARE")
                    .Prompt("Intel E1000 spare RX buffers")
                    .Default(8);
            }

            if (Symbols.Pci.Value && Symbols.PciMsix.Value)
            {
                NetIgb = this.Config<bool>("NET_IGB", isMenu: true)
                    .Prompt("Intel IGB support")
                    .Default(false)
                    .Help("Enable IGB PCI Ethernet driver.");
            }

            if (NetIgb.Value)
            {
                NetIgbTxdesc = this.Config<int>("NET_IGB_TXDESC")
                    .Prompt("Intel IGB TX descriptors")
                    .Default(256);

                NetIgbRxdesc = this.Config<int>("NET_IGB_RXDESC")
                    .Prompt("Intel IGB RX descriptors")
                    .Default(256);

                NetIgbRxspare = this.Config<int>("NET_IGB_RXSPARE")
                    .Prompt("Intel IGB spare RX buffers")
                    .Default(8);

                NetIgbIntInterval = this.Config<int>("NET_IGB_INT_INTERVAL")
                    .Prompt("Intel IGB interrupt interval")
                    .Default(100)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8191"))
                    .Help("Minimum Inter-interrupt Interval in 1 us increments.");
            }

            if (Symbols.Pci.Value && Symbols.PciMsix.Value)
            {
                NetIgc = this.Config<bool>("NET_IGC", isMenu: true)
                    .Prompt("Intel IGC support")
                    .Default(false)
                    .Help("Enable IGC PCI Ethernet driver.");
            }

            if (NetIgc.Value)
            {
                NetIgcTxdesc = this.Config<int>("NET_IGC_TXDESC")
                    .Prompt("Intel IGC TX descriptors")
                    .Default(256);

                NetIgcRxdesc = this.Config<int>("NET_IGC_RXDESC")
                    .Prompt("Intel IGC RX descriptors")
                    .Default(256);

                NetIgcRxspare = this.Config<int>("NET_IGC_RXSPARE")
                    .Prompt("Intel IGC spare RX buffers")
                    .Default(8);

                NetIgcIntInterval = this.Config<int>("NET_IGC_INT_INTERVAL")
                    .Prompt("Intel IGC interrupt interval")
                    .Default(100)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8191"))
                    .Help("Minimum Inter-interrupt Interval in 1 us increments.");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Net.OaTc6.OaTc6Menu>();
        }
    }
}
