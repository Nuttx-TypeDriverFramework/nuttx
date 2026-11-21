using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s2.Common;

internal sealed class CommonMenu : Menu
{
    public enum Esp32s2SpiflashFs { Smartfs, Nxffs, Spiffs, Littlefs }
    public Config<bool> Esp32s2MergeBins { get; private set; } = null!;
    public Config<bool> Esp32s2SpiflashAutoBringup { get; private set; } = null!;
    public Choice<Esp32s2SpiflashFs> SelectedEsp32s2SpiflashFs { get; private set; } = null!;
    public Config<bool> Esp32s2LcdOverclock { get; private set; } = null!;
    public Config<bool> EspressifUlpUseTestBin { get; private set; } = null!;

    internal CommonMenu()
    {
        Esp32s2MergeBins = this.Config<bool>("ESP32S2_MERGE_BINS")
            .Prompt("Merge raw binary files into a single file")
            .Default(false)
            .Help("Merge the raw binary files into a single file for flashing to the\ndevice.\nThis is only useful when the path to binary files (e.g. bootloader)\nis provided via the ESPTOOL_BINDIR variable.");

        if (Symbols.EspressifSpiflash.Value)
        {
            Esp32s2SpiflashAutoBringup = this.Config<bool>("ESP32S2_SPIFLASH_AUTO_BRINGUP")
                .Prompt("Automatic mount of SPI Flash MTD")
                .Default(true)
                .Help("Auto bring-up the SPI Flash MTD on board bring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");
        }

        if (Esp32s2SpiflashAutoBringup.Value)
        {
            SelectedEsp32s2SpiflashFs = this.Choice<Esp32s2SpiflashFs>("ESP32S2_SPIFLASH_FS", choice =>
            {
                choice.Prompt("File system to mount on SPI Flash MTD");
                choice.Default(Esp32s2SpiflashFs.Smartfs);
                choice.Help("Mount the SPI Flash MTD with the selected File System format on board\nbring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");

                if (!Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32s2SpiflashFs.Smartfs, "ESP32S2_SPIFLASH_SMARTFS", "SmartFS");
                    if (choice.Is(Esp32s2SpiflashFs.Smartfs))
                    {
                        Symbols.FsSmartfs.Value = true;
                        Symbols.MtdSmart.Value = true;
                    }
                }

                if (Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SmartFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32s2SpiflashFs.Nxffs, "ESP32S2_SPIFLASH_NXFFS", "NXFFS");
                    if (choice.Is(Esp32s2SpiflashFs.Nxffs))
                    {
                        Symbols.FsNxffs.Value = true;
                    }
                }

                if (Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Comment("NXFFS not supported with Flash Encryption");
                }

                if (!Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Option(Esp32s2SpiflashFs.Spiffs, "ESP32S2_SPIFLASH_SPIFFS", "SPIFFS");
                    if (choice.Is(Esp32s2SpiflashFs.Spiffs))
                    {
                        Symbols.FsSpiffs.Value = true;
                    }
                }

                if (Symbols.Esp32s2SecureFlashEncEnabled.Value)
                {
                    choice.Comment("SPIFFS not supported with Flash Encryption");
                }

                choice.Option(Esp32s2SpiflashFs.Littlefs, "ESP32S2_SPIFLASH_LITTLEFS", "LittleFS");
                if (choice.Is(Esp32s2SpiflashFs.Littlefs))
                {
                    Symbols.FsLittlefs.Value = true;
                }
            });
        }

        if (Symbols.LcdIli9341.Value)
        {
            Esp32s2LcdOverclock = this.Config<bool>("ESP32S2_LCD_OVERCLOCK")
                .Prompt("Run LCD at higher clock speed than allowed")
                .Default(false)
                .Help("The ILI9341 and ST7789 specify that the maximum clock speed for the\nSPI interface is 10MHz. However, in practice the driver chips work\nfine with a higher clock rate, and using that gives a better\nframerate. Select this to try using the out-of-spec clock rate.");
        }

        if (Symbols.EspressifUseUlpRiscvCore.Value)
        {
            EspressifUlpUseTestBin = this.Config<bool>("ESPRESSIF_ULP_USE_TEST_BIN")
                .Prompt("Run example prebuilt binary for ULP core")
                .Default(false)
                .Help("Run example prebuilt binary for ULP core which is resides in\n`Documentation/platforms/xtensa/esp32s3/boards/esp32s3-devkit/ulp_riscv_blink.bin`");
        }
    }
}
