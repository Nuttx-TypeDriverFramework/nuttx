using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f429iDisco;

internal sealed class Stm32f429iDiscoMenu : Menu
{
    public enum LcdInterfaceType { None, Lcdiface, Fbiface }
    public enum LcdOrientation { Landscape, Portrait, Rlandscape, Rortrait }
    public Config<bool> Stm32f429iDiscoFlash { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoFlashMinor { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoFlashPart { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoFlashConfigPart { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoFlashConfigPartNumber { get; private set; } = null!;
    public Config<string> Stm32f429iDiscoFlashPartList { get; private set; } = null!;
    public Config<string> Stm32f429iDiscoFlashPartNames { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoRammtd { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoRammtdMinor { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoRammtdSize { get; private set; } = null!;
    public Config<int> Stm32f429idiscoUsbhostStacksize { get; private set; } = null!;
    public Config<int> Stm32f429idiscoUsbhostPrio { get; private set; } = null!;
    public Config<bool> PmButtons { get; private set; } = null!;
    public Config<int> PmButtonActivity { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<bool> PmSleepWakeup { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoIli9341 { get; private set; } = null!;
    public Choice<LcdInterfaceType> SelectedLcdInterfaceType { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoIli9341Lcddevice { get; private set; } = null!;
    public Config<int> Stm32f429iDiscoIli9341Spifrequency { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoIli9341Spibits16 { get; private set; } = null!;
    public Choice<LcdOrientation> SelectedLcdOrientation { get; private set; } = null!;
    public Config<bool> Stm32f429iDiscoHighpri { get; private set; } = null!;

    internal Stm32f429iDiscoMenu()
    {
        if (Symbols.ArchBoardStm32f429iDisco.Value)
        {
            Stm32f429iDiscoFlash = this.Config<bool>("STM32F429I_DISCO_FLASH")
                .Prompt("MTD driver for external 8Mbyte SST25 FLASH on SPI4")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Stm32f429iDiscoFlash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdSst25xx.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.Stm32Spi4.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (Stm32f429iDiscoFlash.Value)
            {
                Stm32f429iDiscoFlashMinor = this.Config<int>("STM32F429I_DISCO_FLASH_MINOR")
                    .Prompt("Minor number for the FLASH /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the FLASH MTD /dev entry");
            }

            if (Stm32f429iDiscoFlash.Value)
            {
                Stm32f429iDiscoFlashPart = this.Config<bool>("STM32F429I_DISCO_FLASH_PART")
                    .Prompt("Enable partition support on FLASH")
                    .Default(false)
                    .Help("Enables creation of partitions on the FLASH");
            }

            if (Stm32f429iDiscoFlashPart.Value)
            {
                if (Symbols.PlatformConfigdata.Value)
                {
                    Stm32f429iDiscoFlashConfigPart = this.Config<bool>("STM32F429I_DISCO_FLASH_CONFIG_PART")
                        .Prompt("Create application config data partition on FLASH")
                        .Default(true)
                        .Help("Enables creation of a /dev/config partition on the FLASH");
                }
            }

            if (Stm32f429iDiscoFlashConfigPart.Value)
            {
                Stm32f429iDiscoFlashConfigPartNumber = this.Config<int>("STM32F429I_DISCO_FLASH_CONFIG_PART_NUMBER")
                    .Prompt("Index number of config partition (in list below)")
                    .Default(0)
                    .Help("Specifies the index number of the config data partition\nfrom the partition list.");
            }

            if (Stm32f429iDiscoFlashPart.Value)
            {
                Stm32f429iDiscoFlashPartList = this.Config<string>("STM32F429I_DISCO_FLASH_PART_LIST")
                    .Prompt("Flash partition size list")
                    .Default("4,8188")
                    .Help("Comma separated list of partition sizes in KB.");
            }

            if (Stm32f429iDiscoFlashPart.Value)
            {
                if (Symbols.MtdPartitionNames.Value)
                {
                    Stm32f429iDiscoFlashPartNames = this.Config<string>("STM32F429I_DISCO_FLASH_PART_NAMES")
                        .Prompt("Flash partition name list")
                        .Default("config,rfs")
                        .Help("Comma separated list of partition names.");
                }
            }

            Stm32f429iDiscoRammtd = this.Config<bool>("STM32F429I_DISCO_RAMMTD")
                .Prompt("MTD driver for SMARTFS RAM disk")
                .Default(false)
                .Help("Configures an MTD based RAM device for use with SMARTFS.");
            if (Symbols.Stm32f429iDiscoRammtd.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.Rammtd.Value = true;
            }

            if (Stm32f429iDiscoRammtd.Value)
            {
                Stm32f429iDiscoRammtdMinor = this.Config<int>("STM32F429I_DISCO_RAMMTD_MINOR")
                    .Prompt("Minor number for RAM /dev/smart entry")
                    .Default(1)
                    .Help("Sets the minor number for the RAM MTD /dev entry");
            }

            if (Stm32f429iDiscoRammtd.Value)
            {
                Stm32f429iDiscoRammtdSize = this.Config<int>("STM32F429I_DISCO_RAMMTD_SIZE")
                    .Prompt("Size in KB of the RAM device to create")
                    .Default(32)
                    .Help("Sets the size of static RAM allocation for the SMART RAM device");
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f429idiscoUsbhostStacksize = this.Config<int>("STM32F429IDISCO_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1024);
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f429idiscoUsbhostPrio = this.Config<int>("STM32F429IDISCO_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            if (Symbols.Pm.Value && Symbols.ArchIrqbuttons.Value)
            {
                PmButtons = this.Config<bool>("PM_BUTTONS")
                    .Prompt("PM Button support")
                    .Default(false)
                    .Help("Enable PM button EXTI interrupts to support PM testing");
            }

            if (PmButtons.Value)
            {
                PmButtonActivity = this.Config<int>("PM_BUTTON_ACTIVITY")
                    .Prompt("Button PM activity weight")
                    .Default(10)
                    .Help("The activity weight to report to the power management subsystem when a button is pressed.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                    .Prompt("PM_STANDBY delay (seconds)")
                    .Default(15)
                    .Help("Number of seconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                    .Prompt("PM_STANDBY delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeup = this.Config<bool>("PM_SLEEP_WAKEUP")
                    .Prompt("PM_SLEEP wake-up alarm")
                    .Default(false)
                    .Help("Wake-up of PM_SLEEP mode after a delay and resume normal operation.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupSec = this.Config<int>("PM_SLEEP_WAKEUP_SEC")
                    .Prompt("PM_SLEEP delay (seconds)")
                    .Default(10)
                    .Help("Number of seconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupNsec = this.Config<int>("PM_SLEEP_WAKEUP_NSEC")
                    .Prompt("PM_SLEEP delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }

            Stm32f429iDiscoIli9341 = this.Config<bool>("STM32F429I_DISCO_ILI9341", isMenu: true)
                .Prompt("LCD driver for ILI9341 Liquid Crystal Display Controller")
                .Default(false)
                .Help("Enables  support for a connected display based on ili9341 LCD Single Chip\nDriver. This sub driver supports only communication with the display driver\nconnected via 4-wire serial (spi) mcu interface.");

            if (Stm32f429iDiscoIli9341.Value)
            {
                SelectedLcdInterfaceType = this.Choice<LcdInterfaceType>(choice =>
                {
                    choice.Prompt("LCD Interface Type");
                    choice.Default(LcdInterfaceType.None, when: static () => !Symbols.LcdIli9341.Value && !Symbols.Stm32Ltdc.Value);
                    choice.Default(LcdInterfaceType.Lcdiface, when: static () => Symbols.LcdIli9341.Value && !Symbols.Stm32Ltdc.Value);
                    choice.Default(LcdInterfaceType.Fbiface, when: static () => Symbols.Stm32Ltdc.Value);

                    choice.Option(LcdInterfaceType.None, "STM32F429I_DISCO_ILI9341_NONE", "No LCD interface");

                    if (Symbols.LcdIli9341.Value)
                    {
                        choice.Option(LcdInterfaceType.Lcdiface, "STM32F429I_DISCO_ILI9341_LCDIFACE", "Enable support for nuttx LCD interface")
                            .Help("Enable lcd driver support for the nuttx lcd interface.");
                    }

                    if (Symbols.Stm32Ltdc.Value)
                    {
                        choice.Option(LcdInterfaceType.Fbiface, "STM32F429I_DISCO_ILI9341_FBIFACE", "Enable support for nuttx framebuffer interface")
                            .Help("Enable lcd driver support for the nuttx framebuffer interface to displaying\ndata via ltdc controller of the stm32f429i mcu.");
                    }
                });

                if (SelectedLcdInterfaceType.Is(LcdInterfaceType.Lcdiface))
                {
                    if (SelectedLcdInterfaceType.Is(LcdInterfaceType.Lcdiface))
                    {
                        Stm32f429iDiscoIli9341Lcddevice = this.Config<int>("STM32F429I_DISCO_ILI9341_LCDDEVICE")
                            .Prompt("LCD interface")
                            .Default(0)
                            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                            .Help("Define the lcd interface which should be used. This must be\ncorresponding to the configured ili9341 LCD device in the driver\nsection.");
                    }

                    Stm32f429iDiscoIli9341Spifrequency = this.Config<int>("STM32F429I_DISCO_ILI9341_SPIFREQUENCY")
                        .Prompt("SPI frequency")
                        .Default(12000000)
                        .Help("Define the bus frequency of the SPI device.");

                    Stm32f429iDiscoIli9341Spibits16 = this.Config<bool>("STM32F429I_DISCO_ILI9341_SPIBITS16")
                        .Prompt("Enable 16 bit pixel read/write")
                        .Default(false)
                        .Help("This enables faster 16-bit SPI mode for transmitting or receiving pixel data\nto or from the display gram. But uses default 8-bit SPI mode for all other\ndisplay operations.");
                }

                if (SelectedLcdInterfaceType.Is(LcdInterfaceType.Fbiface))
                {
                    SelectedLcdOrientation = this.Choice<LcdOrientation>(choice =>
                    {
                        choice.Prompt("LCD Orientation");
                        choice.Default(LcdOrientation.Portrait);
                        choice.Help("Configure display orientation.");

                        choice.Option(LcdOrientation.Landscape, "STM32F429I_DISCO_ILI9341_FBIFACE_LANDSCAPE", "Landscape orientation")
                            .Help("Define for \"landscape\" orientation support.");

                        choice.Option(LcdOrientation.Portrait, "STM32F429I_DISCO_ILI9341_FBIFACE_PORTRAIT", "Portrait orientation")
                            .Help("Define for \"portrait\" orientation support.");

                        choice.Option(LcdOrientation.Rlandscape, "STM32F429I_DISCO_ILI9341_FBIFACE_RLANDSCAPE", "Reverse landscape orientation")
                            .Help("Define for \"reverse landscape\" orientation support.");

                        choice.Option(LcdOrientation.Rortrait, "STM32F429I_DISCO_ILI9341_FBIFACE_RORTRAIT", "Reverse portrait display")
                            .Help("Define for \"reverse portrait\" orientation support.");
                    });
                }
            }

            Stm32f429iDiscoHighpri = this.Config<bool>("STM32F429I_DISCO_HIGHPRI")
                .Prompt("High priority interrupt test")
                .Default(false);
        }
    }
}
