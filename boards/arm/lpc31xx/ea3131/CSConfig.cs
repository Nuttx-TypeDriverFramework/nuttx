using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc31xx.Ea3131;

internal sealed class Ea3131Menu : Menu
{
    public Config<int> Ea3131PagingMinor { get; private set; } = null!;
    public Config<string> Ea3131PagingMountpt { get; private set; } = null!;
    public Config<int> Ea3131PagingBinoffset { get; private set; } = null!;
    public Config<int> Ea3131PagingSdslot { get; private set; } = null!;
    public Config<int> Ea3131PagingSpiport { get; private set; } = null!;

    internal Ea3131Menu()
    {
        if (Symbols.ArchBoardEa3131.Value)
        {
            if (Symbols.Paging.Value)
            {
                Ea3131PagingMinor = this.Config<int>("EA3131_PAGING_MINOR")
                    .Prompt("Page device minor number")
                    .Default(0);

                Ea3131PagingMountpt = this.Config<string>("EA3131_PAGING_MOUNTPT")
                    .Prompt("Page device mount point")
                    .Default("/mnt/pgsrc");

                Ea3131PagingBinoffset = this.Config<int>("EA3131_PAGING_BINOFFSET")
                    .Prompt("Volume offset")
                    .Default(0);

                if (Symbols.Mmcsd.Value)
                {
                    Ea3131PagingSdslot = this.Config<int>("EA3131_PAGING_SDSLOT")
                        .Prompt("SD page device slot number")
                        .Default(0);
                }

                if (Symbols.Spi.Value)
                {
                    Ea3131PagingSpiport = this.Config<int>("EA3131_PAGING_SPIPORT")
                        .Prompt("SD SPI port number")
                        .Default(0);
                }
            }
        }
    }
}
