using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d4Ek;

internal sealed class Sama5d4EkMenu : Menu
{
    public enum Sama5d4EkBoardVersion { Revc, Reve }
    public enum CpuFrequency { Value384mhz, Value396mhz, Value528mhz }
    public enum Sama4d4EkDramType { Mt47h128m16rt, Mt47h64m16hr }
    public enum NandFlashConfiguration { Ftl, Nxffs }
    public enum At25SerialFlashConfiguration { Mtd, Nxffs }
    public enum Wm8904MclkSource { Srcmain, Srcsck }
    public Choice<Sama5d4EkBoardVersion> SelectedSama5d4EkBoardVersion { get; private set; } = null!;
    public Choice<CpuFrequency> Frequency { get; private set; } = null!;
    public Choice<Sama4d4EkDramType> SelectedSama4d4EkDramType { get; private set; } = null!;
    public Config<bool> Sama5d4ekDramMain { get; private set; } = null!;
    public Config<bool> Sama5d4ekDramStart { get; private set; } = null!;
    public Config<bool> Sama5d4ekAt25Main { get; private set; } = null!;
    public Config<int> Sama5d4ekAt25Progsize { get; private set; } = null!;
    public Config<bool> Sama5d4ekDramBoot { get; private set; } = null!;
    public Config<bool> Sama5d4ekNandBlockmount { get; private set; } = null!;
    public Choice<NandFlashConfiguration> SelectedNandFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d4ekAt25Blockmount { get; private set; } = null!;
    public Choice<At25SerialFlashConfiguration> SelectedAt25SerialFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d4ekHsmci0Automount { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0AutomountFstype { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0AutomountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0AutomountMountpoint { get; private set; } = null!;
    public Config<int> Sama5d4ekHsmci0AutomountDdelay { get; private set; } = null!;
    public Config<int> Sama5d4ekHsmci0AutomountUdelay { get; private set; } = null!;
    public Config<bool> Sama5d4ekHsmci1Automount { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1AutomountFstype { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1AutomountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1AutomountMountpoint { get; private set; } = null!;
    public Config<int> Sama5d4ekHsmci1AutomountDdelay { get; private set; } = null!;
    public Config<int> Sama5d4ekHsmci1AutomountUdelay { get; private set; } = null!;
    public Config<bool> Sama5d4ekHsmci0Mount { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0MountFstype { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0MountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci0MountMountpoint { get; private set; } = null!;
    public Config<bool> Sama5d4ekHsmci1Mount { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1MountFstype { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1MountBlkdev { get; private set; } = null!;
    public Config<string> Sama5d4ekHsmci1MountMountpoint { get; private set; } = null!;
    public Config<bool> Sama5d4ekRomfsMount { get; private set; } = null!;
    public Config<int> Sama5d4ekRomfsRomdiskMinor { get; private set; } = null!;
    public Config<string> Sama5d4ekRomfsRomdiskDevname { get; private set; } = null!;
    public Config<int> Sama5d4ekRomfsRomdiskSectsize { get; private set; } = null!;
    public Config<string> Sama5d4ekRomfsMountMountpoint { get; private set; } = null!;
    public Config<int> Sama5d4ekUsbhostStacksize { get; private set; } = null!;
    public Config<int> Sama5d4ekUsbhostPrio { get; private set; } = null!;
    public Config<int> Sama5d4ekMxtI2cfrequency { get; private set; } = null!;
    public Config<int> Sama5d4ekMxtDevminor { get; private set; } = null!;
    public Config<int> Sama5d4ekChannel { get; private set; } = null!;
    public Config<bool> Sama5d4ekSlowclock { get; private set; } = null!;
    public Config<int> Sama5d4ekWm8904I2cfrequency { get; private set; } = null!;
    public Choice<Wm8904MclkSource> SelectedWm8904MclkSource { get; private set; } = null!;

    internal Sama5d4EkMenu()
    {
        if (Symbols.ArchBoardSama5d4Ek.Value)
        {
            SelectedSama5d4EkBoardVersion = this.Choice<Sama5d4EkBoardVersion>(choice =>
            {
                choice.Prompt("SAMA5D4-EK Board Version");
                choice.Default(Sama5d4EkBoardVersion.Revc);

                choice.Option(Sama5d4EkBoardVersion.Revc, "SAMA5D4_MB_REVC", "SAMA5D44-MB Rev. C");

                choice.Option(Sama5d4EkBoardVersion.Reve, "SAMA5D4_MB_REVE", "SAMA5D44-MB Rev. E");
            });

            Frequency = this.Choice<CpuFrequency>(choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(CpuFrequency.Value396mhz);

                choice.Option(CpuFrequency.Value384mhz, "SAMA5D4EK_384MHZ", "384 MHz");

                choice.Option(CpuFrequency.Value396mhz, "SAMA5D4EK_396MHZ", "396 MHz");

                choice.Option(CpuFrequency.Value528mhz, "SAMA5D4EK_528MHZ", "528 MHz");
            });

            if (Symbols.Sama5Ddrcs.Value)
            {
                SelectedSama4d4EkDramType = this.Choice<Sama4d4EkDramType>(choice =>
                {
                    choice.Prompt("SAMA4D4-EK DRAM Type");
                    choice.Default(Sama4d4EkDramType.Mt47h128m16rt);

                    choice.Option(Sama4d4EkDramType.Mt47h128m16rt, "SAMA5D4EK_MT47H128M16RT", "MT47H128M16RT")
                        .Help("Micron 2Gbit x16 DDR2-1066 128Mb");

                    choice.Option(Sama4d4EkDramType.Mt47h64m16hr, "SAMA5D4EK_MT47H64M16HR", "MT47H64M16HR")
                        .Help("Micron 1Gbit x16 DDR2-800 64Mb");
                });
            }

            if (Symbols.Sama5BootIsram.Value && Symbols.BuildFlat.Value)
            {
                Sama5d4ekDramMain = this.Config<bool>("SAMA5D4EK_DRAM_MAIN")
                    .Prompt("Build dram_main")
                    .Default(false)
                    .Help("dram_main is a tiny program that runs in ISRAM.  dram_main will\nenable SDRAM and load an Intel HEX program into SDRAM over the\nserial console. Then it will either (1) jump to the program in\nDRAM at address 0x2000:0000 (2) wait for you to break in with GDB to\ndebug the SDRAM program.  These different behaviors are controlled\nby SAMA5D4EK_DRAM_START.\n\nNOTE: If you use this boot loader, then your program must be built at\norigin 0x2000:0000, not at 0x2000:8000 as is customary with U-Boot.");
            }

            if (Sama5d4ekDramMain.Value)
            {
                Sama5d4ekDramStart = this.Config<bool>("SAMA5D4EK_DRAM_START")
                    .Prompt("Start DRAM program")
                    .Default(false)
                    .Help("The default behavior of the DRAM boot program is to initialize the\nDRAM, then patiently wait for you to break into the program with GDB.\nAn alternative behavior is enabled with this option:  If\nSAMA5D4EK_DRAM_START is defined, then it will not wait but will,\ninstead, immediately start the program in DRAM.");
            }

            if (Symbols.Sama5BootIsram.Value && Symbols.BuildFlat.Value)
            {
                Sama5d4ekAt25Main = this.Config<bool>("SAMA5D4EK_AT25_MAIN")
                    .Prompt("Build at25_main")
                    .Default(false)
                    .Help("at25_main is a tiny program that runs in ISRAM.  at25_main will\nenable SDRAM and configure the AT25 Serial FLASH.  It will prompt\nand then load an Intel HEX program into SDRAM over the serial\nconsole. If the program is successfully loaded in SDRAM, at25_main\nwill copy the program at the beginning of the AT26 Serial FLASH.\nIf the jumpering is set correctly, the SAMA5D4 RomBOOT loader will\nthen boot the program from the serial FLASH the next time that it\nreset.");
            }

            if (Sama5d4ekAt25Main.Value)
            {
                Sama5d4ekAt25Progsize = this.Config<int>("SAMA5D4EK_AT25_PROGSIZE")
                    .Prompt("AT25 partition size")
                    .Default(131072)
                    .Help("This is the size of the partition at the beginning to the AT25\nserial FLASH that will be used to hold the boot program.  Since\nthis program must run from SRAM, there would be no purpose int\nmaking this size any larger than the size of the internal SRAM.");
            }

            if (Symbols.Sama5BootSdram.Value && !Sama5d4ekDramMain.Value && !Sama5d4ekAt25Main.Value)
            {
                Sama5d4ekDramBoot = this.Config<bool>("SAMA5D4EK_DRAM_BOOT")
                    .Prompt("Using DRAM boot loader")
                    .Default(true)
                    .Help("Select this option if you are going to boot using the sdram_main\nbootloader (created with SAMA5D4EK_DRAM_MAIN=y).  This selection\nwill simply origin your program at 0x2000:0000 as required by the\nsdram_main bootloader (vs. 0x2000:8000 as required by U-Boot).");
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Ebics3Nand.Value)
            {
                Sama5d4ekNandBlockmount = this.Config<bool>("SAMA5D4EK_NAND_BLOCKMOUNT")
                    .Prompt("NAND FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the NAND FLASH driver when NSH starts.");
            }

            if (Sama5d4ekNandBlockmount.Value)
            {
                SelectedNandFlashConfiguration = this.Choice<NandFlashConfiguration>(choice =>
                {
                    choice.Prompt("NAND FLASH configuration");
                    choice.Default(NandFlashConfiguration.Nxffs);

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Ftl, "SAMA5D4EK_NAND_FTL", "Create NAND FLASH block driver")
                            .Help("Create the MTD driver for the NAND and \"wrap\" the NAND as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.\n\nNOTE: This options is not currently recommended.  There is not now\nNuttX file system that can handle the NAND back blocks or performs\nwear-leveling other than NXFFS and NXFFS does not use a block driver\nbut, rather, operates directly upon the NAND MTD device.");
                    }

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value && Symbols.FsNxffs.Value && Symbols.NxffsNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Nxffs, "SAMA5D4EK_NAND_NXFFS", "Create NAND FLASH NXFFS file system")
                            .Help("Create the MTD driver for the NAND and mount the NAND device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.\n\nNOTE: NXFFS is recommended because (1) it can handle the NAND back\nblocks and (1) performs wear-leveling.");
                    }
                });
            }

            if ((Symbols.BoardLateInitialize.Value || Sama5d4ekAt25Main.Value) && Symbols.Sama5Spi0.Value && Symbols.MtdAt25.Value)
            {
                Sama5d4ekAt25Blockmount = this.Config<bool>("SAMA5D4EK_AT25_BLOCKMOUNT")
                    .Prompt("AT25 serial FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT25 SPI FLASH driver when NSH starts.");
            }

            if (Sama5d4ekAt25Blockmount.Value)
            {
                SelectedAt25SerialFlashConfiguration = this.Choice<At25SerialFlashConfiguration>(choice =>
                {
                    choice.Prompt("AT25 serial FLASH configuration");
                    choice.Default(At25SerialFlashConfiguration.Mtd);

                    choice.Option(At25SerialFlashConfiguration.Mtd, "SAMA5D4EK_AT25_MTD", "Create AT25 Serial FLASH MTD driver")
                        .Help("Create the MTD driver for the AT25 that could then, for example,\nbe mounted using FAT or any other file system.  Any file system may be\nused, but there will be no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At25SerialFlashConfiguration.Nxffs, "SAMA5D4EK_AT25_NXFFS", "Create AT25 serial FLASH NXFFS file system")
                            .Help("Create the MTD driver for the AT25 and mount the AT25 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.FsAutomounter.Value)
            {
                if (Symbols.Sama5Hsmci0.Value)
                {
                    Sama5d4ekHsmci0Automount = this.Config<bool>("SAMA5D4EK_HSMCI0_AUTOMOUNT")
                        .Prompt("HSMCI0 automounter")
                        .Default(false);
                }

                if (Sama5d4ekHsmci0Automount.Value)
                {
                    Sama5d4ekHsmci0AutomountFstype = this.Config<string>("SAMA5D4EK_HSMCI0_AUTOMOUNT_FSTYPE")
                        .Prompt("HSMCI0 file system type")
                        .Default("vfat");

                    Sama5d4ekHsmci0AutomountBlkdev = this.Config<string>("SAMA5D4EK_HSMCI0_AUTOMOUNT_BLKDEV")
                        .Prompt("HSMCI0 block device")
                        .Default("/dev/mmcsd0");

                    Sama5d4ekHsmci0AutomountMountpoint = this.Config<string>("SAMA5D4EK_HSMCI0_AUTOMOUNT_MOUNTPOINT")
                        .Prompt("HSMCI0 mount point")
                        .Default("/mnt/sdcard0");

                    Sama5d4ekHsmci0AutomountDdelay = this.Config<int>("SAMA5D4EK_HSMCI0_AUTOMOUNT_DDELAY")
                        .Prompt("HSMCI0 debounce delay (milliseconds)")
                        .Default(1000);

                    Sama5d4ekHsmci0AutomountUdelay = this.Config<int>("SAMA5D4EK_HSMCI0_AUTOMOUNT_UDELAY")
                        .Prompt("HSMCI0 unmount retry delay (milliseconds)")
                        .Default(2000);
                }

                if (Symbols.Sama5Hsmci1.Value)
                {
                    Sama5d4ekHsmci1Automount = this.Config<bool>("SAMA5D4EK_HSMCI1_AUTOMOUNT")
                        .Prompt("HSMCI1 automounter")
                        .Default(false);
                }

                if (Sama5d4ekHsmci1Automount.Value)
                {
                    Sama5d4ekHsmci1AutomountFstype = this.Config<string>("SAMA5D4EK_HSMCI1_AUTOMOUNT_FSTYPE")
                        .Prompt("HSMCI1 file system type")
                        .Default("vfat");

                    Sama5d4ekHsmci1AutomountBlkdev = this.Config<string>("SAMA5D4EK_HSMCI1_AUTOMOUNT_BLKDEV")
                        .Prompt("HSMCI1 block device")
                        .Default("/dev/mmcsd1");

                    Sama5d4ekHsmci1AutomountMountpoint = this.Config<string>("SAMA5D4EK_HSMCI1_AUTOMOUNT_MOUNTPOINT")
                        .Prompt("HSMCI1 mount point")
                        .Default("/mnt/sdcard1");

                    Sama5d4ekHsmci1AutomountDdelay = this.Config<int>("SAMA5D4EK_HSMCI1_AUTOMOUNT_DDELAY")
                        .Prompt("HSMCI1 debounce delay (milliseconds)")
                        .Default(1000);

                    Sama5d4ekHsmci1AutomountUdelay = this.Config<int>("SAMA5D4EK_HSMCI1_AUTOMOUNT_UDELAY")
                        .Prompt("HSMCI1 unmount retry delay (milliseconds)")
                        .Default(2000);
                }
            }

            if (Symbols.Sama5Hsmci0.Value && !Sama5d4ekHsmci0Automount.Value)
            {
                Sama5d4ekHsmci0Mount = this.Config<bool>("SAMA5D4EK_HSMCI0_MOUNT")
                    .Prompt("HSMCI0 boot mount")
                    .Default(false);
            }

            if (Sama5d4ekHsmci0Mount.Value)
            {
                Sama5d4ekHsmci0MountFstype = this.Config<string>("SAMA5D4EK_HSMCI0_MOUNT_FSTYPE")
                    .Prompt("HSMCI0 file system type")
                    .Default("vfat");

                Sama5d4ekHsmci0MountBlkdev = this.Config<string>("SAMA5D4EK_HSMCI0_MOUNT_BLKDEV")
                    .Prompt("HSMCI0 block device")
                    .Default("/dev/mmcsd0");

                Sama5d4ekHsmci0MountMountpoint = this.Config<string>("SAMA5D4EK_HSMCI0_MOUNT_MOUNTPOINT")
                    .Prompt("HSMCI0 mount point")
                    .Default("/bin");
            }

            if (Symbols.Sama5Hsmci1.Value && !Sama5d4ekHsmci1Automount.Value)
            {
                Sama5d4ekHsmci1Mount = this.Config<bool>("SAMA5D4EK_HSMCI1_MOUNT")
                    .Prompt("HSMCI1 boot mount")
                    .Default(false);
            }

            if (Sama5d4ekHsmci1Mount.Value)
            {
                Sama5d4ekHsmci1MountFstype = this.Config<string>("SAMA5D4EK_HSMCI1_MOUNT_FSTYPE")
                    .Prompt("HSMCI1 file system type")
                    .Default("vfat");

                Sama5d4ekHsmci1MountBlkdev = this.Config<string>("SAMA5D4EK_HSMCI1_MOUNT_BLKDEV")
                    .Prompt("HSMCI1 block device")
                    .Default("/dev/mmcsd1");

                Sama5d4ekHsmci1MountMountpoint = this.Config<string>("SAMA5D4EK_HSMCI1_MOUNT_MOUNTPOINT")
                    .Prompt("HSMCI1 mount point")
                    .Default("/bin");
            }

            if (Symbols.FsRomfs.Value)
            {
                Sama5d4ekRomfsMount = this.Config<bool>("SAMA5D4EK_ROMFS_MOUNT")
                    .Prompt("ROMFS boot mount")
                    .Default(false)
                    .Help("By selecting this option, you an build mount a ROMFS file system as\npart of the system boot operation.  NOTE that the board logic\ncontains no a priori ROMFS file system.  In order to use this option,\nyou must provide the file nuttx/boards/sama5d4-ek/include/boot_romfsimg.h.\nYou might use logic in the tool at apps/tools/mkromfsimg.sh to create\nthis header file.");
            }

            if (Sama5d4ekRomfsMount.Value)
            {
                Sama5d4ekRomfsRomdiskMinor = this.Config<int>("SAMA5D4EK_ROMFS_ROMDISK_MINOR")
                    .Prompt("ROM disk minor device number")
                    .Default(0);

                Sama5d4ekRomfsRomdiskDevname = this.Config<string>("SAMA5D4EK_ROMFS_ROMDISK_DEVNAME")
                    .Prompt("ROM disk block device")
                    .Default("/dev/ram0");

                Sama5d4ekRomfsRomdiskSectsize = this.Config<int>("SAMA5D4EK_ROMFS_ROMDISK_SECTSIZE")
                    .Prompt("ROM disk sector size")
                    .Default(512);

                Sama5d4ekRomfsMountMountpoint = this.Config<string>("SAMA5D4EK_ROMFS_MOUNT_MOUNTPOINT")
                    .Prompt("ROMFS mount point")
                    .Default("/bin");
            }

            if (Symbols.Usbhost.Value)
            {
                Sama5d4ekUsbhostStacksize = this.Config<int>("SAMA5D4EK_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1536, when: static () => Symbols.UsbhostHub.Value)
                    .Default(1024, when: static () => !Symbols.UsbhostHub.Value);
            }

            if (Symbols.Usbhost.Value)
            {
                Sama5d4ekUsbhostPrio = this.Config<int>("SAMA5D4EK_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            if (Symbols.InputMxt.Value)
            {
                Sama5d4ekMxtI2cfrequency = this.Config<int>("SAMA5D4EK_MXT_I2CFREQUENCY")
                    .Prompt("maXTouch I2C frequency")
                    .Default(400000);

                Sama5d4ekMxtDevminor = this.Config<int>("SAMA5D4EK_MXT_DEVMINOR")
                    .Prompt("/dev/input minor number")
                    .Default(0);
            }

            if (Symbols.Pwm.Value && Symbols.Sama5Pwm.Value)
            {
                Sama5d4ekChannel = this.Config<int>("SAMA5D4EK_CHANNEL")
                    .Prompt("PWM channel number")
                    .Default(0, when: static () => Symbols.Sama5PwmChan0.Value)
                    .Default(1, when: static () => Symbols.Sama5PwmChan1.Value)
                    .Default(2, when: static () => Symbols.Sama5PwmChan2.Value)
                    .Default(3, when: static () => Symbols.Sama5PwmChan3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                    .Help("Selects the PWM channel number that will be used to perform the PWM\ntest.  See apps/examples/pwm.");
            }

            Sama5d4ekSlowclock = this.Config<bool>("SAMA5D4EK_SLOWCLOCK")
                .Default(static () => Symbols.SchedTickless.Value);

            if (Symbols.AudioWm8904.Value)
            {
                Sama5d4ekWm8904I2cfrequency = this.Config<int>("SAMA5D4EK_WM8904_I2CFREQUENCY")
                    .Prompt("WM8904 I2C Frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"))
                    .Help("This option selects the I2C frequency to use when communicating with\nthe WM8904 device.  The default, 400KHz, is the maximum supported by\nthe WM8904.  If you have problems communicating with the WM8904,\nthen you might want to try lowering this rate.");

                SelectedWm8904MclkSource = this.Choice<Wm8904MclkSource>(choice =>
                {
                    choice.Prompt("WM8904 MCLK source");
                    choice.Default(Wm8904MclkSource.Srcmain);

                    choice.Option(Wm8904MclkSource.Srcmain, "SAMA5D4EK_WM8904_SRCMAIN", "Main Clock (12MHz)");

                    choice.Option(Wm8904MclkSource.Srcsck, "SAMA5D4EK_WM8904_SRCSCK", "Slow XTAL (32.768KHz)");
                    if (choice.Is(Wm8904MclkSource.Srcsck))
                    {
                        Symbols.Sama5d4ekSlowclock.Value = true;
                    }
                });
            }
        }
    }
}
