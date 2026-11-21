using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Omnibusf4;

internal sealed class Omnibusf4Menu : Menu
{
    public Config<bool> Stm32Romfs { get; private set; } = null!;
    public Config<int> Stm32RomfsDevMinor { get; private set; } = null!;
    public Config<string> Stm32RomfsMountpoint { get; private set; } = null!;
    public Config<string> Stm32RomfsImagefile { get; private set; } = null!;

    internal Omnibusf4Menu()
    {
        if (Symbols.ArchBoardOmnibusf4.Value)
        {
            if (Symbols.FsRomfs.Value)
            {
                Stm32Romfs = this.Config<bool>("STM32_ROMFS")
                    .Prompt("Automount baked-in ROMFS image")
                    .Default(false)
                    .Help("Select STM32_ROMFS_IMAGEFILE, STM32_ROMFS_DEV_MINOR, STM32_ROMFS_MOUNTPOINT");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsDevMinor = this.Config<int>("STM32_ROMFS_DEV_MINOR")
                    .Prompt("Minor for the block device backing the data")
                    .Default(64);
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsMountpoint = this.Config<string>("STM32_ROMFS_MOUNTPOINT")
                    .Prompt("Mountpoint of the custom romfs image")
                    .Default("/rom");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsImagefile = this.Config<string>("STM32_ROMFS_IMAGEFILE")
                    .Prompt("ROMFS image file to include into build")
                    .Default("../../../rom.img");
            }
        }
    }
}
