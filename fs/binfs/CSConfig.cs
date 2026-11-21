using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Binfs;

internal sealed class BinfsMenu : Menu
{
    public Config<bool> FsBinfs { get; private set; } = null!;

    internal BinfsMenu()
    {
        if (Symbols.Builtin.Value)
        {
            FsBinfs = this.Config<bool>("FS_BINFS")
                .Prompt("BINFS File System")
                .Default(false)
                .Help("The BINFS file system is provides access to builtin applications through\nthe NuttX file system.  The BINFS may, for example, be mount at /bin.\nThen all of the built-in applications will appear as executable files in\n/bin.  Then, for example, you list them from NSH like:\n\nnsh> ls -l /bin\n\nIf the BINFS BINFMT loader is also enabled, then the builtin applications\ncan be executed through the normal mechanisms (posix_spawn(), exev(), etc.)");
        }
    }
}
