using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK28f;

internal sealed class FreedomK28fMenu : Menu
{
    public Config<bool> Frdmk28fSdhcAutomount { get; private set; } = null!;
    public Config<string> Frdmk28fSdhcAutomountFstype { get; private set; } = null!;
    public Config<string> Frdmk28fSdhcAutomountBlkdev { get; private set; } = null!;
    public Config<string> Frdmk28fSdhcAutomountMountpoint { get; private set; } = null!;
    public Config<int> Frdmk28fSdhcAutomountDdelay { get; private set; } = null!;
    public Config<int> Frdmk28fSdhcAutomountUdelay { get; private set; } = null!;
    public Config<bool> Frdmk28fUsbAutomount { get; private set; } = null!;
    public Config<string> Frdmk28fUsbAutomountFstype { get; private set; } = null!;
    public Config<string> Frdmk28fUsbAutomountBlkdev { get; private set; } = null!;
    public Config<string> Frdmk28fUsbAutomountMountpoint { get; private set; } = null!;
    public Config<int> Frdmk28fUsbAutomountNumBlkdev { get; private set; } = null!;
    public Config<int> Frdmk28fUsbAutomountUdelay { get; private set; } = null!;

    internal FreedomK28fMenu()
    {
        if (Symbols.ArchBoardFreedomK28f.Value)
        {
            if (Symbols.FsAutomounter.Value && Symbols.KinetisSdhc.Value)
            {
                Frdmk28fSdhcAutomount = this.Config<bool>("FRDMK28F_SDHC_AUTOMOUNT")
                    .Prompt("SDHC automounter")
                    .Default(false);
            }

            if (Frdmk28fSdhcAutomount.Value)
            {
                Frdmk28fSdhcAutomountFstype = this.Config<string>("FRDMK28F_SDHC_AUTOMOUNT_FSTYPE")
                    .Prompt("SDHC file system type")
                    .Default("vfat");

                Frdmk28fSdhcAutomountBlkdev = this.Config<string>("FRDMK28F_SDHC_AUTOMOUNT_BLKDEV")
                    .Prompt("SDHC block device")
                    .Default("/dev/mmcsd0");

                Frdmk28fSdhcAutomountMountpoint = this.Config<string>("FRDMK28F_SDHC_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("SDHC mount point")
                    .Default("/mnt/sdcard");

                Frdmk28fSdhcAutomountDdelay = this.Config<int>("FRDMK28F_SDHC_AUTOMOUNT_DDELAY")
                    .Prompt("SDHC debounce delay (milliseconds)")
                    .Default(1000);

                Frdmk28fSdhcAutomountUdelay = this.Config<int>("FRDMK28F_SDHC_AUTOMOUNT_UDELAY")
                    .Prompt("SDHC unmount retry delay (milliseconds)")
                    .Default(2000);
            }

            if (Symbols.UsbhostMsc.Value && Symbols.UsbhostMscNotifier.Value)
            {
                Frdmk28fUsbAutomount = this.Config<bool>("FRDMK28F_USB_AUTOMOUNT")
                    .Prompt("USB Mass Storage automounter")
                    .Default(false);
            }

            if (Frdmk28fUsbAutomount.Value)
            {
                Frdmk28fUsbAutomountFstype = this.Config<string>("FRDMK28F_USB_AUTOMOUNT_FSTYPE")
                    .Prompt("USB file system type")
                    .Default("vfat");

                Frdmk28fUsbAutomountBlkdev = this.Config<string>("FRDMK28F_USB_AUTOMOUNT_BLKDEV")
                    .Prompt("USB block device prefix")
                    .Default("/dev/sd");

                Frdmk28fUsbAutomountMountpoint = this.Config<string>("FRDMK28F_USB_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("USB mount point prefix")
                    .Default("/mnt/usb");

                Frdmk28fUsbAutomountNumBlkdev = this.Config<int>("FRDMK28F_USB_AUTOMOUNT_NUM_BLKDEV")
                    .Prompt("Number of block devices to monitor.")
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("26"))
                    .Default(4);

                Frdmk28fUsbAutomountUdelay = this.Config<int>("FRDMK28F_USB_AUTOMOUNT_UDELAY")
                    .Prompt("USB unmount retry delay (milliseconds)")
                    .Default(2000);
            }
        }
    }
}
