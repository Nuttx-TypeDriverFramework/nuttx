using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.FreedomK64f;

internal sealed class FreedomK64fMenu : Menu
{
    public Config<bool> Frdmk64fSdhcAutomount { get; private set; } = null!;
    public Config<string> Frdmk64fSdhcAutomountFstype { get; private set; } = null!;
    public Config<string> Frdmk64fSdhcAutomountBlkdev { get; private set; } = null!;
    public Config<string> Frdmk64fSdhcAutomountMountpoint { get; private set; } = null!;
    public Config<int> Frdmk64fSdhcAutomountDdelay { get; private set; } = null!;
    public Config<int> Frdmk64fSdhcAutomountUdelay { get; private set; } = null!;

    internal FreedomK64fMenu()
    {
        if (Symbols.ArchBoardFreedomK64f.Value)
        {
            if (Symbols.FsAutomounter.Value && Symbols.KinetisSdhc.Value)
            {
                Frdmk64fSdhcAutomount = this.Config<bool>("FRDMK64F_SDHC_AUTOMOUNT")
                    .Prompt("SDHC automounter")
                    .Default(false);
            }

            if (Frdmk64fSdhcAutomount.Value)
            {
                Frdmk64fSdhcAutomountFstype = this.Config<string>("FRDMK64F_SDHC_AUTOMOUNT_FSTYPE")
                    .Prompt("SDHC file system type")
                    .Default("vfat");

                Frdmk64fSdhcAutomountBlkdev = this.Config<string>("FRDMK64F_SDHC_AUTOMOUNT_BLKDEV")
                    .Prompt("SDHC block device")
                    .Default("/dev/mmcsd0");

                Frdmk64fSdhcAutomountMountpoint = this.Config<string>("FRDMK64F_SDHC_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("SDHC mount point")
                    .Default("/mnt/sdcard");

                Frdmk64fSdhcAutomountDdelay = this.Config<int>("FRDMK64F_SDHC_AUTOMOUNT_DDELAY")
                    .Prompt("SDHC debounce delay (milliseconds)")
                    .Default(1000);

                Frdmk64fSdhcAutomountUdelay = this.Config<int>("FRDMK64F_SDHC_AUTOMOUNT_UDELAY")
                    .Prompt("SDHC unmount retry delay (milliseconds)")
                    .Default(2000);
            }
        }
    }
}
