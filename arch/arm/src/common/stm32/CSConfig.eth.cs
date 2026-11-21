using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32EthMenu : Menu
{
    public enum MiiClockConfiguration { Mco, Mco1, Mco2, Extclk }
    public enum RmiiClockConfiguration { Mco, Mco1, Mco2, Extclk }
    public Config<bool> Stm32PhyHavePolled { get; private set; } = null!;
    public Config<int> Stm32Phyaddr { get; private set; } = null!;
    public Config<bool> Stm32Phyinit { get; private set; } = null!;
    public Config<bool> Stm32Mii { get; private set; } = null!;
    public Config<bool> Stm32Autoneg { get; private set; } = null!;
    public Config<bool> Stm32Ethfd { get; private set; } = null!;
    public Config<bool> Stm32Eth100mbps { get; private set; } = null!;
    public Config<int> Stm32Physr { get; private set; } = null!;
    public Config<bool> Stm32PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Stm32PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Stm32Physr100mbps { get; private set; } = null!;
    public Config<Hex> Stm32PhysrMode { get; private set; } = null!;
    public Config<Hex> Stm32PhysrFullduplex { get; private set; } = null!;
    public Config<Hex> Stm32PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Stm32Physr10hd { get; private set; } = null!;
    public Config<Hex> Stm32Physr100hd { get; private set; } = null!;
    public Config<Hex> Stm32Physr10fd { get; private set; } = null!;
    public Config<Hex> Stm32Physr100fd { get; private set; } = null!;
    public Config<bool> Stm32EthPtp { get; private set; } = null!;
    public Config<bool> Stm32EthEnhanceddesc { get; private set; } = null!;
    public Config<bool> Stm32EthPtpGpio { get; private set; } = null!;
    public Config<bool> Stm32EthPtpRtcHires { get; private set; } = null!;
    public Config<bool> Stm32EthTimestampRx { get; private set; } = null!;
    public Config<bool> Stm32Rmii { get; private set; } = null!;
    public Config<bool> Stm32EthmacRegdebug { get; private set; } = null!;
    public Choice<MiiClockConfiguration> SelectedMiiClockConfiguration { get; private set; } = null!;
    public Choice<RmiiClockConfiguration> SelectedRmiiClockConfiguration { get; private set; } = null!;
    public Config<bool> Stm32PhyPolling { get; private set; } = null!;
    public Config<bool> Stm32EthHwchecksum { get; private set; } = null!;
    public Config<bool> Stm32NoPhy { get; private set; } = null!;
    public Config<int> Stm32EthNrxdesc { get; private set; } = null!;
    public Config<int> Stm32EthNtxdesc { get; private set; } = null!;

    internal Stm32EthMenu()
    {
        Stm32PhyHavePolled = this.Config<bool>("STM32_PHY_HAVE_POLLED");

        if (Symbols.Stm32Ethmac.Value)
        {
            Stm32Phyaddr = this.Config<int>("STM32_PHYADDR")
                .Prompt("PHY address")
                .Default(1, when: static () => Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32f7.Value)
                .Default(0)
                .Help("The 5-bit address of the PHY on the board.  Default: 1");

            Stm32Phyinit = this.Config<bool>("STM32_PHYINIT")
                .Prompt("Board-specific PHY Initialization")
                .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSTM32_PHYINIT is defined in the configuration then the board specific logic must\nprovide stm32_phyinitialize();  The STM32 Ethernet driver will call this function\none time before it first uses the PHY.");

            Stm32Mii = this.Config<bool>("STM32_MII")
                .Prompt("Use MII interface")
                .Help("Support Ethernet MII interface.");

            Stm32Autoneg = this.Config<bool>("STM32_AUTONEG")
                .Prompt("Use autonegotiation")
                .Default(true)
                .Help("Use PHY autonegotiation to determine speed and mode");

            if (!Stm32Autoneg.Value)
            {
                Stm32Ethfd = this.Config<bool>("STM32_ETHFD")
                    .Prompt("Full duplex")
                    .Help("If STM32_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");

                Stm32Eth100mbps = this.Config<bool>("STM32_ETH100MBPS")
                    .Prompt("100 Mbps")
                    .Help("If STM32_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
            }

            if (Stm32Autoneg.Value)
            {
                Stm32Physr = this.Config<int>("STM32_PHYSR")
                    .Prompt("PHY Status Register Address (decimal)")
                    .Help("This must be provided if STM32_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");

                Stm32PhysrAltconfig = this.Config<bool>("STM32_PHYSR_ALTCONFIG")
                    .Prompt("PHY Status Alternate Bit Layout")
                    .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");

                if (!Stm32PhysrAltconfig.Value)
                {
                    Stm32PhysrSpeed = this.Config<Hex>("STM32_PHYSR_SPEED")
                        .Prompt("PHY Speed Mask")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                    Stm32Physr100mbps = this.Config<Hex>("STM32_PHYSR_100MBPS")
                        .Prompt("PHY 100Mbps Speed Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                    Stm32PhysrMode = this.Config<Hex>("STM32_PHYSR_MODE")
                        .Prompt("PHY Mode Mask")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");

                    Stm32PhysrFullduplex = this.Config<Hex>("STM32_PHYSR_FULLDUPLEX")
                        .Prompt("PHY Full Duplex Mode Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
                }

                if (Stm32PhysrAltconfig.Value)
                {
                    Stm32PhysrAltmode = this.Config<Hex>("STM32_PHYSR_ALTMODE")
                        .Prompt("PHY Mode Mask")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                    Stm32Physr10hd = this.Config<Hex>("STM32_PHYSR_10HD")
                        .Prompt("10MBase-T Half Duplex Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                    Stm32Physr100hd = this.Config<Hex>("STM32_PHYSR_100HD")
                        .Prompt("100Base-T Half Duplex Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                    Stm32Physr10fd = this.Config<Hex>("STM32_PHYSR_10FD")
                        .Prompt("10Base-T Full Duplex Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                    Stm32Physr100fd = this.Config<Hex>("STM32_PHYSR_100FD")
                        .Prompt("100Base-T Full Duplex Value")
                        .Help("This must be provided if STM32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
                }
            }

            Stm32EthPtp = this.Config<bool>("STM32_ETH_PTP")
                .Prompt("Precision Time Protocol (PTP)")
                .Help("Enables Precision Time Protocol (PTP) hardware timer.");

            if (Symbols.Stm32CommonLegacy.Value)
            {
                Stm32EthEnhanceddesc = this.Config<bool>("STM32_ETH_ENHANCEDDESC")
                    .Prompt("Enable enhanced RX/TX descriptors")
                    .Default(false)
                    .Help("Enables double-length DMA descriptors that have space for packet\ntimestamps and checksum offloading.");
            }

            if (Symbols.Stm32CommonLegacy.Value && Stm32EthPtp.Value)
            {
                Stm32EthPtpGpio = this.Config<bool>("STM32_ETH_PTP_GPIO")
                    .Prompt("PTP pulse-per-second output signal")
                    .Default(false)
                    .Help("Enables pulse-per-second output on GPIO pin.");
            }

            if (Symbols.Stm32CommonLegacy.Value && Stm32EthPtp.Value)
            {
                Stm32EthPtpRtcHires = this.Config<bool>("STM32_ETH_PTP_RTC_HIRES")
                    .Prompt("Use PTP timer as system high-resolution RTC")
                    .Default(false)
                    .Help("Uses the Ethernet peripheral PTP timer as the CONFIG_RTC_HIRES source.\nThis provides high resolution timestamps to clock_gettime().\nNote that PTP timer is disabled when Ethernet interface is down or\nbeing reset. During this time g_rtc_enabled is set to false and system\nuses the lower resolution system tick counter.");
            }

            if (Symbols.Stm32CommonLegacy.Value && Stm32EthPtp.Value && Symbols.NetTimestamp.Value && Stm32EthEnhanceddesc.Value)
            {
                Stm32EthTimestampRx = this.Config<bool>("STM32_ETH_TIMESTAMP_RX")
                    .Prompt("Hardware timestamping of received packets")
                    .Default(false)
                    .Help("Timestamp all received Ethernet packets.\nTimestamp is available to application through SO_TIMESTAMP socket option.");
                if (Symbols.Stm32EthTimestampRx.Value)
                {
                    Symbols.ArchHaveNetdevTimestamp.Value = true;
                }
            }

            Stm32Rmii = this.Config<bool>("STM32_RMII")
                .Default(() => !Stm32Mii.Value);

            if (Symbols.DebugNetInfo.Value)
            {
                Stm32EthmacRegdebug = this.Config<bool>("STM32_ETHMAC_REGDEBUG")
                    .Prompt("Register-Level Debug")
                    .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_FEATURES.");
            }
        }

        if (Stm32Mii.Value)
        {
            SelectedMiiClockConfiguration = this.Choice<MiiClockConfiguration>(choice =>
            {
                choice.Prompt("MII clock configuration");
                choice.Default(MiiClockConfiguration.Mco, when: static () => Symbols.Stm32Stm32f10xx.Value);
                choice.Default(MiiClockConfiguration.Mco1, when: static () => Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value);
                choice.Default(MiiClockConfiguration.Extclk);

                if (Symbols.Stm32Stm32f10xx.Value)
                {
                    choice.Option(MiiClockConfiguration.Mco, "STM32_MII_MCO", "Use MC0 as MII clock")
                        .Help("Use MCO to clock the MII interface.  Default:  Use MC0");
                }

                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.Stm32CommonF7H7H5.Value)
                {
                    choice.Option(MiiClockConfiguration.Mco1, "STM32_MII_MCO1", "Use MC01 as MII clock")
                        .Help("Use MCO1 to clock the MII interface.  Default:  Use MC01");
                }

                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.Stm32CommonF7H7H5.Value)
                {
                    choice.Option(MiiClockConfiguration.Mco2, "STM32_MII_MCO2", "Use MC02 as MII clock")
                        .Help("Use MCO2 to clock the MII interface.  Default:  Use MC01");
                }

                choice.Option(MiiClockConfiguration.Extclk, "STM32_MII_EXTCLK", "External MII clock")
                    .Help("Clocking is provided by external logic.  Don't use MCO for MII\nclock.  Default:  Use MC0[1]");
            });
        }

        if (Stm32Rmii.Value)
        {
            SelectedRmiiClockConfiguration = this.Choice<RmiiClockConfiguration>(choice =>
            {
                choice.Prompt("RMII clock configuration");
                choice.Default(RmiiClockConfiguration.Mco, when: static () => Symbols.Stm32Stm32f10xx.Value);
                choice.Default(RmiiClockConfiguration.Mco1, when: static () => Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value);
                choice.Default(RmiiClockConfiguration.Extclk);

                if (Symbols.Stm32Stm32f10xx.Value)
                {
                    choice.Option(RmiiClockConfiguration.Mco, "STM32_RMII_MCO", "Use MC0 as RMII clock")
                        .Help("Use MCO to clock the RMII interface.  Default:  Use MC0");
                }

                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.Stm32CommonF7H7H5.Value)
                {
                    choice.Option(RmiiClockConfiguration.Mco1, "STM32_RMII_MCO1", "Use MC01 as RMII clock")
                        .Help("Use MCO1 to clock the RMII interface.  Default:  Use MC01");
                }

                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.Stm32CommonF7H7H5.Value)
                {
                    choice.Option(RmiiClockConfiguration.Mco2, "STM32_RMII_MCO2", "Use MC02 as RMII clock")
                        .Help("Use MCO2 to clock the RMII interface.  Default:  Use MC01");
                }

                choice.Option(RmiiClockConfiguration.Extclk, "STM32_RMII_EXTCLK", "External RMII clock")
                    .Help("Clocking is provided by external logic.  Don't use MCO for RMII\nclock.  Default:  Use MC0[1]");
            });
        }

        if (Symbols.Stm32CommonF7H7H5.Value && Symbols.Stm32Ethmac.Value && Stm32PhyHavePolled.Value)
        {
            Stm32PhyPolling = this.Config<bool>("STM32_PHY_POLLING")
                .Prompt("Support network monitoring by polling the PHY")
                .Help("Some boards may not have an interrupt connected to the PHY.\nThis option allows the network monitor to be used by polling the\nthe PHY for status.");
            if (Symbols.Stm32PhyPolling.Value)
            {
                Symbols.ArchPhyPolled.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h5.Value && Symbols.Stm32Ethmac.Value)
        {
            Stm32EthHwchecksum = this.Config<bool>("STM32_ETH_HWCHECKSUM")
                .Prompt("Enable ethernet hardware checksum")
                .Help("Enable the IPv4/IPv6 header and TCP/UDP/ICMP payload checksum offload\nengine in the Ethernet MAC.\nWhen enabled, hardware generates checksums for TX and checks RX frames.\nBe sure to disable software checksums (NET_TCP_CHECKSUMS, NET_UDP_CHECKSUMS,\nNET_ICMP_CHECKSUMS, NET_IPV4_CHECKSUMS, NET_IPV6_CHECKSUMS) to avoid\nredundant verification in the network stack.");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Ethmac.Value)
        {
            Stm32NoPhy = this.Config<bool>("STM32_NO_PHY")
                .Prompt("MAC has no PHY");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Ethmac.Value)
        {
            Stm32EthNrxdesc = this.Config<int>("STM32_ETH_NRXDESC")
                .Prompt("Number of RX descriptors")
                .Default(8)
                .Help("Number of RX DMA descriptors to use.");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Ethmac.Value)
        {
            Stm32EthNtxdesc = this.Config<int>("STM32_ETH_NTXDESC")
                .Prompt("Number of TX descriptors")
                .Default(4)
                .Help("Number of TX DMA descriptors to use.");
        }
    }
}
