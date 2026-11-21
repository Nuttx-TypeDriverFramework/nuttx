using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sama5.Sama5d3xEk;

internal sealed class Sama5d3xEkMenu : Menu
{
    public enum CpuFrequency { Value384mhz, Value396mhz, Value528mhz }
    public enum SAMA5D3xEkDramType { Mt47h128m16rt, Mt47h64m16hr }
    public enum NandFlashConfiguration { Ftl, Nxffs }
    public enum At25SerialFlashConfiguration { Ftl, Nxffs }
    public enum At24SerialEppromConfiguration { Ftl, Nxffs }
    public enum Wm8904MclkSource { Srcmain, Srcsck }
    public Choice<CpuFrequency> Frequency { get; private set; } = null!;
    public Choice<SAMA5D3xEkDramType> SelectedSAMA5D3xEkDramType { get; private set; } = null!;
    public Config<bool> Sama5d3xekNoredled { get; private set; } = null!;
    public Config<bool> Sama5d3xekNorMain { get; private set; } = null!;
    public Config<bool> Sama5d3xekNorStart { get; private set; } = null!;
    public Config<bool> Sama5d3xekNandBlockmount { get; private set; } = null!;
    public Choice<NandFlashConfiguration> SelectedNandFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d3xekAt25Blockmount { get; private set; } = null!;
    public Choice<At25SerialFlashConfiguration> SelectedAt25SerialFlashConfiguration { get; private set; } = null!;
    public Config<bool> Sama5d3xekAt24Blockmount { get; private set; } = null!;
    public Choice<At24SerialEppromConfiguration> SelectedAt24SerialEppromConfiguration { get; private set; } = null!;
    public Config<int> Sama5d3xekUsbhostStacksize { get; private set; } = null!;
    public Config<int> Sama5d3xekUsbhostPrio { get; private set; } = null!;
    public Config<int> Sama5d3xekTsdDevminor { get; private set; } = null!;
    public Config<int> Sama5d3xekChannel { get; private set; } = null!;
    public Config<int> Sama5d3xekSscPort { get; private set; } = null!;
    public Config<int> Sama5d3xekSscPort2 { get; private set; } = null!;
    public Config<int> Sama5d3xekSscPort3 { get; private set; } = null!;
    public Config<int> Sama5d3xekI2scharMinor { get; private set; } = null!;
    public Config<bool> Sama5d3xekOv2640Demo { get; private set; } = null!;
    public Config<bool> Sama5d3xekSlowclock { get; private set; } = null!;
    public Config<int> Sama5d3xekWm8904I2cfrequency { get; private set; } = null!;
    public Choice<Wm8904MclkSource> SelectedWm8904MclkSource { get; private set; } = null!;

    internal Sama5d3xEkMenu()
    {
        if (Symbols.ArchBoardSama5d3xEk.Value)
        {
            Frequency = this.Choice<CpuFrequency>(choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(CpuFrequency.Value396mhz);

                choice.Option(CpuFrequency.Value384mhz, "SAMA5D3XEK_384MHZ", "384 MHz");

                choice.Option(CpuFrequency.Value396mhz, "SAMA5D3XEK_396MHZ", "396 MHz");

                choice.Option(CpuFrequency.Value528mhz, "SAMA5D3XEK_528MHZ", "528 MHz");
            });

            if (Symbols.Sama5Ddrcs.Value)
            {
                SelectedSAMA5D3xEkDramType = this.Choice<SAMA5D3xEkDramType>(choice =>
                {
                    choice.Prompt("SAMA5D3x-EK DRAM Type");
                    choice.Default(SAMA5D3xEkDramType.Mt47h128m16rt);

                    choice.Option(SAMA5D3xEkDramType.Mt47h128m16rt, "SAMA5D3XEK_MT47H128M16RT", "MT47H128M16RT")
                        .Help("Micron 2Gbit x16 DDR2-1066 128Mb");

                    choice.Option(SAMA5D3xEkDramType.Mt47h64m16hr, "SAMA5D3XEK_MT47H64M16HR", "MT47H64M16HR")
                        .Help("Micron 1Gbit x16 DDR2-800 64Mb");
                });
            }

            Sama5d3xekNoredled = this.Config<bool>("SAMA5D3XEK_NOREDLED")
                .Prompt("Red LED not available")
                .Default(false)
                .Help("By default, both the blue LED and the red LED are used by the\nSAMA5D3x-EK board logic.  However, the PIO associated with the red\nLED (PE24) has other board functions.  For example, PE24 is also the\nISI_RST reset signal to the camera interface.  So when PE24 is not\navailable to control the red LED, this configuration variable should\nbe set so that the LED logic will only used the blue LED.");

            if (Symbols.Sama5BootIsram.Value && Symbols.BuildFlat.Value)
            {
                Sama5d3xekNorMain = this.Config<bool>("SAMA5D3XEK_NOR_MAIN")
                    .Prompt("Build nor_main")
                    .Default(false)
                    .Help("nor_main is a tiny program that runs in ISRAM.  nor_main will enable\nNOR flash then either (1) jump to the program in NOR flash or (2)\nwait for you to break in with GDB to debug the NOR program.");
            }

            if (Sama5d3xekNorMain.Value)
            {
                Sama5d3xekNorStart = this.Config<bool>("SAMA5D3XEK_NOR_START")
                    .Prompt("Start NOR program")
                    .Default(false)
                    .Help("The default behavior of the NOR boot program is to initialize the\nNOR FLASH at CS0, then patiently wait for you to break into the\nprogram with GDB.  An alternative behavior is enabled with this\noption:  If SAMA5D3XEK_NOR_START is defined, then it will not wait but\nwill, instead, immediately start the program in NOR FLASH.");
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Ebics3Nand.Value)
            {
                Sama5d3xekNandBlockmount = this.Config<bool>("SAMA5D3XEK_NAND_BLOCKMOUNT")
                    .Prompt("NAND FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the NAND FLASH driver when NSH starts.");
            }

            if (Sama5d3xekNandBlockmount.Value)
            {
                SelectedNandFlashConfiguration = this.Choice<NandFlashConfiguration>(choice =>
                {
                    choice.Prompt("NAND FLASH configuration");
                    choice.Default(NandFlashConfiguration.Nxffs);

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Ftl, "SAMA5D3XEK_NAND_FTL", "Create NAND FLASH block driver")
                            .Help("Create the MTD driver for the NAND and \"wrap\" the NAND as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.\n\nNOTE: This options is not currently recommended.  There is not now\nNuttX file system that can handle the NAND back blocks or performs\nwear-leveling other than NXFFS and NXFFS does not use a block driver\nbut, rather, operates directly upon the NAND MTD device.");
                    }

                    if (Symbols.Mtd.Value && Symbols.MtdNand.Value && Symbols.FsNxffs.Value && Symbols.NxffsNand.Value)
                    {
                        choice.Option(NandFlashConfiguration.Nxffs, "SAMA5D3XEK_NAND_NXFFS", "Create NAND FLASH NXFFS file system")
                            .Help("Create the MTD driver for the NAND and mount the NAND device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.\n\nNOTE: NXFFS is recommended because (1) it can handle the NAND back\nblocks and (1) performs wear-leveling.");
                    }
                });
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Spi0.Value && Symbols.MtdAt25.Value)
            {
                Sama5d3xekAt25Blockmount = this.Config<bool>("SAMA5D3XEK_AT25_BLOCKMOUNT")
                    .Prompt("AT25 serial FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT25 SPI FLASH driver when NSH starts.");
            }

            if (Sama5d3xekAt25Blockmount.Value)
            {
                SelectedAt25SerialFlashConfiguration = this.Choice<At25SerialFlashConfiguration>(choice =>
                {
                    choice.Prompt("AT25 serial FLASH configuration");
                    choice.Default(At25SerialFlashConfiguration.Ftl);

                    choice.Option(At25SerialFlashConfiguration.Ftl, "SAMA5D3XEK_AT25_FTL", "Create AT25 Serial FLASH block driver")
                        .Help("Create the MTD driver for the AT25 and \"wrap\" the AT25 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At25SerialFlashConfiguration.Nxffs, "SAMA5D3XEK_AT25_NXFFS", "Create AT25 serial FLASH NXFFS file system")
                            .Help("Create the MTD driver for the AT25 and mount the AT25 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.BoardLateInitialize.Value && Symbols.Sama5Twi0.Value && Symbols.MtdAt24xx.Value)
            {
                Sama5d3xekAt24Blockmount = this.Config<bool>("SAMA5D3XEK_AT24_BLOCKMOUNT")
                    .Prompt("AT24 Serial EEPROM auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT24 SPI EEPROM driver when NSH starts.\n\nThe Serial EEPROM was mounted on an external adaptor board and\nconnected to the SAMA5D3x-EK thusly:\n\n- VCC -- VCC\n- GND -- GND\n- TWCK0(PA31) -- SCL\n- TWD0(PA30)  -- SDA\n\nBy default, PA30 and PA31 are SWJ-DP pins, it can be used as a pin\nfor TWI peripheral in the end application.");
            }

            if (Sama5d3xekAt24Blockmount.Value)
            {
                SelectedAt24SerialEppromConfiguration = this.Choice<At24SerialEppromConfiguration>(choice =>
                {
                    choice.Prompt("AT24 serial EPPROM configuration");
                    choice.Default(At24SerialEppromConfiguration.Ftl);

                    choice.Option(At24SerialEppromConfiguration.Ftl, "SAMA5D3XEK_AT24_FTL", "Create AT24 block driver")
                        .Help("Create the MTD driver for the AT24 and \"wrap\" the AT24 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At24SerialEppromConfiguration.Nxffs, "SAMA5D3XEK_AT24_NXFFS", "Create AT24 NXFFS file system")
                            .Help("Create the MTD driver for the AT24 and mount the AT24 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.Usbhost.Value)
            {
                Sama5d3xekUsbhostStacksize = this.Config<int>("SAMA5D3XEK_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1536, when: static () => Symbols.UsbhostHub.Value)
                    .Default(1024, when: static () => !Symbols.UsbhostHub.Value);
            }

            if (Symbols.Usbhost.Value)
            {
                Sama5d3xekUsbhostPrio = this.Config<int>("SAMA5D3XEK_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            if (Symbols.Sama5Tsd.Value)
            {
                Sama5d3xekTsdDevminor = this.Config<int>("SAMA5D3XEK_TSD_DEVMINOR")
                    .Prompt("Touchscreen device minor")
                    .Default(0)
                    .Help("This touchscreen will be register as /dev/inputN where the value of\nN is provided by this configuration setting.");
            }

            if (Symbols.Pwm.Value && Symbols.Sama5Pwm.Value)
            {
                Sama5d3xekChannel = this.Config<int>("SAMA5D3XEK_CHANNEL")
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
                    Sama5d3xekSscPort = this.Config<int>("SAMA5D3XEK_SSC_PORT")
                        .Prompt("SSC port number")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                        .Help("Specify the I2S port to use, i.e., 0 for SSC0 or 1 for SSC1");
                }

                if (Symbols.Sama5Ssc0.Value && !Symbols.Sama5Ssc1.Value)
                {
                    Sama5d3xekSscPort2 = this.Config<int>("SAMA5D3XEK_SSC_PORT")
                        .Default(0);
                }

                if (!Symbols.Sama5Ssc0.Value && Symbols.Sama5Ssc1.Value)
                {
                    Sama5d3xekSscPort3 = this.Config<int>("SAMA5D3XEK_SSC_PORT")
                        .Default(1);
                }

                Sama5d3xekI2scharMinor = this.Config<int>("SAMA5D3XEK_I2SCHAR_MINOR")
                    .Prompt("I2S character driver minor number")
                    .Default(0)
                    .Help("The minor device number to use when registering the I2S character\ndevice.  The driver will be registered at /dev/is2charN where N is\nthe value provided by this setting.");
            }

            if (Symbols.VideoOv2640.Value)
            {
                Sama5d3xekOv2640Demo = this.Config<bool>("SAMA5D3XEK_OV2640_DEMO")
                    .Prompt("SAMA5 OV2640 camera demo")
                    .Default(false)
                    .Help("Enable the SAMA5 OV2640 camera demo");
                if (Symbols.Sama5d3xekOv2640Demo.Value)
                {
                    Symbols.Sama5d3xekNoredled.Value = true;
                }
            }

            Sama5d3xekSlowclock = this.Config<bool>("SAMA5D3XEK_SLOWCLOCK")
                .Default(static () => Symbols.SchedTickless.Value);

            if (Symbols.AudioWm8904.Value)
            {
                Sama5d3xekWm8904I2cfrequency = this.Config<int>("SAMA5D3XEK_WM8904_I2CFREQUENCY")
                    .Prompt("WM8904 I2C Frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"))
                    .Help("This option selects the I2C frequency to use when communicating with\nthe WM8904 device.  The default, 400KHz, is the maximum supported by\nthe WM8904.  If you have problems communicating with the WM8904,\nthen you might want to try lowering this rate.");

                SelectedWm8904MclkSource = this.Choice<Wm8904MclkSource>(choice =>
                {
                    choice.Prompt("WM8904 MCLK source");
                    choice.Default(Wm8904MclkSource.Srcmain);

                    choice.Option(Wm8904MclkSource.Srcmain, "SAMA5D3XEK_WM8904_SRCMAIN", "Main Clock (12MHz)");
                    if (choice.Is(Wm8904MclkSource.Srcmain))
                    {
                        Symbols.Sama5d3xekSlowclock.Value = true;
                    }

                    choice.Option(Wm8904MclkSource.Srcsck, "SAMA5D3XEK_WM8904_SRCSCK", "Slow XTAL (32.768KHz)");
                });
            }
        }
    }
}
