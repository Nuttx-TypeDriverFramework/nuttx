using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Tls;

internal sealed class TlsMenu : Menu
{
    public TlsThreadLocalStorageTlsMenu ThreadLocalStorageTls { get; private set; } = null!;

    internal TlsMenu()
    {
        ThreadLocalStorageTls = this.Add(new TlsThreadLocalStorageTlsMenu());
    }
}

internal sealed class TlsThreadLocalStorageTlsMenu : Menu
{
    public Config<bool> TlsAligned { get; private set; } = null!;
    public Config<int> TlsLog2Maxstack { get; private set; } = null!;
    public Config<int> TlsNelem { get; private set; } = null!;
    public Config<int> TlsTaskNelem { get; private set; } = null!;
    public Config<int> TlsNcleanup { get; private set; } = null!;

    internal TlsThreadLocalStorageTlsMenu() : base("Thread Local Storage (TLS)")
    {
        TlsAligned = this.Config<bool>("TLS_ALIGNED")
            .Prompt("Require stack alignment")
            .Default(static () => Symbols.BuildKernel.Value || Symbols.BuildProtected.Value)
            .Help("Aligned TLS works by fetching thread information from the beginning\nof the stack memory allocation.  In order to do this, the memory\nmust be aligned in such a way that the executing logic can simply\nmask the current stack pointer to get the beginning of the stack\nallocation.\n\nThe advantage of using an aligned stack is no OS interface need\nbe called to get the beginning of the stack.  It is simply an\nAND operation on the current stack pointer.  The disadvantages\nare that the alignment (1) causes memory fragmentation which can\nbe a serious problem for memory limited systems, and (2) limits\nthe maximum size of the stack.  Any mask places a limit on the\nmaximum size of the stack; stack sizes about that would map to\nan incorrect address.\n\nIn general, CONFIG_TLS_ALIGNED is preferred for the KERNEL\nbuild where the virtualized stack address can be aligned with\nno implications to physical memory.  In other builds, the\nunaligned stack implementation is usually superior.");

        if (TlsAligned.Value)
        {
            TlsLog2Maxstack = this.Config<int>("TLS_LOG2_MAXSTACK")
                .Prompt("Maximum stack size (log2)")
                .Default(13)
                .Range(static () => RuleValue.From("11"), static () => RuleValue.From("24"))
                .Help("This setting specifies the alignment of the stack as a power of 2:\n11=2KB, 12=4KB, 13=8KB, etc.  The exact alignment is not so critical\nexcept that (1) a very large value can cause you to run out of\nalignable memory (and fail memory allocations), and (2) smaller\nvalues will limit the maximum size of the stack (hence the naming\nof this configuration value).");
        }

        if (!Symbols.DisablePthread.Value)
        {
            TlsNelem = this.Config<int>("TLS_NELEM")
                .Prompt("Number of TLS elements")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("The number of unique TLS elements.  These can be accessed with\nthe user library functions tls_get_value() and tls_set_value()\nand the OS interfaces tls_alloc() and tls_free().\n\nNOTE that the special value of CONFIG_TLS_NELEM disables these\nTLS interfaces.");
        }

        if (!Symbols.BuildKernel.Value)
        {
            TlsTaskNelem = this.Config<int>("TLS_TASK_NELEM")
                .Prompt("Number of Task Local Storage elements")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("The number of unique Task Local Storage elements similar with\nThread Local Storage.\nThese can be accessed with task_tls_alloc/task_tls_get_value/task_tls_set_value.\nNOTE that the 0 value of CONFIG_SCHED_TLS_NELEM disables these\nTLS interfaces.");
        }

        TlsNcleanup = this.Config<int>("TLS_NCLEANUP")
            .Prompt("Number of cleanup stack levels")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
            .Help("The number of cleanup stack levels.  These are used to support\nPOSIX pthread cancellation.  The number of cleanup stack levels\nis the maximum number of pthread_cleanup_push() calls that can\nbe made without a corresponding pthread_cleanup_pop() call.");
    }
}
