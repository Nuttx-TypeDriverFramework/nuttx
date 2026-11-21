using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Dlfcn;

internal sealed class DlfcnMenu : Menu
{
    public Config<bool> LibcDlfcn { get; private set; } = null!;
    public Config<string> LdpathInitial { get; private set; } = null!;

    internal DlfcnMenu()
    {
        LibcDlfcn = this.Config<bool>("LIBC_DLFCN")
            .Prompt("Shared library support")
            .Default(false)
            .Help("Enabled support for user-space shared libraries.");
        if (Symbols.LibcDlfcn.Value)
        {
            Symbols.Modules.Value = true;
            if (!Symbols.BuildFlat.Value)
            {
                Symbols.LibcElf.Value = true;
            }
            if (Symbols.BuildFlat.Value)
            {
                Symbols.Module.Value = true;
            }
        }

        if (LibcDlfcn.Value)
        {
            if (Symbols.LibcEnvpath.Value)
            {
                LdpathInitial = this.Config<string>("LDPATH_INITIAL")
                    .Prompt("Initial LD_LIBRARY_PATH Value")
                    .Default("")
                    .Help("The initial value of the LD_LIBRARY_PATH variable.  This is the\ncolon-separated list of absolute paths.  E.g., \"/lib:/usr/lib:/system/lib\"");
            }
        }
    }
}
