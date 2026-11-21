using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32p4.Common;

internal sealed class CommonMenu : Menu
{
    public enum EspressifSpiflashFs { Smartfs, Nxffs, Spiffs, Littlefs, MtdConfig }
    public Config<bool> EspressifMergeBins { get; private set; } = null!;
    public Config<bool> EspressifSpiflashAutoBringup { get; private set; } = null!;
    public Choice<EspressifSpiflashFs> SelectedEspressifSpiflashFs { get; private set; } = null!;
    public Config<string> EspressifSpiflashFsMountPt { get; private set; } = null!;
    public Config<bool> EspressifUlpUseTestBin { get; private set; } = null!;

    internal CommonMenu()
    {
        EspressifMergeBins = this.Config<bool>("ESPRESSIF_MERGE_BINS")
            .Prompt("Merge raw binary files into a single file")
            .Default(false)
            .Help("Merge the raw binary files into a single file for flashing to the\ndevice.\nThis is only useful when the path to binary files (e.g. bootloader)\nis provided via the ESPTOOL_BINDIR variable.");

        if (Symbols.EspressifMtd.Value)
        {
            EspressifSpiflashAutoBringup = this.Config<bool>("ESPRESSIF_SPIFLASH_AUTO_BRINGUP")
                .Prompt("Automatic mount of SPI Flash MTD")
                .Default(true)
                .Help("Auto bring-up the SPI Flash MTD on board bring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");
        }

        if (EspressifSpiflashAutoBringup.Value)
        {
            SelectedEspressifSpiflashFs = this.Choice<EspressifSpiflashFs>("ESPRESSIF_SPIFLASH_FS", choice =>
            {
                choice.Prompt("File system to mount on SPI Flash MTD");
                choice.Default(EspressifSpiflashFs.Smartfs);
                choice.Optional();
                choice.Help("Mount the SPI Flash MTD with the selected File System format on board\nbring-up.\nIf not selected, the MTD will be registered as a device node on /dev.");

                choice.Option(EspressifSpiflashFs.Smartfs, "ESPRESSIF_SPIFLASH_SMARTFS", "SmartFS");
                if (choice.Is(EspressifSpiflashFs.Smartfs))
                {
                    Symbols.FsSmartfs.Value = true;
                    Symbols.MtdSmart.Value = true;
                }

                choice.Option(EspressifSpiflashFs.Nxffs, "ESPRESSIF_SPIFLASH_NXFFS", "NXFFS");
                if (choice.Is(EspressifSpiflashFs.Nxffs))
                {
                    Symbols.FsNxffs.Value = true;
                }

                choice.Option(EspressifSpiflashFs.Spiffs, "ESPRESSIF_SPIFLASH_SPIFFS", "SPIFFS");
                if (choice.Is(EspressifSpiflashFs.Spiffs))
                {
                    Symbols.FsSpiffs.Value = true;
                }

                choice.Option(EspressifSpiflashFs.Littlefs, "ESPRESSIF_SPIFLASH_LITTLEFS", "LittleFS");
                if (choice.Is(EspressifSpiflashFs.Littlefs))
                {
                    Symbols.FsLittlefs.Value = true;
                }

                choice.Option(EspressifSpiflashFs.MtdConfig, "ESPRESSIF_SPIFLASH_MTD_CONFIG", "Non-volatile storage");
            });
        }

        if (SelectedEspressifSpiflashFs.Is(EspressifSpiflashFs.Smartfs) || SelectedEspressifSpiflashFs.Is(EspressifSpiflashFs.Nxffs) || SelectedEspressifSpiflashFs.Is(EspressifSpiflashFs.Spiffs) || SelectedEspressifSpiflashFs.Is(EspressifSpiflashFs.Littlefs))
        {
            EspressifSpiflashFsMountPt = this.Config<string>("ESPRESSIF_SPIFLASH_FS_MOUNT_PT")
                .Prompt("File-system Mount Point")
                .Default("/data");
        }

        if (Symbols.EspressifUseLpCore.Value)
        {
            EspressifUlpUseTestBin = this.Config<bool>("ESPRESSIF_ULP_USE_TEST_BIN")
                .Prompt("Run example prebuilt binary for ULP core")
                .Default(false)
                .Help("Run example prebuilt binary for ULP core which is resides in\n`Documentation/platforms/risc-v/esp32p4/boards/esp32p4-function-ev-board/ulp_blink.bin`");
        }
    }
}
