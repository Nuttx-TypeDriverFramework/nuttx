using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd5e5.MetroM4;

internal sealed class MetroM4Menu : Menu
{
    public enum ExecutionMemory { Runfromflash, Runfromsram }
    public enum At24SerialEppromConfiguration { Ftl, Nxffs }
    public Choice<ExecutionMemory> SelectedExecutionMemory { get; private set; } = null!;
    public Config<bool> MetroM432khzxtal { get; private set; } = null!;
    public Config<bool> MetroM4At24Blockmount { get; private set; } = null!;
    public Choice<At24SerialEppromConfiguration> SelectedAt24SerialEppromConfiguration { get; private set; } = null!;
    public Config<bool> MetroM4UsbAutomount { get; private set; } = null!;
    public Config<string> MetroM4UsbAutomountFstype { get; private set; } = null!;
    public Config<string> MetroM4UsbAutomountBlkdev { get; private set; } = null!;
    public Config<string> MetroM4UsbAutomountMountpoint { get; private set; } = null!;
    public Config<int> MetroM4UsbAutomountDdelay { get; private set; } = null!;
    public Config<int> MetroM4UsbAutomountUdelay { get; private set; } = null!;

    internal MetroM4Menu()
    {
        if (Symbols.ArchBoardMetroM4.Value)
        {
            SelectedExecutionMemory = this.Choice<ExecutionMemory>(choice =>
            {
                choice.Prompt("Execution memory");
                choice.Default(ExecutionMemory.Runfromflash);

                if (Symbols.BootRunfromflash.Value)
                {
                    choice.Option(ExecutionMemory.Runfromflash, "METRO_M4_RUNFROMFLASH", "Run from FLASH")
                        .Help("This is the normal configuration for building METRO M4 code.");
                }

                if (Symbols.BootRunfromisram.Value)
                {
                    choice.Option(ExecutionMemory.Runfromsram, "METRO_M4_RUNFROMSRAM", "Run from SRAM")
                        .Help("During early bring-up, it is safer to execute entirely from\nSRAM until you are confident in the initialization logic.\nThen you can safely switch to FLASH.\n\nREVISIT:  This auto-selects CONFIG_BOOT_RUNFROMISRAM but I have\nfound, with some difficulty, that that choice still defaults to\nCONFIG_BOOT_RUNFROMFLASH, causing link-time failures when running\nfrom SRAM.");
                }
            });

            MetroM432khzxtal = this.Config<bool>("METRO_M4_32KHZXTAL")
                .Prompt("32.768 KHz XTAL")
                .Default(false)
                .Help("According to the schematic, a 32.768 KHz crystal is installed  on\nboard.  However, I have been unable to use this crystal and thought\nperhaps it is missing or defective on my board (there is a metal\npackage that could be a crystal on board, but I am not certain).\nAnother, more likely option is that there is a coding error on my\npart that prevents the 32.768 KHz crystal from usable(?)\n\nThe configuration defaults to using the always-on OSCULP32 as the\nslow clock source.  This option will select instead XOSC32 as the\nslow clock source.");

            if (Symbols.MtdAt24xx.Value)
            {
                MetroM4At24Blockmount = this.Config<bool>("METRO_M4_AT24_BLOCKMOUNT")
                    .Prompt("AT24 Serial EEPROM auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT24 I2C EEPROM driver when NSH starts.");
            }

            if (MetroM4At24Blockmount.Value)
            {
                SelectedAt24SerialEppromConfiguration = this.Choice<At24SerialEppromConfiguration>(choice =>
                {
                    choice.Prompt("AT24 serial EPPROM configuration");
                    choice.Default(At24SerialEppromConfiguration.Ftl);

                    choice.Option(At24SerialEppromConfiguration.Ftl, "METRO_M4_AT24_FTL", "Create AT24 block driver")
                        .Help("Create the MTD driver for the AT24 and \"wrap\" the AT24 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At24SerialEppromConfiguration.Nxffs, "METRO_M4_AT24_NXFFS", "Create AT24 NXFFS file system")
                            .Help("Create the MTD driver for the AT24 and mount the AT24 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.FsAutomounter.Value)
            {
                MetroM4UsbAutomount = this.Config<bool>("METRO_M4_USB_AUTOMOUNT")
                    .Prompt("USB automounter")
                    .Default(false);

                if (MetroM4UsbAutomount.Value)
                {
                    MetroM4UsbAutomountFstype = this.Config<string>("METRO_M4_USB_AUTOMOUNT_FSTYPE")
                        .Prompt("USB file system type")
                        .Default("vfat");

                    MetroM4UsbAutomountBlkdev = this.Config<string>("METRO_M4_USB_AUTOMOUNT_BLKDEV")
                        .Prompt("USB block device")
                        .Default("/dev/sda");

                    MetroM4UsbAutomountMountpoint = this.Config<string>("METRO_M4_USB_AUTOMOUNT_MOUNTPOINT")
                        .Prompt("USB mount point")
                        .Default("/mnt/usb");

                    MetroM4UsbAutomountDdelay = this.Config<int>("METRO_M4_USB_AUTOMOUNT_DDELAY")
                        .Prompt("USB debounce delay (milliseconds)")
                        .Default(1000);

                    MetroM4UsbAutomountUdelay = this.Config<int>("METRO_M4_USB_AUTOMOUNT_UDELAY")
                        .Prompt("USB unmount retry delay (milliseconds)")
                        .Default(2000);
                }
            }
        }
    }
}
