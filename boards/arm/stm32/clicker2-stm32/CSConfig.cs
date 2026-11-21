using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Clicker2Stm32;

internal sealed class Clicker2Stm32Menu : Menu
{
    public Config<bool> Clicker2Stm32Mb1Spi { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb2Spi { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb1Bee { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb2Bee { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mrf24j40lhVerbose { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb1Xbee { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb2Xbee { get; private set; } = null!;
    public Config<bool> Clicker2Stm32XbeelhVerbose { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb1Mmcsd { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb2Mmcsd { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb1MmcsdAutomount { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb1MmcsdAutomountFstype { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb1MmcsdAutomountBlkdev { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb1MmcsdAutomountMountpoint { get; private set; } = null!;
    public Config<int> Clicker2Stm32Mb1MmcsdAutomountDdelay { get; private set; } = null!;
    public Config<int> Clicker2Stm32Mb1MmcsdAutomountUdelay { get; private set; } = null!;
    public Config<bool> Clicker2Stm32Mb2MmcsdAutomount { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb2MmcsdAutomountFstype { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb2MmcsdAutomountBlkdev { get; private set; } = null!;
    public Config<string> Clicker2Stm32Mb2MmcsdAutomountMountpoint { get; private set; } = null!;
    public Config<int> Clicker2Stm32Mb2MmcsdAutomountDdelay { get; private set; } = null!;
    public Config<int> Clicker2Stm32Mb2MmcsdAutomountUdelay { get; private set; } = null!;
    public Config<bool> Clicker2Stm32SyslogFile { get; private set; } = null!;
    public Config<string> Clicker2Stm32SyslogFilePath { get; private set; } = null!;
    public Config<int> Clicker2Stm32SyslogFileDelay { get; private set; } = null!;
    public Config<Hex> Clicker2Stm32RndisMacaddr { get; private set; } = null!;

    internal Clicker2Stm32Menu()
    {
        if (Symbols.ArchBoardClicker2Stm32.Value)
        {
            Clicker2Stm32Mb1Spi = this.Config<bool>("CLICKER2_STM32_MB1_SPI")
                .Prompt("mikroBUS1 SPI")
                .Default(false)
                .Help("Enable SPI support on mikroBUS1 (STM32 SPI3)");
            if (Symbols.Clicker2Stm32Mb1Spi.Value)
            {
                Symbols.Stm32Spi3.Value = true;
            }

            Clicker2Stm32Mb2Spi = this.Config<bool>("CLICKER2_STM32_MB2_SPI")
                .Prompt("mikroBUS2 SPI")
                .Default(false)
                .Help("Enable SPI support on mikroBUS1 (STM32 SPI2)");
            if (Symbols.Clicker2Stm32Mb2Spi.Value)
            {
                Symbols.Stm32Spi2.Value = true;
            }

            if (Symbols.Ieee802154Mrf24j40.Value)
            {
                Clicker2Stm32Mb1Bee = this.Config<bool>("CLICKER2_STM32_MB1_BEE")
                    .Prompt("mikroBUS1 MRF24J40 BEE")
                    .Default(true)
                    .Help("Enable support for MRF24J40 BEE on mikroBUS1");
                if (Symbols.Clicker2Stm32Mb1Bee.Value)
                {
                    Symbols.Clicker2Stm32Mb1Spi.Value = true;
                }
            }

            if (Symbols.Ieee802154Mrf24j40.Value)
            {
                Clicker2Stm32Mb2Bee = this.Config<bool>("CLICKER2_STM32_MB2_BEE")
                    .Prompt("mikroBUS2 MRF24J40 BEE")
                    .Default(false)
                    .Help("Enable support for MRF24J40 BEE on mikroBUS2");
                if (Symbols.Clicker2Stm32Mb2Bee.Value)
                {
                    Symbols.Clicker2Stm32Mb2Spi.Value = true;
                }
            }

            if (Symbols.Ieee802154Mrf24j40.Value && Symbols.DebugWirelessInfo.Value)
            {
                Clicker2Stm32Mrf24j40lhVerbose = this.Config<bool>("CLICKER2_STM32_MRF24J40LH_VERBOSE")
                    .Prompt("Verbose MRF24J40 lowerhalf")
                    .Default(false)
                    .Help("Enable verbose syslog for MRF24J40 lowerhalf");
            }

            if (Symbols.Ieee802154Xbee.Value)
            {
                Clicker2Stm32Mb1Xbee = this.Config<bool>("CLICKER2_STM32_MB1_XBEE")
                    .Prompt("mikroBUS1 XBee radio")
                    .Default(false)
                    .Help("Enable support for XBee radio on mikroBUS1");
                if (Symbols.Clicker2Stm32Mb1Xbee.Value)
                {
                    Symbols.Clicker2Stm32Mb1Spi.Value = true;
                }
            }

            if (Symbols.Ieee802154Xbee.Value)
            {
                Clicker2Stm32Mb2Xbee = this.Config<bool>("CLICKER2_STM32_MB2_XBEE")
                    .Prompt("mikroBUS2 XBee radio")
                    .Default(false)
                    .Help("Enable support for XBee on mikroBUS2");
                if (Symbols.Clicker2Stm32Mb2Xbee.Value)
                {
                    Symbols.Clicker2Stm32Mb2Spi.Value = true;
                }
            }

            if (Symbols.Ieee802154Xbee.Value && Symbols.DebugWirelessInfo.Value)
            {
                Clicker2Stm32XbeelhVerbose = this.Config<bool>("CLICKER2_STM32_XBEELH_VERBOSE")
                    .Prompt("Verbose XBee lowerhalf")
                    .Default(false)
                    .Help("Enable verbose syslog for XBee lowerhalf");
            }

            Clicker2Stm32Mb1Mmcsd = this.Config<bool>("CLICKER2_STM32_MB1_MMCSD")
                .Prompt("mikroBUS1 uSD Card Click board")
                .Default(false)
                .Help("Enable support for uSD click on mikroBUS1");
            if (Symbols.Clicker2Stm32Mb1Mmcsd.Value)
            {
                Symbols.Clicker2Stm32Mb1Spi.Value = true;
            }

            Clicker2Stm32Mb2Mmcsd = this.Config<bool>("CLICKER2_STM32_MB2_MMCSD")
                .Prompt("mikroBUS2 uSD Card Click board")
                .Default(false)
                .Help("Enable support for uSD click on mikroBUS2");
            if (Symbols.Clicker2Stm32Mb2Mmcsd.Value)
            {
                Symbols.Clicker2Stm32Mb2Spi.Value = true;
            }

            if (Symbols.FsAutomounter.Value)
            {
                if (Clicker2Stm32Mb1Mmcsd.Value)
                {
                    Clicker2Stm32Mb1MmcsdAutomount = this.Config<bool>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT")
                        .Prompt("MB1 MMCSD automounter")
                        .Default(false);

                    if (Clicker2Stm32Mb1MmcsdAutomount.Value)
                    {
                        Clicker2Stm32Mb1MmcsdAutomountFstype = this.Config<string>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT_FSTYPE")
                            .Prompt("MB1 MMCSD file system type")
                            .Default("vfat");

                        Clicker2Stm32Mb1MmcsdAutomountBlkdev = this.Config<string>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT_BLKDEV")
                            .Prompt("MB1 MMCSD block device")
                            .Default("/dev/mmcsd0");

                        Clicker2Stm32Mb1MmcsdAutomountMountpoint = this.Config<string>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT_MOUNTPOINT")
                            .Prompt("MB1 MMCSD mount point")
                            .Default("/mnt/sdcard0");

                        Clicker2Stm32Mb1MmcsdAutomountDdelay = this.Config<int>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT_DDELAY")
                            .Prompt("MB1 MMCSD debounce delay (milliseconds)")
                            .Default(1000);

                        Clicker2Stm32Mb1MmcsdAutomountUdelay = this.Config<int>("CLICKER2_STM32_MB1_MMCSD_AUTOMOUNT_UDELAY")
                            .Prompt("MB1 MMCSD unmount retry delay (milliseconds)")
                            .Default(2000);
                    }
                }

                if (Clicker2Stm32Mb2Mmcsd.Value)
                {
                    Clicker2Stm32Mb2MmcsdAutomount = this.Config<bool>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT")
                        .Prompt("MB2 MMCSD automounter")
                        .Default(false);

                    if (Clicker2Stm32Mb2MmcsdAutomount.Value)
                    {
                        Clicker2Stm32Mb2MmcsdAutomountFstype = this.Config<string>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT_FSTYPE")
                            .Prompt("MB2 MMCSD file system type")
                            .Default("vfat");

                        Clicker2Stm32Mb2MmcsdAutomountBlkdev = this.Config<string>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT_BLKDEV")
                            .Prompt("MB2 MMCSD block device")
                            .Default("/dev/mmcsd0");

                        Clicker2Stm32Mb2MmcsdAutomountMountpoint = this.Config<string>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT_MOUNTPOINT")
                            .Prompt("MB2 MMCSD mount point")
                            .Default("/mnt/sdcard0");

                        Clicker2Stm32Mb2MmcsdAutomountDdelay = this.Config<int>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT_DDELAY")
                            .Prompt("MB2 MMCSD debounce delay (milliseconds)")
                            .Default(1000);

                        Clicker2Stm32Mb2MmcsdAutomountUdelay = this.Config<int>("CLICKER2_STM32_MB2_MMCSD_AUTOMOUNT_UDELAY")
                            .Prompt("MB2 MMCSD unmount retry delay (milliseconds)")
                            .Default(2000);
                    }
                }
            }

            if (Symbols.SyslogFile.Value)
            {
                Clicker2Stm32SyslogFile = this.Config<bool>("CLICKER2_STM32_SYSLOG_FILE")
                    .Prompt("Enable file syslog")
                    .Default(false);
            }

            if (Clicker2Stm32SyslogFile.Value)
            {
                Clicker2Stm32SyslogFilePath = this.Config<string>("CLICKER2_STM32_SYSLOG_FILE_PATH")
                    .Prompt("Path to syslog file")
                    .Default("/mnt/sdcard0/nuttx.log");

                Clicker2Stm32SyslogFileDelay = this.Config<int>("CLICKER2_STM32_SYSLOG_FILE_DELAY")
                    .Prompt("Delay time(ms) for syslog file")
                    .Default(2500)
                    .Help("If the file used for syslog is on an SD card, the device may need time\nto finish mounting the file system. This option selects the amount of\ntime in milliseconds for the system to wait before attempting to setup\nthe syslog file");
            }

            if (Symbols.Rndis.Value)
            {
                Clicker2Stm32RndisMacaddr = this.Config<Hex>("CLICKER2_STM32_RNDIS_MACADDR")
                    .Prompt("RNDIS MAC address")
                    .Default(static () => RuleValue.From("0xfadedeadbeef"))
                    .Help("If the hardware has no built-in MAC address then the fixed,\nsoftware-assigned MAC address MAC address must provided\nwith this selection.");
            }
        }
    }
}
