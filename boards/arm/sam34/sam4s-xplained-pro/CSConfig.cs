using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4sXplainedPro;

internal sealed class Sam4sXplainedProMenu : Menu
{
    public enum NandFlashConfiguration { Ftl, Nxffs }
    public Config<int> Sam4sXplainedProCdcacmDevminor { get; private set; } = null!;
    public Config<string> Sam4sXplainedProSchedTimerDevpath { get; private set; } = null!;
    public Config<string> Sam4sXplainedProCpuloadTimerDevpath { get; private set; } = null!;
    public Config<bool> Sam34NandBlockmount { get; private set; } = null!;
    public Choice<NandFlashConfiguration> SelectedNandFlashConfiguration { get; private set; } = null!;

    internal Sam4sXplainedProMenu()
    {
        if (Symbols.ArchBoardSam4sXplainedPro.Value)
        {
            if (Symbols.Sam34Udp.Value && Symbols.Usbdev.Value && Symbols.Cdcacm.Value)
            {
                Sam4sXplainedProCdcacmDevminor = this.Config<int>("SAM4S_XPLAINED_PRO_CDCACM_DEVMINOR")
                    .Prompt("CDC/ACM Device Minor")
                    .Default(0);
            }

            if (Symbols.Timer.Value && Symbols.SystemtickExtclk.Value)
            {
                Sam4sXplainedProSchedTimerDevpath = this.Config<string>("SAM4S_XPLAINED_PRO_SCHED_TIMER_DEVPATH")
                    .Prompt("Scheduler Timer Device Path")
                    .Default("/dev/rtt0");
            }

            if (Symbols.Timer.Value && Symbols.SchedCpuloadExtclk.Value)
            {
                Sam4sXplainedProCpuloadTimerDevpath = this.Config<string>("SAM4S_XPLAINED_PRO_CPULOAD_TIMER_DEVPATH")
                    .Prompt("CPU Load Timer Device Path")
                    .Default("/dev/tc0");
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sam34Extnand.Value)
            {
                Sam34NandBlockmount = this.Config<bool>("SAM34_NAND_BLOCKMOUNT")
                    .Prompt("NAND FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the NAND FLASH driver when NSH starts.");
            }

            if (Sam34NandBlockmount.Value)
            {
                SelectedNandFlashConfiguration = this.Choice<NandFlashConfiguration>(choice =>
                {
                    choice.Prompt("NAND FLASH configuration");
                    choice.Default(NandFlashConfiguration.Nxffs);

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Ftl, "SAM34_NAND_FTL", "Create NAND FLASH block driver")
                            .Help("Create the MTD driver for the NAND and \"wrap\" the NAND as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.\n\nNOTE: This options is not currently recommended.  There is not now\nNuttX file system that can handle the NAND back blocks or performs\nwear-leveling other than NXFFS and NXFFS does not use a block driver\nbut, rather, operates directly upon the NAND MTD device.");
                    }

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value && Symbols.FsNxffs.Value && Symbols.NxffsNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Nxffs, "SAM34_NAND_NXFFS", "Create NAND FLASH NXFFS file system")
                            .Help("Create the MTD driver for the NAND and mount the NAND device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.\n\nNOTE: NXFFS is recommended because (1) it can handle the NAND back\nblocks and (1) performs wear-leveling.");
                    }
                });
            }
        }
    }
}
