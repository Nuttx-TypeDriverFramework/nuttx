using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Common;

internal sealed class CommonMenu : Menu
{
    public enum Esp32c3SpiflashFs { Smartfs, Nxffs, Spiffs, Littlefs, MtdConfig }
    public Config<bool> Esp32c3MergeBins { get; private set; } = null!;
    public Choice<Esp32c3SpiflashFs> SelectedEsp32c3SpiflashFs { get; private set; } = null!;
    public Config<string> Esp32c3SpiflashFsMountPt { get; private set; } = null!;
    public Config<int> Esp32c3LcdRstpin { get; private set; } = null!;
    public Config<int> Esp32c3LcdBlpin { get; private set; } = null!;

    internal CommonMenu()
    {
        Esp32c3MergeBins = this.Config<bool>("ESP32C3_MERGE_BINS")
            .Prompt("Merge raw binary files into a single file")
            .Default(false)
            .Help("Merge the raw binary files into a single file for flashing to the\ndevice.\nThis is only useful when the path to binary files (e.g. bootloader)\nis provided via the ESPTOOL_BINDIR variable.");

        if (Symbols.Esp32c3Mtd.Value)
        {
            SelectedEsp32c3SpiflashFs = this.Choice<Esp32c3SpiflashFs>("ESP32C3_SPIFLASH_FS", choice =>
            {
                choice.Prompt("Mount SPI Flash MTD on bring-up");
                choice.Default(Esp32c3SpiflashFs.Smartfs);
                choice.Optional();
                choice.Help("Mount the SPI Flash MTD with the selected File System format on board\nbring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");

                if (!Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32c3SpiflashFs.Smartfs, "ESP32C3_SPIFLASH_SMARTFS", "SmartFS");
                    if (choice.Is(Esp32c3SpiflashFs.Smartfs))
                    {
                        Symbols.FsSmartfs.Value = true;
                        Symbols.MtdSmart.Value = true;
                    }
                }

                if (Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SmartFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32c3SpiflashFs.Nxffs, "ESP32C3_SPIFLASH_NXFFS", "NXFFS");
                    if (choice.Is(Esp32c3SpiflashFs.Nxffs))
                    {
                        Symbols.FsNxffs.Value = true;
                    }
                }

                if (Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Comment("NXFFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32c3SpiflashFs.Spiffs, "ESP32C3_SPIFLASH_SPIFFS", "SPIFFS");
                    if (choice.Is(Esp32c3SpiflashFs.Spiffs))
                    {
                        Symbols.FsSpiffs.Value = true;
                    }
                }

                if (Symbols.Esp32c3SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SPIFFS not supported with Flash Encryption");
                }

                choice.Option(Esp32c3SpiflashFs.Littlefs, "ESP32C3_SPIFLASH_LITTLEFS", "LittleFS");
                if (choice.Is(Esp32c3SpiflashFs.Littlefs))
                {
                    Symbols.FsLittlefs.Value = true;
                }

                choice.Option(Esp32c3SpiflashFs.MtdConfig, "ESP32C3_SPIFLASH_MTD_CONFIG", "Non-volatile storage");
            });
        }

        if (SelectedEsp32c3SpiflashFs.Is(Esp32c3SpiflashFs.Smartfs) || SelectedEsp32c3SpiflashFs.Is(Esp32c3SpiflashFs.Nxffs) || SelectedEsp32c3SpiflashFs.Is(Esp32c3SpiflashFs.Spiffs) || SelectedEsp32c3SpiflashFs.Is(Esp32c3SpiflashFs.Littlefs))
        {
            Esp32c3SpiflashFsMountPt = this.Config<string>("ESP32C3_SPIFLASH_FS_MOUNT_PT")
                .Prompt("File-system Mount Point")
                .Default("/data");
        }

        if (Symbols.LcdSt7735.Value || Symbols.LcdSt7789.Value || Symbols.LcdGc9a01.Value)
        {
            Esp32c3LcdRstpin = this.Config<int>("ESP32C3_LCD_RSTPIN")
                .Prompt("LCD reset pin")
                .Default(9);

            Esp32c3LcdBlpin = this.Config<int>("ESP32C3_LCD_BLPIN")
                .Prompt("LCD backlight pin")
                .Default(18);
        }
    }
}
