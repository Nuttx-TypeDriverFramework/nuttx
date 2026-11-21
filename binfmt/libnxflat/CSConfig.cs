using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Binfmt.Libnxflat;

internal sealed class LibnxflatMenu : Menu
{
    public Config<bool> NxflatDumpbuffer { get; private set; } = null!;

    internal LibnxflatMenu()
    {
        if (Symbols.DebugInfo.Value)
        {
            NxflatDumpbuffer = this.Config<bool>("NXFLAT_DUMPBUFFER")
                .Prompt("Dump NXFLAT buffers")
                .Default(false);
        }
    }
}
