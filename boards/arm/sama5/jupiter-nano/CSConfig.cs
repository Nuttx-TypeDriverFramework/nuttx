using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.JupiterNano;

internal sealed class JupiterNanoMenu : Menu
{
    public enum CpuFrequency { Value384mhz, Value396mhz, Value498mhz, Value528mhz }
    public Choice<CpuFrequency> Frequency { get; private set; } = null!;
    public Config<int> JupiternanoUsbhostStacksize { get; private set; } = null!;
    public Config<int> JupiternanoUsbhostPrio { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc0 { get; private set; } = null!;
    public Config<int> Sama5Sdmmc0Size { get; private set; } = null!;
    public Config<bool> Sama5d27Sdmmc0Mount { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc0MountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc0MountMountpoint { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc0MountFstype { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc1WidthD1D8 { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc1 { get; private set; } = null!;
    public Config<int> Sama5Sdmmc1Size { get; private set; } = null!;
    public Config<bool> Sama5d27Sdmmc1Mount { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc1MountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc1MountMountpoint { get; private set; } = null!;
    public Config<string> Sama5d27Sdmmc1MountFstype { get; private set; } = null!;
    public Config<bool> MmcsdHaveCarddetect { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc1WidthD1D4 { get; private set; } = null!;
    public Config<bool> Sama5Systemreset { get; private set; } = null!;

    internal JupiterNanoMenu()
    {
        if (Symbols.ArchBoardJupiterNano.Value)
        {
            Frequency = this.Choice<CpuFrequency>(choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(CpuFrequency.Value498mhz);

                choice.Option(CpuFrequency.Value384mhz, "JUPITERNANO_384MHZ", "384 MHz");

                choice.Option(CpuFrequency.Value396mhz, "JUPITERNANO_396MHZ", "396 MHz");

                choice.Option(CpuFrequency.Value498mhz, "JUPITERNANO_498MHZ", "498 MHz");

                choice.Option(CpuFrequency.Value528mhz, "JUPITERNANO_528MHZ", "528 MHz");
            });

            if (Symbols.Usbhost.Value)
            {
                JupiternanoUsbhostStacksize = this.Config<int>("JUPITERNANO_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1536, when: static () => Symbols.UsbhostHub.Value)
                    .Default(2048, when: static () => !Symbols.UsbhostHub.Value);
            }

            if (Symbols.Usbhost.Value)
            {
                JupiternanoUsbhostPrio = this.Config<int>("JUPITERNANO_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            Sama5Sdmmc = this.Config<bool>("SAMA5_SDMMC")
                .Prompt("enable SDMMC controller")
                .Default(static () => Symbols.Sama5HaveSdmmc.Value)
                .Help("Enable SD Card interface SDMMC0. Selects SAMA5_SDMMC\nSAMA5_SDMMC0 SAMA5_SDMMC_DMA SDIO_DMA SCHED_WORKQUEUE\nSCHED_HPWORK SDIO_BLOCKSETUP");
            if (Symbols.Sama5Sdmmc.Value)
            {
                Symbols.SdioDma.Value = true;
                Symbols.SchedWorkqueue.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Mmcsd.Value = true;
                Symbols.MmcsdSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
                Symbols.ArchHaveSdio.Value = true;
                Symbols.Sama5SdmmcDma.Raw = "y";
            }

            if (Sama5Sdmmc.Value)
            {
                Sama5Sdmmc0 = this.Config<bool>("SAMA5_SDMMC0")
                    .Prompt("Enable SDMMC0 (built-in eMMC)")
                    .Default(() => !Sama5Sdmmc.Value);
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5Sdmmc0Size = this.Config<int>("SAMA5_SDMMC0_SIZE")
                    .Prompt("SDMMC0 size in bytes")
                    .Default(static () => RuleValue.From("4294967296"))
                    .Help("Size of eMMC flash in bytes. Default: 4GB");
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5d27Sdmmc0Mount = this.Config<bool>("SAMA5D27_SDMMC0_MOUNT")
                    .Prompt("Mount SDMMC0 at startup")
                    .Default(false);
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5d27Sdmmc0MountBlkdev = this.Config<string>("SAMA5D27_SDMMC0_MOUNT_BLKDEV")
                    .Prompt("SDMMC0 block device name")
                    .Default("mmc0");
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5d27Sdmmc0MountMountpoint = this.Config<string>("SAMA5D27_SDMMC0_MOUNT_MOUNTPOINT")
                    .Prompt("SDMMC0 mountpoint")
                    .Default("/mnt/sdmmc0");
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5d27Sdmmc0MountFstype = this.Config<string>("SAMA5D27_SDMMC0_MOUNT_FSTYPE")
                    .Prompt("SDMMC0 file system type")
                    .Default("vfat");
            }

            if (Sama5Sdmmc0.Value)
            {
                Sama5Sdmmc1WidthD1D8 = this.Config<bool>("SAMA5_SDMMC1_WIDTH_D1_D8")
                    .Prompt("SDMMC0 data bus width 8 bits")
                    .Default(true);
            }

            if (Sama5Sdmmc.Value)
            {
                Sama5Sdmmc1 = this.Config<bool>("SAMA5_SDMMC1")
                    .Prompt("Enable SDMMC1")
                    .Default(() => Sama5Sdmmc.Value);
                if (Symbols.Sama5Sdmmc1.Value)
                {
                    Symbols.Sama5Sdmmc1WidthD1D4.Value = true;
                }
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5Sdmmc1Size = this.Config<int>("SAMA5_SDMMC1_SIZE")
                    .Prompt("SDMMC1 size in bytes")
                    .Default(1073741824)
                    .Help("Size of SD Card in bytes. Default: 16GB");
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5d27Sdmmc1Mount = this.Config<bool>("SAMA5D27_SDMMC1_MOUNT")
                    .Prompt("Mount SDMMC1 at startup")
                    .Default(false);
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5d27Sdmmc1MountBlkdev = this.Config<string>("SAMA5D27_SDMMC1_MOUNT_BLKDEV")
                    .Prompt("SDMMC1 block device name")
                    .Default("mmc1");
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5d27Sdmmc1MountMountpoint = this.Config<string>("SAMA5D27_SDMMC1_MOUNT_MOUNTPOINT")
                    .Prompt("SDMMC1 mountpoint")
                    .Default("/mnt/sdmmc1");
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5d27Sdmmc1MountFstype = this.Config<string>("SAMA5D27_SDMMC1_MOUNT_FSTYPE")
                    .Prompt("SDMMC1 file system type")
                    .Default("vfat");
            }

            if (Sama5Sdmmc1.Value)
            {
                MmcsdHaveCarddetect = this.Config<bool>("MMCSD_HAVE_CARDDETECT")
                    .Prompt("SDMMC1 card detect")
                    .Default(true);
            }

            if (Sama5Sdmmc1.Value)
            {
                Sama5Sdmmc1WidthD1D4 = this.Config<bool>("SAMA5_SDMMC1_WIDTH_D1_D4")
                    .Prompt("SDMMC1 data bus width 4 bits")
                    .Default(true);
            }

            Sama5Systemreset = this.Config<bool>("SAMA5_SYSTEMRESET")
                .Prompt("Enable system reset - this will enable the nsh reboot command");
            if (Symbols.Sama5Systemreset.Value)
            {
                Symbols.BoardctlReset.Value = true;
            }
        }
    }
}
