using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.Common;

internal sealed class CommonMenu : Menu
{
    public enum Esp32SpiflashFs { Smartfs, Nxffs, Spiffs, Littlefs }
    public Config<bool> Esp32MergeBins { get; private set; } = null!;
    public Config<bool> Esp32QemuImage { get; private set; } = null!;
    public Config<bool> Esp32SpiflashAutoBringup { get; private set; } = null!;
    public Choice<Esp32SpiflashFs> SelectedEsp32SpiflashFs { get; private set; } = null!;
    public Config<bool> Esp32LcdOverclock { get; private set; } = null!;

    internal CommonMenu()
    {
        Esp32MergeBins = this.Config<bool>("ESP32_MERGE_BINS")
            .Prompt("Merge raw binary files into a single file")
            .Default(false)
            .Help("Merge the raw binary files into a single file for flashing to the\ndevice.\nThis is only useful when the path to binary files (e.g. bootloader)\nis provided via the ESPTOOL_BINDIR variable.");

        Esp32QemuImage = this.Config<bool>("ESP32_QEMU_IMAGE")
            .Prompt("ESP32 binary image for QEMU")
            .Default(false)
            .Help("Create a binary flash image used for QEMU.");
        if (Symbols.Esp32QemuImage.Value)
        {
            Symbols.Esp32MergeBins.Value = true;
        }

        if (Symbols.Esp32Spiflash.Value)
        {
            Esp32SpiflashAutoBringup = this.Config<bool>("ESP32_SPIFLASH_AUTO_BRINGUP")
                .Prompt("Automatic mount of SPI Flash MTD")
                .Default(true)
                .Help("Auto bring-up the SPI Flash MTD on board bring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");
        }

        if (Esp32SpiflashAutoBringup.Value)
        {
            SelectedEsp32SpiflashFs = this.Choice<Esp32SpiflashFs>("ESP32_SPIFLASH_FS", choice =>
            {
                choice.Prompt("File system to mount on SPI Flash MTD");
                choice.Default(Esp32SpiflashFs.Smartfs);
                choice.Help("Mount the SPI Flash MTD with the selected File System format on board\nbring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");

                if (!Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32SpiflashFs.Smartfs, "ESP32_SPIFLASH_SMARTFS", "SmartFS");
                    if (choice.Is(Esp32SpiflashFs.Smartfs))
                    {
                        Symbols.FsSmartfs.Value = true;
                        Symbols.MtdSmart.Value = true;
                    }
                }

                if (Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SmartFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32SpiflashFs.Nxffs, "ESP32_SPIFLASH_NXFFS", "NXFFS");
                    if (choice.Is(Esp32SpiflashFs.Nxffs))
                    {
                        Symbols.FsNxffs.Value = true;
                    }
                }

                if (Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Comment("NXFFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32SpiflashFs.Spiffs, "ESP32_SPIFLASH_SPIFFS", "SPIFFS");
                    if (choice.Is(Esp32SpiflashFs.Spiffs))
                    {
                        Symbols.FsSpiffs.Value = true;
                    }
                }

                if (Symbols.Esp32SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SPIFFS not supported with Flash Encryption");
                }

                choice.Option(Esp32SpiflashFs.Littlefs, "ESP32_SPIFLASH_LITTLEFS", "LittleFS");
                if (choice.Is(Esp32SpiflashFs.Littlefs))
                {
                    Symbols.FsLittlefs.Value = true;
                }
            });
        }

        if (Symbols.LcdIli9341.Value)
        {
            Esp32LcdOverclock = this.Config<bool>("ESP32_LCD_OVERCLOCK")
                .Prompt("Run LCD at higher clock speed than allowed")
                .Default(false)
                .Help("The ILI9341 and ST7789 specify that the maximum clock speed for the\nSPI interface is 10MHz. However, in practice the driver chips work\nfine with a higher clock rate, and using that gives a better\nframerate. Select this to try using the out-of-spec clock rate.");
        }
    }
}
