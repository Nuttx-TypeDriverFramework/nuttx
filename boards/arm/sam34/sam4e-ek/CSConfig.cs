using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4eEk;

internal sealed class Sam4eEkMenu : Menu
{
    public enum CpuFrequency { Value96mhz, Value120mhz }
    public enum At25SerialFlashConfiguration { Ftl, Nxffs }
    public enum UsbMscBlockDevice { At25Blockdevice, HsmciBlockdevice }
    public enum LcdType { Ili9325, Ili9341 }
    public enum LcdColorConfiguration { Rgb565, Rgb24, Rgb32 }
    public Choice<CpuFrequency> Frequency { get; private set; } = null!;
    public Config<bool> Sam4eekAt25Blockmount { get; private set; } = null!;
    public Choice<At25SerialFlashConfiguration> SelectedAt25SerialFlashConfiguration { get; private set; } = null!;
    public Choice<UsbMscBlockDevice> SelectedUsbMscBlockDevice { get; private set; } = null!;
    public Choice<LcdType> SelectedLcdType { get; private set; } = null!;
    public Choice<LcdColorConfiguration> SelectedLcdColorConfiguration { get; private set; } = null!;
    public Config<Hex> Sam4eekLcdBgcolor { get; private set; } = null!;

    internal Sam4eEkMenu()
    {
        if (Symbols.ArchBoardSam4eek.Value)
        {
            Frequency = this.Choice<CpuFrequency>(choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(CpuFrequency.Value96mhz);

                choice.Option(CpuFrequency.Value96mhz, "SAM4EEK_96MHZ", "96 MHz");

                choice.Option(CpuFrequency.Value120mhz, "SAM4EEK_120MHZ", "120 MHz");
            });

            if (Symbols.Sam34Spi0.Value && Symbols.MtdAt25.Value)
            {
                Sam4eekAt25Blockmount = this.Config<bool>("SAM4EEK_AT25_BLOCKMOUNT")
                    .Prompt("AT25 serial FLASH auto-mount")
                    .Default(false)
                    .Help("Automatically initialize the AT25 SPI FLASH driver when NSH starts.");
            }

            if (Sam4eekAt25Blockmount.Value)
            {
                SelectedAt25SerialFlashConfiguration = this.Choice<At25SerialFlashConfiguration>(choice =>
                {
                    choice.Prompt("AT25 serial FLASH configuration");
                    choice.Default(At25SerialFlashConfiguration.Ftl);

                    choice.Option(At25SerialFlashConfiguration.Ftl, "SAM4EEK_AT25_FTL", "Create AT25 Serial FLASH block driver")
                        .Help("Create the MTD driver for the AT25 and \"wrap\" the AT25 as a standard\nblock driver that could then, for example, be mounted using FAT or\nany other file system.  Any file system may be used, but there will\nbe no wear-leveling.");

                    if (Symbols.FsNxffs.Value)
                    {
                        choice.Option(At25SerialFlashConfiguration.Nxffs, "SAM4EEK_AT25_NXFFS", "Create AT25 serial FLASH NXFFS file system")
                            .Help("Create the MTD driver for the AT25 and mount the AT25 device as\na wear-leveling, NuttX FLASH file system (NXFFS).  The downside of\nNXFFS is that it can be very slow.");
                    }
                });
            }

            if (Symbols.SystemUsbmsc.Raw & (RuleValue)(SelectedAt25SerialFlashConfiguration.Is(At25SerialFlashConfiguration.Ftl) || Symbols.Sam34Hsmci.Value))
            {
                SelectedUsbMscBlockDevice = this.Choice<UsbMscBlockDevice>(choice =>
                {
                    choice.Prompt("USB MSC block device");
                    choice.Default(UsbMscBlockDevice.At25Blockdevice, when: () => SelectedAt25SerialFlashConfiguration.Is(At25SerialFlashConfiguration.Ftl));
                    choice.Default(UsbMscBlockDevice.HsmciBlockdevice, when: () => !SelectedAt25SerialFlashConfiguration.Is(At25SerialFlashConfiguration.Ftl));

                    choice.Option(UsbMscBlockDevice.At25Blockdevice, "SAM4EEK_AT25_BLOCKDEVICE", "AT25 Serial FLASH");

                    if (Symbols.Sam34Hsmci.Value)
                    {
                        choice.Option(UsbMscBlockDevice.HsmciBlockdevice, "SAM4EEK_HSMCI_BLOCKDEVICE", "SD card");
                    }
                });
            }

            if (Symbols.Lcd.Value)
            {
                SelectedLcdType = this.Choice<LcdType>(choice =>
                {
                    choice.Prompt("LCD Type");
                    choice.Default(LcdType.Ili9341);

                    choice.Option(LcdType.Ili9325, "SAM4EEK_LCD_ILI9325", "ILI9325 LCD controller");

                    choice.Option(LcdType.Ili9341, "SAM4EEK_LCD_ILI9341", "ILI9341 LCD controller");
                });

                SelectedLcdColorConfiguration = this.Choice<LcdColorConfiguration>(choice =>
                {
                    choice.Prompt("LCD Color Configuration");
                    choice.Default(LcdColorConfiguration.Rgb565);

                    choice.Option(LcdColorConfiguration.Rgb565, "SAM4EEK_LCD_RGB565", "RGB565");

                    choice.Option(LcdColorConfiguration.Rgb24, "SAM4EEK_LCD_RGB24", "RGB24 / RGB888");

                    choice.Option(LcdColorConfiguration.Rgb32, "SAM4EEK_LCD_RGB32", "RGB32");
                });

                Sam4eekLcdBgcolor = this.Config<Hex>("SAM4EEK_LCD_BGCOLOR")
                    .Prompt("Initial background color")
                    .Default(static () => RuleValue.From("0x00"));
            }
        }
    }
}
