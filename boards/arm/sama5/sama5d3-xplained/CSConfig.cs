using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d3Xplained;

internal sealed class Sama5d3XplainedMenu : Menu
{
    public enum CpuFrequency { Value384mhz, Value396mhz, Value528mhz }
    public enum Sama5d3XplainedDramType { Mt47h128m16rt, Mt47h64m16hr }
    public enum NandFlashConfiguration { Ftl, Nxffs }
    public enum At25SerialFlashConfiguration { Ftl, Nxffs }
    public Choice<CpuFrequency> Frequency { get; private set; } = null!;
    public Config<bool> Sama5d3xplainedSlowclock { get; private set; } = null!;
    public Choice<Sama5d3XplainedDramType> SelectedSama5d3XplainedDramType { get; private set; } = null!;
    public Config<bool> Sama5d3xplainedNandBlockmount { get; private set; } = null!;
    public Choice<NandFlashConfiguration> SelectedNandFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d3xplainedAt25Automount { get; private set; } = null!;
    public Choice<At25SerialFlashConfiguration> SelectedAt25SerialFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d3xplainedHsmci0Mount { get; private set; } = null!;
    public Config<string> Sama5d3xplainedHsmci0MountFstype { get; private set; } = null!;
    public Config<string> Sama5d3xplainedHsmci0MountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d3xplainedHsmci0MountMountpoint { get; private set; } = null!;
    public Config<int> Sama5d3xplainedRomfsRomdiskMinor { get; private set; } = null!;
    public Config<int> Sama5d3xplainedRomfsRomdiskSectsize { get; private set; } = null!;
    public Config<int> Sama5d3xplainedUsbhostStacksize { get; private set; } = null!;
    public Config<int> Sama5d3xplainedUsbhostPrio { get; private set; } = null!;
    public Config<int> Sama5d3xplainedChannel { get; private set; } = null!;
    public Config<int> Sama5d3xplainedSscPort { get; private set; } = null!;
    public Config<int> Sama5d3xplainedSscPort2 { get; private set; } = null!;
    public Config<int> Sama5d3xplainedSscPort3 { get; private set; } = null!;
    public Config<int> Sama5d3xplainedI2scharMinor { get; private set; } = null!;

    internal Sama5d3XplainedMenu()
    {
        if (Symbols.ArchBoardSama5d3Xplained.Value)
        {
            Frequency = this.Choice<CpuFrequency>(choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(CpuFrequency.Value396mhz);

                choice.Option(CpuFrequency.Value384mhz, "SAMA5D3XPLAINED_384MHZ", "384 MHz");

                choice.Option(CpuFrequency.Value396mhz, "SAMA5D3XPLAINED_396MHZ", "396 MHz");

                choice.Option(CpuFrequency.Value528mhz, "SAMA5D3XPLAINED_528MHZ", "528 MHz");
            });

            Sama5d3xplainedSlowclock = this.Config<bool>("SAMA5D3XPLAINED_SLOWCLOCK")
                .Default(static () => Symbols.SchedTickless.Value);

            if (Symbols.Sama5Ddrcs.Value)
            {
                SelectedSama5d3XplainedDramType = this.Choice<Sama5d3XplainedDramType>(choice =>
                {
                    choice.Prompt("SAMA5D3-Xplained DRAM Type");
                    choice.Default(Sama5d3XplainedDramType.Mt47h128m16rt);

                    choice.Option(Sama5d3XplainedDramType.Mt47h128m16rt, "SAMA5D3XPLAINED_MT47H128M16RT", "MT47H128M16RT")
                        .Help("Micron 2Gbit x16 DDR2-1066 128Mb");

                    choice.Option(Sama5d3XplainedDramType.Mt47h64m16hr, "SAMA5D3XPLAINED_MT47H64M16HR", "MT47H64M16HR")
                        .Help("Micron 1Gbit x16 DDR2-800 64Mb");
                });
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Ebics3Nand.Value)
            {
                Sama5d3xplainedNandBlockmount = this.Config<bool>("SAMA5D3XPLAINED_NAND_BLOCKMOUNT")
                    .Prompt("NAND FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the NAND FLASH driver when NSH starts.");
            }

            if (Sama5d3xplainedNandBlockmount.Value)
            {
                SelectedNandFlashConfiguration = this.Choice<NandFlashConfiguration>(choice =>
                {
                    choice.Prompt("NAND FLASH configuration");
                    choice.Default(NandFlashConfiguration.Nxffs);

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Ftl, "SAMA5D3XPLAINED_NAND_FTL", "Create NAND FLASH block driver")
                            .Help("Create the MTD driver for the NAND and \"wrap\" the NAND as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.\n\nNOTE: This options is not currently recommended.  There is not now\nNuttX file system that can handle the NAND back blocks or performs\nwear-leveling other than NXFFS and NXFFS does not use a block driver\nbut, rather, operates directly upon the NAND MTD device.");
                    }

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value && Symbols.FsNxffs.Value && Symbols.NxffsNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Nxffs, "SAMA5D3XPLAINED_NAND_NXFFS", "Create NAND FLASH NXFFS file system")
                            .Help("Create the MTD driver for the NAND and mount the NAND device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.\n\nNOTE: NXFFS is recommended because (1) it can handle the NAND back\nblocks and (1) performs wear-leveling.");
                    }
                });
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Spi0.Value && Symbols.MtdAt25.Value)
            {
                Sama5d3xplainedAt25Automount = this.Config<bool>("SAMA5D3XPLAINED_AT25_AUTOMOUNT")
                    .Prompt("AT25 serial FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT25 SPI FLASH driver when NSH starts.");
            }

            if (Sama5d3xplainedAt25Automount.Value)
            {
                SelectedAt25SerialFlashConfiguration = this.Choice<At25SerialFlashConfiguration>(choice =>
                {
                    choice.Prompt("AT25 serial FLASH configuration");
                    choice.Default(At25SerialFlashConfiguration.Ftl);

                    choice.Option(At25SerialFlashConfiguration.Ftl, "SAMA5D3XPLAINED_AT25_FTL", "Create AT25 Serial FLASH block driver")
                        .Help("Create the MTD driver for the AT25 and \"wrap\" the AT25 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At25SerialFlashConfiguration.Nxffs, "SAMA5D3XPLAINED_AT25_NXFFS", "Create AT25 serial FLASH NXFFS file system")
                            .Help("Create the MTD driver for the AT25 and mount the AT25 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.Sama5Hsmci0.Value)
            {
                Sama5d3xplainedHsmci0Mount = this.Config<bool>("SAMA5D3XPLAINED_HSMCI0_MOUNT")
                    .Prompt("HSMCI0 boot mount")
                    .Default(false);
            }

            if (Sama5d3xplainedHsmci0Mount.Value)
            {
                Sama5d3xplainedHsmci0MountFstype = this.Config<string>("SAMA5D3XPLAINED_HSMCI0_MOUNT_FSTYPE")
                    .Prompt("HSMCI0 file system type")
                    .Default("vfat");

                Sama5d3xplainedHsmci0MountBlkdev = this.Config<string>("SAMA5D3XPLAINED_HSMCI0_MOUNT_BLKDEV")
                    .Prompt("HSMCI0 block device")
                    .Default("/dev/mmcsd0");

                Sama5d3xplainedHsmci0MountMountpoint = this.Config<string>("SAMA5D3XPLAINED_HSMCI0_MOUNT_MOUNTPOINT")
                    .Prompt("HSMCI0 mount point")
                    .Default("/bin");
            }

            Sama5d3xplainedRomfsRomdiskMinor = this.Config<int>("SAMA5D3XPLAINED_ROMFS_ROMDISK_MINOR")
                .Prompt("ROM disk minor device number")
                .Default(0);

            Sama5d3xplainedRomfsRomdiskSectsize = this.Config<int>("SAMA5D3XPLAINED_ROMFS_ROMDISK_SECTSIZE")
                .Prompt("ROM disk sector size")
                .Default(512);

            if (Symbols.Usbhost.Value)
            {
                Sama5d3xplainedUsbhostStacksize = this.Config<int>("SAMA5D3XPLAINED_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1536, when: static () => Symbols.UsbhostHub.Value)
                    .Default(1024, when: static () => !Symbols.UsbhostHub.Value);
            }

            if (Symbols.Usbhost.Value)
            {
                Sama5d3xplainedUsbhostPrio = this.Config<int>("SAMA5D3XPLAINED_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            if (Symbols.Pwm.Value && Symbols.Sama5Pwm.Value)
            {
                Sama5d3xplainedChannel = this.Config<int>("SAMA5D3XPLAINED_CHANNEL")
                    .Prompt("PWM channel number")
                    .Default(0, when: static () => Symbols.Sama5PwmChan0.Value)
                    .Default(1, when: static () => Symbols.Sama5PwmChan1.Value)
                    .Default(2, when: static () => Symbols.Sama5PwmChan2.Value)
                    .Default(3, when: static () => Symbols.Sama5PwmChan3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Selects the PWM channel number that will be used to perform the PWM\ntest.  See apps/examples/pwm.");
            }

            if (Symbols.AudioI2schar.Value && (Symbols.Sama5Ssc0.Value || Symbols.Sama5Ssc1.Value))
            {
                if (Symbols.Sama5Ssc0.Value && Symbols.Sama5Ssc1.Value)
                {
                    Sama5d3xplainedSscPort = this.Config<int>("SAMA5D3XPLAINED_SSC_PORT")
                        .Prompt("SSC port number")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                        .Help("Specify the I2S port to use, i.e., 0 for SSC0 or 1 for SSC1");
                }

                if (Symbols.Sama5Ssc0.Value && !Symbols.Sama5Ssc1.Value)
                {
                    Sama5d3xplainedSscPort2 = this.Config<int>("SAMA5D3XPLAINED_SSC_PORT")
                        .Default(0);
                }

                if (!Symbols.Sama5Ssc0.Value && Symbols.Sama5Ssc1.Value)
                {
                    Sama5d3xplainedSscPort3 = this.Config<int>("SAMA5D3XPLAINED_SSC_PORT")
                        .Default(1);
                }

                Sama5d3xplainedI2scharMinor = this.Config<int>("SAMA5D3XPLAINED_I2SCHAR_MINOR")
                    .Prompt("I2S character driver minor number")
                    .Default(0)
                    .Help("The minor device number to use when registering the I2S character\ndevice.  The driver will be registered at /dev/is2charN where N is\nthe value provided by this setting.");
            }
        }
    }
}
