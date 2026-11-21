using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Pipes;

internal sealed class PipesMenu : Menu
{
    public Config<bool> Pipes { get; private set; } = null!;
    public Config<int> DevPipeMaxsize { get; private set; } = null!;
    public Config<int> DevPipeSize { get; private set; } = null!;
    public Config<int> DevFifoSize { get; private set; } = null!;
    public Config<string> DevPipeVfsPath { get; private set; } = null!;
    public Config<int> DevPipeNpollwaiters { get; private set; } = null!;

    internal PipesMenu()
    {
        Pipes = this.Config<bool>("PIPES", isMenu: true)
            .Prompt("FIFO and named pipe drivers")
            .Default(false)
            .Help("FIFO and named pipe drivers.  Standard interfaces are declared\nin include/unistd.h");

        if (Pipes.Value)
        {
            DevPipeMaxsize = this.Config<int>("DEV_PIPE_MAXSIZE")
                .Prompt("Maximum pipe/FIFO size")
                .Default(65535)
                .Help("Maximum configurable size of a pipe or FIFO at runtime.");

            DevPipeSize = this.Config<int>("DEV_PIPE_SIZE")
                .Prompt("Default pipe size")
                .Default(1024, when: static () => !Symbols.DefaultSmall.Value)
                .Default(256, when: static () => Symbols.DefaultSmall.Value)
                .Help("Sets the default size of the pipe ringbuffer in bytes.  A value of\nzero disables pipe support.");

            DevFifoSize = this.Config<int>("DEV_FIFO_SIZE")
                .Prompt("Default FIFO size")
                .Default(1024, when: static () => !Symbols.DefaultSmall.Value)
                .Default(256, when: static () => Symbols.DefaultSmall.Value)
                .Help("Sets the default size of the FIFO ringbuffer in bytes.  A value of\nzero disables FIFO support.");

            DevPipeVfsPath = this.Config<string>("DEV_PIPE_VFS_PATH")
                .Prompt("Path to the pipe device")
                .Default("/var/pipe")
                .Help("The path to where pipe device will exist in the VFS namespace.");

            DevPipeNpollwaiters = this.Config<int>("DEV_PIPE_NPOLLWAITERS")
                .Prompt("number of threads for waiting POLL events")
                .Default(4)
                .Help("Maximum number of threads that can be waiting for POLL events");
        }
    }
}
