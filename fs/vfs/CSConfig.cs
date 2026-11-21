using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Vfs;

internal sealed class VfsMenu : Menu
{
    public Config<bool> EventFd { get; private set; } = null!;
    public Config<bool> EventFdPoll { get; private set; } = null!;
    public Config<int> EventFdNpollwaiters { get; private set; } = null!;
    public Config<bool> TimerFd { get; private set; } = null!;
    public Config<bool> TimerFdPoll { get; private set; } = null!;
    public Config<int> TimerFdNpollwaiters { get; private set; } = null!;
    public Config<bool> SignalFd { get; private set; } = null!;
    public Config<int> SignalFdNpollwaiters { get; private set; } = null!;
    public Config<bool> FsNotify { get; private set; } = null!;
    public Config<int> FsNotifyBucketSize { get; private set; } = null!;
    public Config<int> FsNotifyMaxEvents { get; private set; } = null!;
    public Config<int> FsNotifyFdPollwaiters { get; private set; } = null!;
    public Config<int> FsBacktrace { get; private set; } = null!;
    public Config<int> FsBacktraceSkip { get; private set; } = null!;
    public Config<bool> FsBacktraceDefault { get; private set; } = null!;

    internal VfsMenu()
    {
        EventFd = this.Config<bool>("EVENT_FD")
            .Prompt("EventFD")
            .Default(false)
            .Help("Create a file descriptor for event notification");

        if (EventFd.Value)
        {
            EventFdPoll = this.Config<bool>("EVENT_FD_POLL")
                .Prompt("EventFD poll support")
                .Default(true)
                .Help("Poll support for file descriptor based events");

            if (EventFdPoll.Value)
            {
                EventFdNpollwaiters = this.Config<int>("EVENT_FD_NPOLLWAITERS")
                    .Prompt("Number of eventFD poll waiters")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }
        }

        TimerFd = this.Config<bool>("TIMER_FD")
            .Prompt("TimerFD")
            .Default(false)
            .Help("Create a file descriptor for timer notification");

        if (TimerFd.Value)
        {
            TimerFdPoll = this.Config<bool>("TIMER_FD_POLL")
                .Prompt("TimerFD poll support")
                .Default(true)
                .Help("Poll support for file descriptor based timers");

            if (TimerFdPoll.Value)
            {
                TimerFdNpollwaiters = this.Config<int>("TIMER_FD_NPOLLWAITERS")
                    .Prompt("Number of timerFD poll waiters")
                    .Default(2)
                    .Help("Maximum number of threads that can be waiting on poll()");
            }
        }

        if (!Symbols.DisableAllSignals.Value)
        {
            SignalFd = this.Config<bool>("SIGNAL_FD")
                .Prompt("SignalFD")
                .Default(false)
                .Help("Create a file descriptor for accepting signals");
        }

        if (SignalFd.Value)
        {
            SignalFdNpollwaiters = this.Config<int>("SIGNAL_FD_NPOLLWAITERS")
                .Prompt("Number of signalFD poll waiters")
                .Default(2)
                .Help("Maximum number of threads that can be waiting on poll()");
        }

        FsNotify = this.Config<bool>("FS_NOTIFY")
            .Prompt("FS Notify System")
            .Default(false)
            .Help("The Fsnotify System");

        if (FsNotify.Value)
        {
            FsNotifyBucketSize = this.Config<int>("FS_NOTIFY_BUCKET_SIZE")
                .Prompt("Dir hash bucket size")
                .Default(64);

            FsNotifyMaxEvents = this.Config<int>("FS_NOTIFY_MAX_EVENTS")
                .Prompt("Max events in one notify device")
                .Default(1024);

            FsNotifyFdPollwaiters = this.Config<int>("FS_NOTIFY_FD_POLLWAITERS")
                .Prompt("Max pollwaiters in one notify device")
                .Default(2);
        }

        FsBacktrace = this.Config<int>("FS_BACKTRACE")
            .Prompt("VFS backtrace")
            .Default(0)
            .Help("Add backtrace to vfs file open.");

        if (Symbols.FsBacktrace.Raw > RuleValue.From("0"))
        {
            FsBacktraceSkip = this.Config<int>("FS_BACKTRACE_SKIP")
                .Prompt("Backtrace to skip")
                .Default(2)
                .Help("Skip depth of backtrace.");
        }

        if (Symbols.FsBacktrace.Raw > RuleValue.From("0"))
        {
            FsBacktraceDefault = this.Config<bool>("FS_BACKTRACE_DEFAULT")
                .Prompt("Enable the backtrace record by default")
                .Default(true)
                .Help("Enable automatic backtrace capture for all file descriptor operations\nglobally. When disabled, backtrace capture is zero-cost by default\nand must be explicitly enabled per task group by setting the\nGROUP_FLAG_FD_BACKTRACE flag.");
        }
    }
}
