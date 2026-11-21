using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Contactless;

internal sealed class ContactlessMenu : Menu
{
    public Config<bool> DriversContactless { get; private set; } = null!;
    public Config<bool> ClMfrc522 { get; private set; } = null!;
    public Config<int> Mfrc522SpiFreq { get; private set; } = null!;
    public Config<bool> ClMfrc522DebugTx { get; private set; } = null!;
    public Config<bool> ClMfrc522DebugRx { get; private set; } = null!;
    public Config<bool> ClPn532 { get; private set; } = null!;
    public Config<int> Pn532SpiFreq { get; private set; } = null!;
    public Config<bool> ClPn532DebugTx { get; private set; } = null!;
    public Config<bool> ClPn532DebugRx { get; private set; } = null!;

    internal ContactlessMenu()
    {
        DriversContactless = this.Config<bool>("DRIVERS_CONTACTLESS", isMenu: true)
            .Prompt("Contactless Device Support")
            .Default(false)
            .Help("Drivers for various contactless devices.");

        if (DriversContactless.Value)
        {
            ClMfrc522 = this.Config<bool>("CL_MFRC522")
                .Prompt("NXP MFRC522 ISO14443/Mifare Transceiver")
                .Default(false)
                .Help("This options adds driver support for the MFRC522 ISO14443/Mifare chip.");
            if (Symbols.ClMfrc522.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (ClMfrc522.Value)
            {
                if (ClMfrc522.Value)
                {
                    Mfrc522SpiFreq = this.Config<int>("MFRC522_SPI_FREQ")
                        .Prompt("SPI frequency for MFRC522")
                        .Default(1000000);
                }

                if (Symbols.DebugContactless.Value)
                {
                    ClMfrc522DebugTx = this.Config<bool>("CL_MFRC522_DEBUG_TX")
                        .Prompt("trace TX frames")
                        .Default(false);
                }

                if (Symbols.DebugContactless.Value)
                {
                    ClMfrc522DebugRx = this.Config<bool>("CL_MFRC522_DEBUG_RX")
                        .Prompt("trace RX frames")
                        .Default(false);
                }
            }

            ClPn532 = this.Config<bool>("CL_PN532")
                .Prompt("pn532 NFC-chip support")
                .Default(false)
                .Help("This options adds driver support for the PN532 NFC chip.");
            if (Symbols.ClPn532.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (ClPn532.Value)
            {
                if (ClPn532.Value)
                {
                    Pn532SpiFreq = this.Config<int>("PN532_SPI_FREQ")
                        .Prompt("SPI frequency for PN532")
                        .Default(1000000);
                }

                if (Symbols.DebugContactless.Value)
                {
                    ClPn532DebugTx = this.Config<bool>("CL_PN532_DEBUG_TX")
                        .Prompt("trace TX frames")
                        .Default(false);
                }

                if (Symbols.DebugContactless.Value)
                {
                    ClPn532DebugRx = this.Config<bool>("CL_PN532_DEBUG_RX")
                        .Prompt("trace RX frames")
                        .Default(false);
                }
            }
        }
    }
}
