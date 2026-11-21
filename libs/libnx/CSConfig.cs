using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx;

internal sealed class LibnxMenu : Menu
{

    internal LibnxMenu()
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nx.NxMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxfonts.NxfontsMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxglib.NxglibMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxmu.NxmuMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libnx.Nxtk.NxtkMenu>();
    }
}
