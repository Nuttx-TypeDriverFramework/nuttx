using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK66f;

internal sealed class FreedomK66fMenu : Menu
{
    public Config<bool> Frdmk66fSdhcAutomount { get; private set; } = null!;
    public Config<string> Frdmk66fSdhcAutomountFstype { get; private set; } = null!;
    public Config<string> Frdmk66fSdhcAutomountBlkdev { get; private set; } = null!;
    public Config<string> Frdmk66fSdhcAutomountMountpoint { get; private set; } = null!;
    public Config<int> Frdmk66fSdhcAutomountDdelay { get; private set; } = null!;
    public Config<int> Frdmk66fSdhcAutomountUdelay { get; private set; } = null!;

    internal FreedomK66fMenu()
    {
        if (Symbols.ArchBoardFreedomK66f.Value)
        {
            if (Symbols.FsAutomounter.Value && Symbols.KinetisSdhc.Value)
            {
                Frdmk66fSdhcAutomount = this.Config<bool>("FRDMK66F_SDHC_AUTOMOUNT")
                    .Prompt("SDHC automounter")
                    .Default(false);
            }

            if (Frdmk66fSdhcAutomount.Value)
            {
                Frdmk66fSdhcAutomountFstype = this.Config<string>("FRDMK66F_SDHC_AUTOMOUNT_FSTYPE")
                    .Prompt("SDHC file system type")
                    .Default("vfat");

                Frdmk66fSdhcAutomountBlkdev = this.Config<string>("FRDMK66F_SDHC_AUTOMOUNT_BLKDEV")
                    .Prompt("SDHC block device")
                    .Default("/dev/mmcsd0");

                Frdmk66fSdhcAutomountMountpoint = this.Config<string>("FRDMK66F_SDHC_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("SDHC mount point")
                    .Default("/mnt/sdcard");

                Frdmk66fSdhcAutomountDdelay = this.Config<int>("FRDMK66F_SDHC_AUTOMOUNT_DDELAY")
                    .Prompt("SDHC debounce delay (milliseconds)")
                    .Default(1000);

                Frdmk66fSdhcAutomountUdelay = this.Config<int>("FRDMK66F_SDHC_AUTOMOUNT_UDELAY")
                    .Prompt("SDHC unmount retry delay (milliseconds)")
                    .Default(2000);
            }
        }
    }
}
