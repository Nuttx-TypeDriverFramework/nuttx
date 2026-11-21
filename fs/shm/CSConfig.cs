using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Shm;

internal sealed class ShmMenu : Menu
{
    public Config<bool> FsShmfs { get; private set; } = null!;
    public Config<string> FsShmfsVfsPath { get; private set; } = null!;

    internal ShmMenu()
    {
        FsShmfs = this.Config<bool>("FS_SHMFS")
            .Prompt("Shared memory support")
            .Default(false)
            .Help("Include support for shm_open() and shm_close.");
        if (Symbols.FsShmfs.Value)
        {
            if (Symbols.BuildKernel.Value)
            {
                Symbols.ArchVmaMapping.Value = true;
            }
        }

        if (FsShmfs.Value)
        {
            FsShmfsVfsPath = this.Config<string>("FS_SHMFS_VFS_PATH")
                .Prompt("Path to shared memory object storage")
                .Default("/var/shm")
                .Help("The path to where shared memory objects will exist in the VFS\nnamespace.");
        }
    }
}
