using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.Pnev5180b;

internal sealed class Pnev5180bMenu : Menu
{
    public Config<bool> Lpc1740Romfs { get; private set; } = null!;
    public Config<int> Lpc1740RomfsDevMinor { get; private set; } = null!;
    public Config<string> Lpc1740RomfsMountpoint { get; private set; } = null!;
    public Config<string> Lpc1740RomfsImagefile { get; private set; } = null!;

    internal Pnev5180bMenu()
    {
        if (Symbols.ArchBoardPnev5180b.Value)
        {
            if (Symbols.FsRomfs.Value)
            {
                Lpc1740Romfs = this.Config<bool>("LPC17_40_ROMFS")
                    .Prompt("Automount baked-in ROMFS image")
                    .Default(false)
                    .Help("Specify which ROMFS image to mount where via LPC17_40_ROMFS_IMAGEFILE,\nLPC17_40_ROMFS_DEV_MINOR, and LPC17_40_ROMFS_MOUNTPOINT.  ROMFS images are\ncreated with the genromfs Linux tool.");
            }

            if (Lpc1740Romfs.Value)
            {
                Lpc1740RomfsDevMinor = this.Config<int>("LPC17_40_ROMFS_DEV_MINOR")
                    .Prompt("Minor for the block device backing the data")
                    .Default(64);
            }

            if (Lpc1740Romfs.Value)
            {
                Lpc1740RomfsMountpoint = this.Config<string>("LPC17_40_ROMFS_MOUNTPOINT")
                    .Prompt("Mountpoint of the custom romfs image")
                    .Default("/mnt/romfs");
            }

            if (Lpc1740Romfs.Value)
            {
                Lpc1740RomfsImagefile = this.Config<string>("LPC17_40_ROMFS_IMAGEFILE")
                    .Prompt("ROMFS image file to include into build")
                    .Default("../romfs.img")
                    .Help("The path to specify is relative to the 'src' directory of the\ncurrently selected configuration.");
            }
        }
    }
}
