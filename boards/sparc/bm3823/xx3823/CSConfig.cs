using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Sparc.Bm3823.Xx3823;

internal sealed class Xx3823Menu : Menu
{
    public Config<bool> Xx3823Flash { get; private set; } = null!;
    public Config<int> Xx3823FlashMinor { get; private set; } = null!;
    public Config<bool> Xx3823FlashPart { get; private set; } = null!;
    public Config<bool> Xx3823FlashConfigPart { get; private set; } = null!;
    public Config<int> Xx3823FlashConfigPartNumber { get; private set; } = null!;
    public Config<string> Xx3823FlashPartList { get; private set; } = null!;
    public Config<string> Xx3823FlashPartNames { get; private set; } = null!;

    internal Xx3823Menu()
    {
        if (Symbols.ArchBoardXx3823.Value)
        {
            Xx3823Flash = this.Config<bool>("XX3823_FLASH")
                .Prompt("MTD driver for AM29LV FLASH")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Xx3823Flash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdAm29lv.Raw = "y";
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (Xx3823Flash.Value)
            {
                Xx3823FlashMinor = this.Config<int>("XX3823_FLASH_MINOR")
                    .Prompt("Minor number for the FLASH /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the FLASH MTD /dev entry");
            }

            if (Xx3823Flash.Value)
            {
                Xx3823FlashPart = this.Config<bool>("XX3823_FLASH_PART")
                    .Prompt("Enable partition support on FLASH")
                    .Default(true)
                    .Help("Enables creation of partitions on the FLASH");
                if (Symbols.Xx3823FlashPart.Value)
                {
                    Symbols.MtdPartition.Value = true;
                }
            }

            if (Xx3823FlashPart.Value)
            {
                if (Symbols.PlatformConfigdata.Value)
                {
                    Xx3823FlashConfigPart = this.Config<bool>("XX3823_FLASH_CONFIG_PART")
                        .Prompt("Create application config data partition on FLASH")
                        .Default(false)
                        .Help("Enables creation of a /dev/config partition on the FLASH");
                }
            }

            if (Xx3823FlashConfigPart.Value)
            {
                Xx3823FlashConfigPartNumber = this.Config<int>("XX3823_FLASH_CONFIG_PART_NUMBER")
                    .Prompt("Index number of config partition (in list below)")
                    .Default(0)
                    .Help("Specifies the index number of the config data partition\nfrom the partition list.");
            }

            if (Xx3823FlashPart.Value)
            {
                Xx3823FlashPartList = this.Config<string>("XX3823_FLASH_PART_LIST")
                    .Prompt("Flash partition size list")
                    .Default("1024,1024,1024,1024")
                    .Help("Comma separated list of partition sizes in KB.");
            }

            if (Xx3823FlashPart.Value)
            {
                if (Symbols.MtdPartitionNames.Value)
                {
                    Xx3823FlashPartNames = this.Config<string>("XX3823_FLASH_PART_NAMES")
                        .Prompt("Flash partition name list")
                        .Default("first,second,third,forth")
                        .Help("Comma separated list of partition names.");
                }
            }
        }
    }
}
