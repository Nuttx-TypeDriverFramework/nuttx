using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Tiva.Tm4c123gLaunchpad;

internal sealed class Tm4c123gLaunchpadMenu : Menu
{
    public enum At24SerialEppromConfiguration { Ftl, Nxffs }
    public enum Can0RxPinSelection { Pf0, Pb4, Pe4 }
    public enum Can0TxPinSelection { Pf3, Pb5, Pe5 }
    public Config<bool> Tm4c123gLaunchpadAt24Blockmount { get; private set; } = null!;
    public Choice<At24SerialEppromConfiguration> SelectedAt24SerialEppromConfiguration { get; private set; } = null!;
    public Choice<Can0RxPinSelection> SelectedCan0RxPinSelection { get; private set; } = null!;
    public Choice<Can0TxPinSelection> SelectedCan0TxPinSelection { get; private set; } = null!;

    internal Tm4c123gLaunchpadMenu()
    {
        if (Symbols.ArchBoardTm4c123gLaunchpad.Value)
        {
            if (Symbols.BoardLateInitialize.Value && Symbols.TivaI2c0.Value && Symbols.MtdAt24xx.Value)
            {
                Tm4c123gLaunchpadAt24Blockmount = this.Config<bool>("TM4C123G_LAUNCHPAD_AT24_BLOCKMOUNT")
                    .Prompt("AT24 Serial EEPROM auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT24 SPI EEPROM driver when NSH starts.\n\nThe Serial EEPROM was mounted on an external adaptor board and\nconnected to the LaunchPad thusly:\n\n- VCC -- VCC\n- GND -- GND\n- PB2 -- SCL\n- PB3 -- SDA");
            }

            if (Tm4c123gLaunchpadAt24Blockmount.Value)
            {
                SelectedAt24SerialEppromConfiguration = this.Choice<At24SerialEppromConfiguration>(choice =>
                {
                    choice.Prompt("AT24 serial EPPROM configuration");
                    choice.Default(At24SerialEppromConfiguration.Ftl);

                    choice.Option(At24SerialEppromConfiguration.Ftl, "TM4C123G_LAUNCHPAD_AT24_FTL", "Create AT24 block driver")
                        .Help("Create the MTD driver for the AT24 and \"wrap\" the AT24 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At24SerialEppromConfiguration.Nxffs, "TM4C123G_LAUNCHPAD_AT24_NXFFS", "Create AT24 NXFFS file system")
                            .Help("Create the MTD driver for the AT24 and mount the AT24 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.TivaCan0.Value)
            {
                SelectedCan0RxPinSelection = this.Choice<Can0RxPinSelection>(choice =>
                {
                    choice.Prompt("CAN0 RX pin selection");
                    choice.Default(Can0RxPinSelection.Pe4);

                    choice.Option(Can0RxPinSelection.Pf0, "TM4C123G_LAUNCHPAD_CAN0RX_PF0", "Use pin 0 on GPIO port F");

                    choice.Option(Can0RxPinSelection.Pb4, "TM4C123G_LAUNCHPAD_CAN0RX_PB4", "Use pin 4 on GPIO port B");

                    choice.Option(Can0RxPinSelection.Pe4, "TM4C123G_LAUNCHPAD_CAN0RX_PE4", "Use pin 4 on GPIO port E");
                });
            }

            if (Symbols.TivaCan0.Value)
            {
                SelectedCan0TxPinSelection = this.Choice<Can0TxPinSelection>(choice =>
                {
                    choice.Prompt("CAN0 TX pin selection");
                    choice.Default(Can0TxPinSelection.Pe5);

                    choice.Option(Can0TxPinSelection.Pf3, "TM4C123G_LAUNCHPAD_CAN0TX_PF3", "Use pin 3 on GPIO port F");

                    choice.Option(Can0TxPinSelection.Pb5, "TM4C123G_LAUNCHPAD_CAN0TX_PB5", "Use pin 5 on GPIO port B");

                    choice.Option(Can0TxPinSelection.Pe5, "TM4C123G_LAUNCHPAD_CAN0TX_PE5", "Use pin 5 on GPIO port E");
                });
            }
        }
    }
}
