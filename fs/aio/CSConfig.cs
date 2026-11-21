using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Aio;

internal sealed class AioMenu : Menu
{
    public Config<bool> FsAio { get; private set; } = null!;
    public Config<int> FsNaioc { get; private set; } = null!;

    internal AioMenu()
    {
        if (Symbols.SchedWorkqueue.Value && !Symbols.DisableAllSignals.Value)
        {
            FsAio = this.Config<bool>("FS_AIO")
                .Prompt("Asynchronous I/O support")
                .Default(false)
                .Help("Enable support for asynchronous I/O.  This selection enables the\ninterfaces declared in include/aio.h.");
        }

        if (FsAio.Value)
        {
            FsNaioc = this.Config<int>("FS_NAIOC")
                .Prompt("Pre-allocated AIO containers")
                .Default(8)
                .Help("The AIO containers hold an AIO control block and appends information\nneeded by the logic running within the RTOS.  These structures are\npre-allocated, the number pre-allocated controlled by this setting.\n\nThis setting controls the number of asynchronous I/O operations that\ncan be queued at one time.  When this count is exhausted, the caller\nof aio_read(), aio_write(), or aio_fsync() will be forced to wait\nfor an available container.  That wait is minimized because each\ncontainer is released prior to starting the next I/O.\n\nThe AIO logic includes priority inheritance logic to prevent\npriority inversion problems:  The priority of the low-priority work\nqueue will be boosted, if necessary, to level of the waiting thread.");
        }
    }
}
