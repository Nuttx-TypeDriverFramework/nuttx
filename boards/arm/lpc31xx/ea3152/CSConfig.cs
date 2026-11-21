using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc31xx.Ea3152;

internal sealed class Ea3152Menu : Menu
{
    public Config<int> Ea3152PagingMinor { get; private set; } = null!;
    public Config<string> Ea3152PagingMountpt { get; private set; } = null!;
    public Config<int> Ea3152PagingBinoffset { get; private set; } = null!;
    public Config<int> Ea3152PagingSdslot { get; private set; } = null!;
    public Config<int> Ea3152PagingSpiport { get; private set; } = null!;

    internal Ea3152Menu()
    {
        if (Symbols.ArchBoardEa3152.Value)
        {
            if (Symbols.Paging.Value)
            {
                Ea3152PagingMinor = this.Config<int>("EA3152_PAGING_MINOR")
                    .Prompt("Page device minor number")
                    .Default(0);

                Ea3152PagingMountpt = this.Config<string>("EA3152_PAGING_MOUNTPT")
                    .Prompt("Page device mount point")
                    .Default("/mnt/pgsrc");

                Ea3152PagingBinoffset = this.Config<int>("EA3152_PAGING_BINOFFSET")
                    .Prompt("Volume offset")
                    .Default(0);

                if (Symbols.Mmcsd.Value)
                {
                    Ea3152PagingSdslot = this.Config<int>("EA3152_PAGING_SDSLOT")
                        .Prompt("SD page device slot number")
                        .Default(0);
                }

                if (Symbols.Spi.Value)
                {
                    Ea3152PagingSpiport = this.Config<int>("EA3152_PAGING_SPIPORT")
                        .Prompt("SD SPI port number")
                        .Default(0);
                }
            }
        }
    }
}
