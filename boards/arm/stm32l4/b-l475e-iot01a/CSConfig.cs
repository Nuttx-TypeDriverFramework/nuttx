using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32l4.BL475eIot01a;

internal sealed class BL475eIot01aMenu : Menu
{
    public Config<bool> BL475eIot01aMtdFlash { get; private set; } = null!;
    public Config<int> BL475eIot01aMtdFlashMinor { get; private set; } = null!;
    public Config<bool> BL475eIot01aMtdPart { get; private set; } = null!;
    public Config<string> BL475eIot01aMtdPartList { get; private set; } = null!;

    internal BL475eIot01aMenu()
    {
        if (Symbols.ArchBoardBL475eIot01a.Value)
        {
            BL475eIot01aMtdFlash = this.Config<bool>("B_L475E_IOT01A_MTD_FLASH")
                .Prompt("MTD driver for external 64Mbits flash memory")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard external flash\nusing QuadSPI interface.");
            if (Symbols.BL475eIot01aMtdFlash.Value)
            {
                Symbols.Stm32Dma1.Value = true;
                Symbols.Stm32Qspi.Value = true;
                Symbols.Mtd.Value = true;
                Symbols.MtdMx25rxx.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.MtdSmartMinimizeRam.Value = true;
                Symbols.FsSmartfs.Value = true;
            }

            if (BL475eIot01aMtdFlash.Value)
            {
                BL475eIot01aMtdFlashMinor = this.Config<int>("B_L475E_IOT01A_MTD_FLASH_MINOR")
                    .Prompt("Minor number for the flash memory /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the flash memory /dev/smart entry");

                BL475eIot01aMtdPart = this.Config<bool>("B_L475E_IOT01A_MTD_PART")
                    .Prompt("Enable partition support")
                    .Default(false)
                    .Help("Enables creation of partitions on the external flash memory.");
                if (Symbols.BL475eIot01aMtdPart.Value)
                {
                    Symbols.MtdPartition.Value = true;
                }

                if (BL475eIot01aMtdPart.Value)
                {
                    BL475eIot01aMtdPartList = this.Config<string>("B_L475E_IOT01A_MTD_PART_LIST")
                        .Prompt("Flash partition size list")
                        .Default("512,8192,8192,16384")
                        .Help("Comma separated list of partition sizes in KB.");
                }
            }
        }
    }
}
