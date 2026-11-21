using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Builtin;

internal sealed class BuiltinMenu : Menu
{
    public Config<bool> Builtin { get; private set; } = null!;

    internal BuiltinMenu()
    {
        if (!Symbols.BuildKernel.Value)
        {
            Builtin = this.Config<bool>("BUILTIN")
                .Prompt("Support Builtin Applications")
                .Default(false)
                .Help("Enable support for builtin applications.  This features assigns a string\nname to an application and in addition if FS_BINFS is defined, retaining\nthose names in a file system from which they can be executed.  This feature\nis also the underlying requirement to support built-in applications in the\nNuttShell (NSH).");
        }
    }
}
