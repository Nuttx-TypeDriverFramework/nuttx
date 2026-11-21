using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.Bm3803.Xx3803;

internal sealed class Xx3803Menu : Menu
{
    public Config<bool> Xx3803Wdg { get; private set; } = null!;
    public Config<int> Xx3803WdgTimeout { get; private set; } = null!;
    public Config<bool> Xx3803WdgThread { get; private set; } = null!;
    public Config<string> Xx3803WdgThreadName { get; private set; } = null!;
    public Config<int> Xx3803WdgThreadInterval { get; private set; } = null!;
    public Config<int> Xx3803WdgThreadPriority { get; private set; } = null!;
    public Config<int> Xx3803WdgThreadStacksize { get; private set; } = null!;
    public Config<bool> Xx3803Flash { get; private set; } = null!;
    public Config<bool> Xx3803FlashPara { get; private set; } = null!;
    public Config<int> Xx3803FlashMinor { get; private set; } = null!;
    public Config<bool> Xx3803FlashPart { get; private set; } = null!;
    public Config<bool> Xx3803FlashConfigPart { get; private set; } = null!;
    public Config<int> Xx3803FlashConfigPartNumber { get; private set; } = null!;
    public Config<string> Xx3803FlashPartList { get; private set; } = null!;
    public Config<string> Xx3803FlashPartNames { get; private set; } = null!;

    internal Xx3803Menu()
    {
        if (Symbols.ArchBoardXx3803.Value)
        {
            if (Symbols.Bm3803Wdg.Value)
            {
                if (Symbols.Watchdog.Value)
                {
                    Xx3803Wdg = this.Config<bool>("XX3803_WDG")
                        .Prompt("xx3803 wdg kicker support");
                }
            }

            if (Xx3803Wdg.Value)
            {
                Xx3803WdgTimeout = this.Config<int>("XX3803_WDG_TIMEOUT")
                    .Prompt("xx3803 wdg Timeout (ms)")
                    .Default(1000)
                    .Help("Watchdog timeout value in milliseconds.");
            }

            if (Xx3803Wdg.Value)
            {
                Xx3803WdgThread = this.Config<bool>("XX3803_WDG_THREAD")
                    .Prompt("Watchdog Daemon Thread");

                if (Xx3803WdgThread.Value)
                {
                    Xx3803WdgThreadName = this.Config<string>("XX3803_WDG_THREAD_NAME")
                        .Prompt("Watchdog Thread Name")
                        .Default("wdog");

                    Xx3803WdgThreadInterval = this.Config<int>("XX3803_WDG_THREAD_INTERVAL")
                        .Prompt("Watchdog Thread Interval (ms)")
                        .Default(500);

                    Xx3803WdgThreadPriority = this.Config<int>("XX3803_WDG_THREAD_PRIORITY")
                        .Prompt("Watchdog Thread Priority")
                        .Default(200);

                    Xx3803WdgThreadStacksize = this.Config<int>("XX3803_WDG_THREAD_STACKSIZE")
                        .Prompt("Watchdog Thread Stacksize")
                        .Default(2048);
                }
            }

            Xx3803Flash = this.Config<bool>("XX3803_FLASH")
                .Prompt("MTD driver for AM29LV FLASH")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Xx3803Flash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdAm29lv.Raw = "y";
            }

            if (Xx3803Flash.Value)
            {
                Xx3803FlashPara = this.Config<bool>("XX3803_FLASH_PARA")
                    .Prompt("Create application para data on partition or sector of FLASH")
                    .Default(false)
                    .Help("Enables creation of a /dev/para on the FLASH");
            }

            if (Xx3803Flash.Value)
            {
                if (Symbols.FsSmartfs.Value)
                {
                    Xx3803FlashMinor = this.Config<int>("XX3803_FLASH_MINOR")
                        .Prompt("Minor number for the FLASH /dev/smart entry")
                        .Default(0)
                        .Help("Sets the minor number for the FLASH MTD /dev entry");
                }
            }

            if (Xx3803Flash.Value)
            {
                Xx3803FlashPart = this.Config<bool>("XX3803_FLASH_PART")
                    .Prompt("Enable partition support on FLASH")
                    .Default(true)
                    .Help("Enables creation of partitions on the FLASH");
                if (Symbols.Xx3803FlashPart.Value)
                {
                    Symbols.MtdPartition.Value = true;
                }
            }

            if (Xx3803FlashPart.Value)
            {
                if (Symbols.PlatformConfigdata.Value)
                {
                    Xx3803FlashConfigPart = this.Config<bool>("XX3803_FLASH_CONFIG_PART")
                        .Prompt("Create application config data partition on FLASH")
                        .Default(false)
                        .Help("Enables creation of a /dev/config partition on the FLASH");
                }
            }

            if (Xx3803FlashConfigPart.Value)
            {
                Xx3803FlashConfigPartNumber = this.Config<int>("XX3803_FLASH_CONFIG_PART_NUMBER")
                    .Prompt("Index number of config partition (in list below)")
                    .Default(0)
                    .Help("Specifies the index number of the config data partition\nfrom the partition list.");
            }

            if (Xx3803FlashPart.Value)
            {
                Xx3803FlashPartList = this.Config<string>("XX3803_FLASH_PART_LIST")
                    .Prompt("Flash partition size list")
                    .Default("1024,1024,1024,1024")
                    .Help("Comma separated list of partition sizes in KB.");
            }

            if (Xx3803FlashPart.Value)
            {
                if (Symbols.MtdPartitionNames.Value)
                {
                    Xx3803FlashPartNames = this.Config<string>("XX3803_FLASH_PART_NAMES")
                        .Prompt("Flash partition name list")
                        .Default("first,second,third,forth")
                        .Help("Comma separated list of partition names.");
                }
            }
        }
    }
}
