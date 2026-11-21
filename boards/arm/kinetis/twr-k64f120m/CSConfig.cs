using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Kinetis.TwrK64f120m;

internal sealed class TwrK64f120mMenu : Menu
{
    public Config<bool> TwrK64f120mSdhcAutomount { get; private set; } = null!;
    public Config<string> TwrK64f120mSdhcAutomountFstype { get; private set; } = null!;
    public Config<string> TwrK64f120mSdhcAutomountBlkdev { get; private set; } = null!;
    public Config<string> TwrK64f120mSdhcAutomountMountpoint { get; private set; } = null!;
    public Config<int> TwrK64f120mSdhcAutomountDdelay { get; private set; } = null!;
    public Config<int> TwrK64f120mSdhcAutomountUdelay { get; private set; } = null!;

    internal TwrK64f120mMenu()
    {
        if (Symbols.ArchBoardTwrK64f120m.Value)
        {
            if (Symbols.FsAutomounter.Value && Symbols.KinetisSdhc.Value)
            {
                TwrK64f120mSdhcAutomount = this.Config<bool>("TWR_K64F120M_SDHC_AUTOMOUNT")
                    .Prompt("SDHC automounter")
                    .Default(false);
            }

            if (TwrK64f120mSdhcAutomount.Value)
            {
                TwrK64f120mSdhcAutomountFstype = this.Config<string>("TWR_K64F120M_SDHC_AUTOMOUNT_FSTYPE")
                    .Prompt("SDHC file system type")
                    .Default("vfat");

                TwrK64f120mSdhcAutomountBlkdev = this.Config<string>("TWR_K64F120M_SDHC_AUTOMOUNT_BLKDEV")
                    .Prompt("SDHC block device")
                    .Default("/dev/mmcsd0");

                TwrK64f120mSdhcAutomountMountpoint = this.Config<string>("TWR_K64F120M_SDHC_AUTOMOUNT_MOUNTPOINT")
                    .Prompt("SDHC mount point")
                    .Default("/mnt/sdcard");

                TwrK64f120mSdhcAutomountDdelay = this.Config<int>("TWR_K64F120M_SDHC_AUTOMOUNT_DDELAY")
                    .Prompt("SDHC debounce delay (milliseconds)")
                    .Default(1000);

                TwrK64f120mSdhcAutomountUdelay = this.Config<int>("TWR_K64F120M_SDHC_AUTOMOUNT_UDELAY")
                    .Prompt("SDHC unmount retry delay (milliseconds)")
                    .Default(2000);
            }
        }
    }
}
