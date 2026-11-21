using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Litex.ArtyA7;

internal sealed class ArtyA7Menu : Menu
{
    public Config<bool> LitexSdio { get; private set; } = null!;
    public Config<bool> LitexSdio1 { get; private set; } = null!;
    public Config<int> LitexIdmodeFreq { get; private set; } = null!;
    public Config<int> LitexMmcxfrFreq { get; private set; } = null!;
    public Config<int> LitexSd4bitFreq { get; private set; } = null!;
    public Config<bool> LitexSdioMount { get; private set; } = null!;
    public Config<string> LitexSdioMountBlkdev { get; private set; } = null!;
    public Config<string> LitexSdioMountMountpoint { get; private set; } = null!;
    public Config<string> LitexSdioMountFstype { get; private set; } = null!;
    public Config<bool> LitexApplicationRamdisk { get; private set; } = null!;

    internal ArtyA7Menu()
    {
        if (Symbols.ArchBoardArtyA7.Value)
        {
            LitexSdio = this.Config<bool>("LITEX_SDIO")
                .Prompt("SDIO")
                .Default(false);
            if (Symbols.LitexSdio.Value)
            {
                Symbols.SchedHpwork.Value = true;
                Symbols.Mmcsd.Value = true;
                Symbols.MmcsdSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
                Symbols.ArchHaveSdio.Value = true;
                Symbols.SdioDma.Value = true;
            }

            if (LitexSdio.Value)
            {
                LitexSdio1 = this.Config<bool>("LITEX_SDIO1")
                    .Prompt("Enable SDIO1")
                    .Default(() => LitexSdio.Value);
                if (Symbols.LitexSdio1.Value)
                {
                    Symbols.LitexSdioDma.Raw = "y";
                }

                LitexIdmodeFreq = this.Config<int>("LITEX_IDMODE_FREQ")
                    .Prompt("ID mode frequency")
                    .Default(400000)
                    .Help("Initial, ID mode SD frequency");

                LitexMmcxfrFreq = this.Config<int>("LITEX_MMCXFR_FREQ")
                    .Prompt("MMC transfer frequency")
                    .Default(25000000)
                    .Help("Frequency to use for transferring data to/from an MMC card");

                LitexSd4bitFreq = this.Config<int>("LITEX_SD4BIT_FREQ")
                    .Prompt("SD 4-bit transfer frequency")
                    .Default(50000000)
                    .Help("Frequency to use for transferring data to/from an SD card using all four data lines.");

                LitexSdioMount = this.Config<bool>("LITEX_SDIO_MOUNT")
                    .Prompt("Mount SDIO at startup")
                    .Default(false);

                LitexSdioMountBlkdev = this.Config<string>("LITEX_SDIO_MOUNT_BLKDEV")
                    .Prompt("SDIO block device name")
                    .Default("/dev/mmcsd0");

                LitexSdioMountMountpoint = this.Config<string>("LITEX_SDIO_MOUNT_MOUNTPOINT")
                    .Prompt("SDIO mountpoint")
                    .Default("/mnt");

                LitexSdioMountFstype = this.Config<string>("LITEX_SDIO_MOUNT_FSTYPE")
                    .Prompt("SDIO file system type")
                    .Default("vfat");
            }

            if (Symbols.BuildKernel.Value)
            {
                LitexApplicationRamdisk = this.Config<bool>("LITEX_APPLICATION_RAMDISK")
                    .Prompt("Use application ramdisk")
                    .Help("The application ramdisk is currently only intended only to hold\napplication elfs in the romfs format. These applications must loaded\nexternally into ram through litex_term, or similar method.");
            }
        }
    }
}
