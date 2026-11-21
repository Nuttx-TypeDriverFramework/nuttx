using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f103Minimum;

internal sealed class Stm32f103MinimumMenu : Menu
{
    public enum BoardType { Bluepill, Blackpill }
    public enum At24SerialEppromConfiguration { Ftl, Nxffs }
    public Choice<BoardType> SelectedBoardType { get; private set; } = null!;
    public Config<bool> Stm32f103minimumAt24Blockmount { get; private set; } = null!;
    public Choice<At24SerialEppromConfiguration> SelectedAt24SerialEppromConfiguration { get; private set; } = null!;
    public Config<bool> Stm32f103minimumFlash { get; private set; } = null!;
    public Config<int> Stm32f103minimumFlashMinor { get; private set; } = null!;
    public Config<bool> Stm32f103minimumFlashPart { get; private set; } = null!;
    public Config<bool> Stm32f103minimumFlashConfigPart { get; private set; } = null!;
    public Config<int> Stm32f103minimumFlashConfigPartNumber { get; private set; } = null!;
    public Config<string> Stm32f103minimumFlashPartList { get; private set; } = null!;
    public Config<string> Stm32f103minimumFlashPartNames { get; private set; } = null!;
    public Config<int> Stm32f103minimumQetimer { get; private set; } = null!;

    internal Stm32f103MinimumMenu()
    {
        if (Symbols.ArchBoardStm32f103Minimum.Value)
        {
            SelectedBoardType = this.Choice<BoardType>(choice =>
            {
                choice.Prompt("Board type");
                choice.Default(BoardType.Bluepill);

                choice.Option(BoardType.Bluepill, "STM32F103MINIMUM_BLUEPILL", "Blue Pill/Red Pill/RoboDyn Black Pill");

                choice.Option(BoardType.Blackpill, "STM32F103MINIMUM_BLACKPILL", "Black Pill");
            });

            if (Symbols.BoardLateInitialize.Value && Symbols.Stm32I2c1.Value && Symbols.MtdAt24xx.Value)
            {
                Stm32f103minimumAt24Blockmount = this.Config<bool>("STM32F103MINIMUM_AT24_BLOCKMOUNT")
                    .Prompt("AT24 Serial EEPROM auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT24 I2C EEPROM driver when NSH starts.");
            }

            if (Stm32f103minimumAt24Blockmount.Value)
            {
                SelectedAt24SerialEppromConfiguration = this.Choice<At24SerialEppromConfiguration>(choice =>
                {
                    choice.Prompt("AT24 serial EPPROM configuration");
                    choice.Default(At24SerialEppromConfiguration.Ftl);

                    choice.Option(At24SerialEppromConfiguration.Ftl, "STM32F103MINIMUM_AT24_FTL", "Create AT24 block driver")
                        .Help("Create the MTD driver for the AT24 and \"wrap\" the AT24 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At24SerialEppromConfiguration.Nxffs, "STM32F103MINIMUM_AT24_NXFFS", "Create AT24 NXFFS file system")
                            .Help("Create the MTD driver for the AT24 and mount the AT24 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            Stm32f103minimumFlash = this.Config<bool>("STM32F103MINIMUM_FLASH")
                .Prompt("MTD driver for external 4Mbyte W25Q32FV FLASH on SPI1")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.Stm32f103minimumFlash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdW25.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.Stm32Spi1.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (Stm32f103minimumFlash.Value)
            {
                Stm32f103minimumFlashMinor = this.Config<int>("STM32F103MINIMUM_FLASH_MINOR")
                    .Prompt("Minor number for the FLASH /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the FLASH MTD /dev entry");
            }

            if (Stm32f103minimumFlash.Value)
            {
                Stm32f103minimumFlashPart = this.Config<bool>("STM32F103MINIMUM_FLASH_PART")
                    .Prompt("Enable partition support on FLASH")
                    .Default(true)
                    .Help("Enables creation of partitions on the FLASH");
                if (Symbols.Stm32f103minimumFlashPart.Value)
                {
                    Symbols.MtdPartition.Value = true;
                }
            }

            if (Stm32f103minimumFlashPart.Value)
            {
                if (Symbols.PlatformConfigdata.Value)
                {
                    Stm32f103minimumFlashConfigPart = this.Config<bool>("STM32F103MINIMUM_FLASH_CONFIG_PART")
                        .Prompt("Create application config data partition on FLASH")
                        .Default(false)
                        .Help("Enables creation of a /dev/config partition on the FLASH");
                }
            }

            if (Stm32f103minimumFlashConfigPart.Value)
            {
                Stm32f103minimumFlashConfigPartNumber = this.Config<int>("STM32F103MINIMUM_FLASH_CONFIG_PART_NUMBER")
                    .Prompt("Index number of config partition (in list below)")
                    .Default(0)
                    .Help("Specifies the index number of the config data partition\nfrom the partition list.");
            }

            if (Stm32f103minimumFlashPart.Value)
            {
                Stm32f103minimumFlashPartList = this.Config<string>("STM32F103MINIMUM_FLASH_PART_LIST")
                    .Prompt("Flash partition size list")
                    .Default("1024,1024,1024,1024")
                    .Help("Comma separated list of partition sizes in KB.");
            }

            if (Stm32f103minimumFlashPart.Value)
            {
                if (Symbols.MtdPartitionNames.Value)
                {
                    Stm32f103minimumFlashPartNames = this.Config<string>("STM32F103MINIMUM_FLASH_PART_NAMES")
                        .Prompt("Flash partition name list")
                        .Default("first,second,third,forth")
                        .Help("Comma separated list of partition names.");
                }
            }

            if (Symbols.SensorsQencoder.Value)
            {
                Stm32f103minimumQetimer = this.Config<int>("STM32F103MINIMUM_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(4);
            }
        }
    }
}
