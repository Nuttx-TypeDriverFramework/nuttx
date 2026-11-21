using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Mqueue;

internal sealed class MqueueMenu : Menu
{
    public Config<string> FsMqueueVfsPath { get; private set; } = null!;
    public Config<int> FsMqueueNpollwaiters { get; private set; } = null!;

    internal MqueueMenu()
    {
        if (!Symbols.DisableMqueue.Value)
        {
            FsMqueueVfsPath = this.Config<string>("FS_MQUEUE_VFS_PATH")
                .Prompt("Path to message queue")
                .Default("/var/mqueue")
                .Help("The path to where POSIX message queues will exist in the VFS namespace.");

            FsMqueueNpollwaiters = this.Config<int>("FS_MQUEUE_NPOLLWAITERS")
                .Prompt("Maximum number of poll waiters")
                .Default(4)
                .Help("The maximum number of waiters for the poll operation.");
        }
    }
}
