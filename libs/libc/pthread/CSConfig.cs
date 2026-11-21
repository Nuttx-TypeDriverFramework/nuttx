using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Pthread;

internal sealed class PthreadMenu : Menu
{
    public PthreadSupportMenu Support { get; private set; } = null!;

    internal PthreadMenu()
    {
        if (!Symbols.DisablePthread.Value)
        {
            Support = this.Add(new PthreadSupportMenu());
        }
    }
}

internal sealed class PthreadSupportMenu : Menu
{
    public Config<bool> PthreadSpinlocks { get; private set; } = null!;
    public Config<bool> PthreadAtfork { get; private set; } = null!;

    internal PthreadSupportMenu() : base("pthread support")
    {
        if (Symbols.Spinlock.Value && (Symbols.BuildFlat.Value || Symbols.Boardctl.Value))
        {
            PthreadSpinlocks = this.Config<bool>("PTHREAD_SPINLOCKS")
                .Prompt("pthread spinlock support")
                .Default(false)
                .Help("Enable support for pthread spinlocks.");
            if (Symbols.PthreadSpinlocks.Value)
            {
                Symbols.BoardctlSpinlock.Value = true;
            }
        }

        PthreadAtfork = this.Config<bool>("PTHREAD_ATFORK")
            .Prompt("pthread_atfork support")
            .Default(false)
            .Help("Enable support for pthread_atfork.");
    }
}
