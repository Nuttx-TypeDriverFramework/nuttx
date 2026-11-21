using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Cromfs;

internal sealed class CromfsMenu : Menu
{
    public Config<bool> FsCromfs { get; private set; } = null!;

    internal CromfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsCromfs = this.Config<bool>("FS_CROMFS")
                .Prompt("CROMFS file system")
                .Default(false)
                .Help("Enable Compessed Read-Only Filesystem (CROMFS) support");
            if (Symbols.FsCromfs.Value)
            {
                Symbols.LibcLzf.Value = true;
            }
        }

        if (FsCromfs.Value)
        {
        }
    }
}
