using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Ceva.Src.Xm6;

internal sealed class Xm6Menu : Menu
{
    public Config<bool> ArchXm6Bug001 { get; private set; } = null!;

    internal Xm6Menu()
    {
        this.Comment("XM6 Configuration Options");

        ArchXm6Bug001 = this.Config<bool>("ARCH_XM6_BUG001")
            .Prompt("Enable bug 001 workaround")
            .Help("Read CEVA-XM6 Bug List for more information");
    }
}
