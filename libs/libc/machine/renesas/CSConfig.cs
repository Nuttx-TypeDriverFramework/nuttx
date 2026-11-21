using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Renesas;

internal sealed class RenesasMenu : Menu
{

    internal RenesasMenu()
    {
        if (Symbols.ArchRenesasRx.Value)
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Renesas.Rx.RxMenu>();
        }
    }
}
