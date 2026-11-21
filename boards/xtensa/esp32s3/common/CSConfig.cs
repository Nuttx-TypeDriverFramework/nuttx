using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32s3.Common;

internal sealed class CommonMenu : Menu
{
    public enum Esp32s3SpiflashFs { Smartfs, Nxffs, Spiffs, Littlefs }
    public Config<bool> Esp32s3MergeBins { get; private set; } = null!;
    public Config<bool> Esp32s3QemuImage { get; private set; } = null!;
    public Config<bool> Esp32s3SpeedUpIsr { get; private set; } = null!;
    public Config<Hex> Esp32s3StorageMtdOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3StorageMtdSize { get; private set; } = null!;
    public Config<bool> Esp32s3SpiflashAutoBringup { get; private set; } = null!;
    public Choice<Esp32s3SpiflashFs> SelectedEsp32s3SpiflashFs { get; private set; } = null!;
    public Config<bool> Esp32s3BoardI2c { get; private set; } = null!;
    public Config<bool> EspressifUlpUseTestBin { get; private set; } = null!;

    internal CommonMenu()
    {
        Esp32s3MergeBins = this.Config<bool>("ESP32S3_MERGE_BINS")
            .Prompt("Merge raw binary files into a single file")
            .Default(false)
            .Help("Merge the raw binary files into a single file for flashing to the\ndevice.\nThis is only useful when the path to binary files (e.g. bootloader)\nis provided via the ESPTOOL_BINDIR variable.");

        Esp32s3QemuImage = this.Config<bool>("ESP32S3_QEMU_IMAGE")
            .Prompt("ESP32S3 binary image for QEMU")
            .Default(false)
            .Help("Create a binary flash image used for QEMU.");
        if (Symbols.Esp32s3QemuImage.Value)
        {
            Symbols.Esp32s3MergeBins.Value = true;
        }

        Esp32s3SpeedUpIsr = this.Config<bool>("ESP32S3_SPEED_UP_ISR")
            .Prompt("Speed up ISR")
            .Default(false)
            .Help("Move ESP32-S3's interrupt, OS timer tick, and scheduler functions\nfrom Flash to IRAM. This can speed up interrupt service processing\nand also reduce reading data from Flash.\n\nIf you run applications that need continue reading data from PSRAM,\nsuch as LCD display, please select this option.");

        if (Symbols.Esp32s3Mtd.Value)
        {
            Esp32s3StorageMtdOffset = this.Config<Hex>("ESP32S3_STORAGE_MTD_OFFSET")
                .Prompt("Storage MTD base address in SPI Flash")
                .Default(static () => RuleValue.From("0x180000"), when: static () => !Symbols.Esp32s3HaveOtaPartition.Value)
                .Default(static () => RuleValue.From("0x260000"), when: static () => Symbols.Esp32s3HaveOtaPartition.Value)
                .Help("MTD base address in SPI Flash.");
        }

        if (Symbols.Esp32s3Mtd.Value)
        {
            Esp32s3StorageMtdSize = this.Config<Hex>("ESP32S3_STORAGE_MTD_SIZE")
                .Prompt("Storage MTD size in SPI Flash")
                .Default(static () => RuleValue.From("0x100000"))
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0x400000"), when: static () => Symbols.Esp32s3Flash4M.Value)
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0x800000"), when: static () => Symbols.Esp32s3Flash8M.Value)
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0x1000000"), when: static () => Symbols.Esp32s3Flash16M.Value)
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0x2000000"), when: static () => Symbols.Esp32s3Flash32M.Value)
                .Help("MTD size in SPI Flash.");
        }

        if (Symbols.Esp32s3Mtd.Value)
        {
            Esp32s3SpiflashAutoBringup = this.Config<bool>("ESP32S3_SPIFLASH_AUTO_BRINGUP")
                .Prompt("Automatic mount of SPI Flash MTD")
                .Default(true)
                .Help("Auto bring-up the SPI Flash MTD on board bring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");
        }

        if (Esp32s3SpiflashAutoBringup.Value)
        {
            SelectedEsp32s3SpiflashFs = this.Choice<Esp32s3SpiflashFs>("ESP32S3_SPIFLASH_FS", choice =>
            {
                choice.Prompt("File system to mount on SPI Flash MTD");
                choice.Default(Esp32s3SpiflashFs.Smartfs);
                choice.Help("Mount the SPI Flash MTD with the selected File System format on board\nbring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");

                choice.Option(Esp32s3SpiflashFs.Smartfs, "ESP32S3_SPIFLASH_SMARTFS", "SmartFS");
                if (choice.Is(Esp32s3SpiflashFs.Smartfs))
                {
                    Symbols.FsSmartfs.Value = true;
                    Symbols.MtdSmart.Value = true;
                }

                choice.Option(Esp32s3SpiflashFs.Nxffs, "ESP32S3_SPIFLASH_NXFFS", "NXFFS");
                if (choice.Is(Esp32s3SpiflashFs.Nxffs))
                {
                    Symbols.FsNxffs.Value = true;
                }

                choice.Option(Esp32s3SpiflashFs.Spiffs, "ESP32S3_SPIFLASH_SPIFFS", "SPIFFS");
                if (choice.Is(Esp32s3SpiflashFs.Spiffs))
                {
                    Symbols.FsSpiffs.Value = true;
                }

                choice.Option(Esp32s3SpiflashFs.Littlefs, "ESP32S3_SPIFLASH_LITTLEFS", "LittleFS");
                if (choice.Is(Esp32s3SpiflashFs.Littlefs))
                {
                    Symbols.FsLittlefs.Value = true;
                }
            });
        }

        Esp32s3BoardI2c = this.Config<bool>("ESP32S3_BOARD_I2C")
            .Default(true, when: static () => Symbols.Esp32s3I2c0.Value || Symbols.Esp32s3I2c1.Value);

        if (Symbols.EspressifUseUlpRiscvCore.Value)
        {
            EspressifUlpUseTestBin = this.Config<bool>("ESPRESSIF_ULP_USE_TEST_BIN")
                .Prompt("Run example prebuilt binary for ULP core")
                .Default(false)
                .Help("Run example prebuilt binary for ULP core which is resides in\n`Documentation/platforms/xtensa/esp32s3/boards/esp32s3-devkit/ulp_riscv_blink.bin`");
        }
    }
}
