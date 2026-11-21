using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Gdbstub;

internal sealed class GdbstubMenu : Menu
{
    public Config<Tristate> LibGdbstub { get; private set; } = null!;
    public Config<bool> LibGdbstubDebug { get; private set; } = null!;
    public Config<int> LibGdbstubPktsize { get; private set; } = null!;

    internal GdbstubMenu()
    {
        if (Symbols.ArchHaveTcbinfo.Value)
        {
            LibGdbstub = this.Config<Tristate>("LIB_GDBSTUB")
                .Prompt("GDBSTUB")
                .Help("Enable support for gdbstub.");
        }

        if (Symbols.LibGdbstub.Raw)
        {
            LibGdbstubDebug = this.Config<bool>("LIB_GDBSTUB_DEBUG")
                .Prompt("Gdbstub Debug Info")
                .Default(false)
                .Help("Add debug info to gdbstub");

            LibGdbstubPktsize = this.Config<int>("LIB_GDBSTUB_PKTSIZE")
                .Prompt("Gdbstub packet size")
                .Default(32768)
                .Help("The size of the gdbstub packet buffer.");
        }
    }
}
