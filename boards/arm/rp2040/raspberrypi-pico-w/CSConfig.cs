using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.RaspberrypiPicoW;

internal sealed class RaspberrypiPicoWMenu : Menu
{
    public Config<bool> Rp2040InfineonCyw43439 { get; private set; } = null!;
    public Config<string> Cyw43439FirmwareBinPath { get; private set; } = null!;
    public Config<int> Cyw43439FirmwareLen { get; private set; } = null!;

    internal RaspberrypiPicoWMenu()
    {
        if (Symbols.ArchBoardRaspberrypiPicoW.Value)
        {
            if (Symbols.Ieee80211InfineonCyw43439.Value)
            {
                Rp2040InfineonCyw43439 = this.Config<bool>("RP2040_INFINEON_CYW43439", isMenu: true)
                    .Prompt("Has Infineon cyw43439 WiFi chip")
                    .Default(true);
            }
        }

        if (Rp2040InfineonCyw43439.Value)
        {
            Cyw43439FirmwareBinPath = this.Config<string>("CYW43439_FIRMWARE_BIN_PATH")
                .Prompt("Path to Infineon 43439 firmware file")
                .Default("${PICO_SDK_PATH}/lib/cyw43-driver/firmware/43439A0-7.95.49.00.combined")
                .Help("This should be a path to a file containing both the cyw43439 firmware and\nthe CLB blob.  The firmware should be padded to a 256 byte boundary and\nthen the CLM blob should be appended.\n\nIf this file is updated, check the CYW43439_FIRMWARE_LEN below to make sure\nit reflects the un-padded length of the firmware part.");

            Cyw43439FirmwareLen = this.Config<int>("CYW43439_FIRMWARE_LEN")
                .Prompt("Infineon 43439 firmware length (bytes)")
                .Default(224190)
                .Help("This is the length of just the base firmware in the firmware file specified\nby the \"Path to Infineon 43439 firmware file\" configuration option.\n\nThis length does not include the length of any padding nor the length of\nthe appended clm_blob. If a clm_blob is present in the firmware file, this\nlength will be less than the length of the whole file.");
        }
    }
}
