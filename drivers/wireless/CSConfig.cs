using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless;

internal sealed class WirelessMenu : Menu
{
    public Config<bool> DriversWireless { get; private set; } = null!;
    public Config<bool> WlCc1101 { get; private set; } = null!;
    public Config<int> Cc1101Spidev { get; private set; } = null!;
    public Config<int> Cc1101SpifreqBurst { get; private set; } = null!;
    public Config<int> Cc1101SpifreqSingle { get; private set; } = null!;
    public Config<bool> WlCc1101IgnoreVersion { get; private set; } = null!;
    public Config<bool> WlGs2200m { get; private set; } = null!;
    public Config<bool> WlGs2200mEnableWep { get; private set; } = null!;
    public Config<int> WlGs2200mSpiFrequency { get; private set; } = null!;
    public Config<bool> WlGs2200mDisableDhcpc { get; private set; } = null!;
    public Config<bool> WlGs2200mCheckVersion { get; private set; } = null!;
    public Config<int> WlGs2200mSyncInterval { get; private set; } = null!;
    public Config<int> WlGs2200mLoglevel { get; private set; } = null!;
    public Config<bool> DriversIeee802154 { get; private set; } = null!;
    public Config<bool> DriversIeee80211 { get; private set; } = null!;
    public Config<bool> DriversBluetooth { get; private set; } = null!;
    public Config<bool> DriversLpwan { get; private set; } = null!;
    public Config<bool> WlNrf24l01 { get; private set; } = null!;
    public Config<int> WlNrf24l01DfltAddrWidth { get; private set; } = null!;
    public Config<bool> WlNrf24l01CheckParams { get; private set; } = null!;
    public Config<bool> WlNrf24l01Rxsupport { get; private set; } = null!;
    public Config<int> WlNrf24l01RxfifoLen { get; private set; } = null!;

    internal WirelessMenu()
    {
        DriversWireless = this.Config<bool>("DRIVERS_WIRELESS", isMenu: true)
            .Prompt("Wireless Device Support")
            .Default(false)
            .Help("Drivers for various wireless devices.");

        if (DriversWireless.Value)
        {
            WlCc1101 = this.Config<bool>("WL_CC1101")
                .Prompt("CC1101 RF transceiver support")
                .Default(false);
            if (Symbols.WlCc1101.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.SchedHpwork.Value = true;
            }

            if (WlCc1101.Value)
            {
                Cc1101Spidev = this.Config<int>("CC1101_SPIDEV")
                    .Prompt("SPI bus number")
                    .Default(2)
                    .Help("Selects the SPI bus number identifying that SPI interface that\nconnects the CC1101 to the MCU.");

                Cc1101SpifreqBurst = this.Config<int>("CC1101_SPIFREQ_BURST")
                    .Prompt("SPI burst frequency")
                    .Default(6500000)
                    .Help("SPI burst frequency (Hz, no delay) for CC1101.");

                Cc1101SpifreqSingle = this.Config<int>("CC1101_SPIFREQ_SINGLE")
                    .Prompt("SPI single access frequency")
                    .Default(9000000)
                    .Help("SPI single access frequency (Hz, single access only - no delay) for CC1101.");
            }

            if (WlCc1101.Value)
            {
                WlCc1101IgnoreVersion = this.Config<bool>("WL_CC1101_IGNORE_VERSION")
                    .Prompt("Ignore CC1101 Version Check (Allow Clone Chips)")
                    .Default(false)
                    .Help("Some third-party CC1101 clone silicon hardcodes the VERSION\nregister to 0x00. Enabling this option bypasses the strict\nversion verification, allowing these compatible chips to\ninitialize.\n\nWarning: Enabling this may cause false-positives if the SPI\nMISO line is shorted to GND.");
            }

            WlGs2200m = this.Config<bool>("WL_GS2200M")
                .Prompt("Telit GS2200M Wi-Fi support")
                .Default(false);
            if (Symbols.WlGs2200m.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.LibcScanset.Value = true;
                Symbols.SchedLpwork.Value = true;
                Symbols.DriversIeee80211.Value = true;
                if (Symbols.Nfs.Value && Symbols.NetTcp.Value)
                {
                    Symbols.NfsDontBindTcpSocket.Value = true;
                }
            }

            if (WlGs2200m.Value)
            {
                WlGs2200mEnableWep = this.Config<bool>("WL_GS2200M_ENABLE_WEP")
                    .Prompt("WEP support in AP mode")
                    .Default(static () => Symbols.False.Raw);

                WlGs2200mSpiFrequency = this.Config<int>("WL_GS2200M_SPI_FREQUENCY")
                    .Prompt("SPI frequency for GS2200M")
                    .Default(4000000)
                    .Range(static () => RuleValue.From("4000000"), static () => RuleValue.From("10000000"));

                WlGs2200mDisableDhcpc = this.Config<bool>("WL_GS2200M_DISABLE_DHCPC")
                    .Prompt("Disable the internal dhcp client")
                    .Default(false);

                WlGs2200mCheckVersion = this.Config<bool>("WL_GS2200M_CHECK_VERSION")
                    .Prompt("Check the version of GS2200M")
                    .Default(false);

                WlGs2200mSyncInterval = this.Config<int>("WL_GS2200M_SYNC_INTERVAL")
                    .Prompt("Sync loss interval in station mode (100ms)")
                    .Default(100)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63325"))
                    .Help("Time interval to recognize dis-association situation.\nThe value indicate n times of Wi-Fi beacon. If the node\nlost receiving beacon n times, behave as dis-associtaion.\nTime difference between 2 beacons are approximately 100 msec.\nSo the unit of the value is 100 ms.");

                WlGs2200mLoglevel = this.Config<int>("WL_GS2200M_LOGLEVEL")
                    .Prompt("Log level")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("The debug level of GS2200M. (AT+LOGLVL)");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Spirit.SpiritMenu>();

            DriversIeee802154 = this.Config<bool>("DRIVERS_IEEE802154", isMenu: true)
                .Prompt("IEEE 802.15.4 Device Support")
                .Default(false)
                .Help("Select to enable building of IEEE802.15.4 device drivers.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee802154.Ieee802154Menu>();

            DriversIeee80211 = this.Config<bool>("DRIVERS_IEEE80211", isMenu: true)
                .Prompt("IEEE 802.11 Device Support")
                .Default(false)
                .Help("Select to enable building of IEEE802.11 device drivers.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Ieee80211.Ieee80211Menu>();

            DriversBluetooth = this.Config<bool>("DRIVERS_BLUETOOTH", isMenu: true)
                .Prompt("Bluetooth Device Support")
                .Default(false)
                .Help("Select to enable building of Bluetooth device drivers.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Bluetooth.BluetoothMenu>();

            DriversLpwan = this.Config<bool>("DRIVERS_LPWAN", isMenu: true)
                .Prompt("LPWAN Device Support")
                .Default(false)
                .Help("Select to enable building of LPWAN device drivers.");

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Lpwan.LpwanMenu>();

            WlNrf24l01 = this.Config<bool>("WL_NRF24L01")
                .Prompt("nRF24l01+ transceiver support")
                .Default(false)
                .Help("This options adds driver support for the Nordic nRF24L01+ chip.");
            if (Symbols.WlNrf24l01.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (WlNrf24l01.Value)
            {
                WlNrf24l01DfltAddrWidth = this.Config<int>("WL_NRF24L01_DFLT_ADDR_WIDTH")
                    .Prompt("Default address width")
                    .Default(5)
                    .Range(static () => RuleValue.From("3"), static () => RuleValue.From("5"))
                    .Help("Default address width to be used by the nRF24l01+ driver.\nNote that this default can be changed through the driver API.");

                WlNrf24l01CheckParams = this.Config<bool>("WL_NRF24L01_CHECK_PARAMS")
                    .Prompt("Check call parameters")
                    .Default(true)
                    .Help("This option adds some sanity check code to parameters given in the\ndriver API functions. If this option is disabled, parameter\nvalues are passed 'as is' to the module hardware registers.");

                WlNrf24l01Rxsupport = this.Config<bool>("WL_NRF24L01_RXSUPPORT")
                    .Prompt("Support messages reception")
                    .Default(true)
                    .Help("If this option is disabled the driver supports only the transmission of messages.\nReception of messages will be disabled (and corresponding functions removed).\nNote: this option is intended to reduce driver code size for 'transmission\nonly' devices.");

                if (WlNrf24l01Rxsupport.Value)
                {
                    WlNrf24l01RxfifoLen = this.Config<int>("WL_NRF24L01_RXFIFO_LEN")
                        .Prompt("RX fifo length")
                        .Default(128)
                        .Range(static () => RuleValue.From("34"), static () => RuleValue.From("2048"))
                        .Help("Length of the software based fifo used to store content of\nreceived messages.");
                }
            }
        }
    }
}
