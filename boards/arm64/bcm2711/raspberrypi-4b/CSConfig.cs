using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm64.Bcm2711.Raspberrypi4b;

internal sealed class Raspberrypi4bMenu : Menu
{
    public enum RaspberryPi4bRamSize { Value1gb, Value2gb, Value4gb, Value8gb }
    public Choice<RaspberryPi4bRamSize> SelectedRaspberryPi4bRamSize { get; private set; } = null!;
    public Config<bool> Rpi4bDebugBoot { get; private set; } = null!;
    public Config<bool> Rpi4bSdmmc { get; private set; } = null!;
    public Config<bool> Rpi4bMountBoot { get; private set; } = null!;
    public Config<bool> Rpi4bFramebuffer { get; private set; } = null!;

    internal Raspberrypi4bMenu()
    {
        if (Symbols.ArchBoardRaspberrypi4B.Value)
        {
            SelectedRaspberryPi4bRamSize = this.Choice<RaspberryPi4bRamSize>(choice =>
            {
                choice.Prompt("Raspberry Pi 4B RAM size");
                choice.Default(RaspberryPi4bRamSize.Value4gb);

                choice.Option(RaspberryPi4bRamSize.Value1gb, "RPI4B_RAM_1GB", "1GB RAM")
                    .Help("Support for the 1GB variant of the Raspberry Pi 4B.");

                choice.Option(RaspberryPi4bRamSize.Value2gb, "RPI4B_RAM_2GB", "2GB RAM")
                    .Help("Support for the 2GB variant of the Raspberry Pi 4B.");

                choice.Option(RaspberryPi4bRamSize.Value4gb, "RPI4B_RAM_4GB", "4GB RAM")
                    .Help("Support for the 4GB variant of the Raspberry Pi 4B.");

                choice.Option(RaspberryPi4bRamSize.Value8gb, "RPI4B_RAM_8GB", "8GB RAM")
                    .Help("Support for the 8GB variant of the Raspberry Pi 4B.");
            });

            Rpi4bDebugBoot = this.Config<bool>("RPI4B_DEBUG_BOOT")
                .Prompt("Raspberry Pi 4B bootloader debug output")
                .Default(false)
                .Help("Enables the debug output of the Raspberry Pi 4B bootloader.");

            if (Symbols.Bcm2711Emmc2.Value)
            {
                Rpi4bSdmmc = this.Config<bool>("RPI4B_SDMMC")
                    .Prompt("Mount uSD as MMCSD device")
                    .Default(false)
                    .Help("Mounts the uSD card as an MMCSD device.");
            }

            if (Rpi4bSdmmc.Value)
            {
                if (Symbols.FsFat.Value)
                {
                    Rpi4bMountBoot = this.Config<bool>("RPI4B_MOUNT_BOOT")
                        .Prompt("Mount boot partition")
                        .Default(false)
                        .Help("Mounts the boot partition of the micro SD card to NuttX as a read/write\nfile system.");
                }
            }

            if (Symbols.Bcm2711Framebuffer.Value)
            {
                Rpi4bFramebuffer = this.Config<bool>("RPI4B_FRAMEBUFFER")
                    .Prompt("Register frame buffer driver")
                    .Default(static () => Symbols.Bcm2711Framebuffer.Value)
                    .Help("Registers a frame buffer character driver for graphical output.");
            }
        }
    }
}
