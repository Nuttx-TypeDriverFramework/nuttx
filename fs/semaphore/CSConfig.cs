using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Semaphore;

internal sealed class SemaphoreMenu : Menu
{
    public Config<bool> FsNamedSemaphores { get; private set; } = null!;
    public Config<string> FsNamedSemaphoresVfsPath { get; private set; } = null!;

    internal SemaphoreMenu()
    {
        FsNamedSemaphores = this.Config<bool>("FS_NAMED_SEMAPHORES")
            .Prompt("Named semaphore support")
            .Default(false)
            .Help("Include support for named semaphores.");

        if (FsNamedSemaphores.Value)
        {
            FsNamedSemaphoresVfsPath = this.Config<string>("FS_NAMED_SEMAPHORES_VFS_PATH")
                .Prompt("Path to semaphore storage")
                .Default("/var/sem")
                .Help("The path to where named semaphores will exist in the VFS namespace.");
        }
    }
}
