using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Wqueue;

internal sealed class WqueueMenu : Menu
{
    public WqueueUserWorkQueueSupportMenu UserWorkQueueSupport { get; private set; } = null!;

    internal WqueueMenu()
    {
        if (!Symbols.BuildFlat.Value)
        {
            UserWorkQueueSupport = this.Add(new WqueueUserWorkQueueSupportMenu());
        }
    }
}

internal sealed class WqueueUserWorkQueueSupportMenu : Menu
{
    public Config<bool> LibcUsrwork { get; private set; } = null!;
    public Config<int> LibcUsrworkpriority { get; private set; } = null!;
    public Config<int> LibcUsrworkstacksize { get; private set; } = null!;

    internal WqueueUserWorkQueueSupportMenu() : base("User Work Queue Support")
    {
        LibcUsrwork = this.Config<bool>("LIBC_USRWORK")
            .Prompt("User mode worker thread")
            .Default(false)
            .Help("User space work queues can also be made available for deferred\nprocessing in the NuttX kernel build.");

        if (LibcUsrwork.Value)
        {
            LibcUsrworkpriority = this.Config<int>("LIBC_USRWORKPRIORITY")
                .Prompt("User mode priority worker thread priority")
                .Default(100)
                .Help("The execution priority of the user-mode priority worker thread.  Default: 100");

            LibcUsrworkstacksize = this.Config<int>("LIBC_USRWORKSTACKSIZE")
                .Prompt("User mode worker thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("The stack size allocated for the lower priority worker thread.  Default: 2K.");
        }
    }
}
