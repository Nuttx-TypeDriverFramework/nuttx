using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7M;

internal sealed class Armv7MMenu : Menu
{
    public Config<bool> Armv7mCommonStartup { get; private set; } = null!;
    public Config<bool> Armv7mHaveIcache { get; private set; } = null!;
    public Config<bool> Armv7mHaveDcache { get; private set; } = null!;
    public Config<bool> Armv7mBasepriWar { get; private set; } = null!;
    public Config<bool> Armv7mIcache { get; private set; } = null!;
    public Config<bool> Armv7mDcache { get; private set; } = null!;
    public Config<bool> Armv7mDcacheWritethrough { get; private set; } = null!;
    public Config<bool> Armv7mHaveItcm { get; private set; } = null!;
    public Config<bool> Armv7mHaveDtcm { get; private set; } = null!;
    public Config<bool> Armv7mItcm { get; private set; } = null!;
    public Config<bool> Armv7mDtcm { get; private set; } = null!;
    public Config<bool> Armv7mTarget2Prel { get; private set; } = null!;
    public Config<bool> Armv7mHaveStackcheck { get; private set; } = null!;
    public Config<bool> Armv7mStackcheck { get; private set; } = null!;
    public Config<bool> Armv7mStackcheckBreakpoint { get; private set; } = null!;
    public Config<bool> Armv7mItmsyslog { get; private set; } = null!;
    public Config<int> Armv7mItmsyslogPort { get; private set; } = null!;
    public Config<int> Armv7mItmsyslogSwodiv { get; private set; } = null!;
    public Config<bool> Armv7mSystick { get; private set; } = null!;
    public Config<bool> Armv7mSystickIrqWqueue { get; private set; } = null!;
    public Config<int> Armv7mSystickIrqWqueuePriority { get; private set; } = null!;
    public Config<int> Armv7mSystickIrqThreadStackSize { get; private set; } = null!;

    internal Armv7MMenu()
    {
        this.Comment("ARMv7-M Configuration Options");

        Armv7mCommonStartup = this.Config<bool>("ARMV7M_COMMON_STARTUP")
            .Help("Use the common flat-image reset, NVIC and core-clock SysTick entry\npoints. The SoC provides armv7m_chip_initialize() and NR_IRQS. The\nlinker script must place word-aligned .data and .bss in RAM and\nexport _sidata = LOADADDR(.data). With ARCH_RAMFUNCS it also exports\n_framfuncs = LOADADDR(.ramfunc) and the RAM bounds of .ramfunc.");
        if (Symbols.Armv7mCommonStartup.Value)
        {
            Symbols.Timer.Value = true;
            Symbols.TimerArch.Value = true;
            Symbols.Armv7mSystick.Value = true;
        }

        Armv7mHaveIcache = this.Config<bool>("ARMV7M_HAVE_ICACHE")
            .Default(false);

        Armv7mHaveDcache = this.Config<bool>("ARMV7M_HAVE_DCACHE")
            .Default(false);

        if (Symbols.ArchCortexm7.Value)
        {
            Armv7mBasepriWar = this.Config<bool>("ARMV7M_BASEPRI_WAR")
                .Prompt("Cortex-M7 r0p1 Errata 837070 Workaround")
                .Default(false)
                .Help("Enable workaround for r0p1 Errata 837070: Increasing priority using\nwrite to BASEPRI does not take effect immediately.\n\nThis update is required to be serialized to the instruction stream\nmeaning that after this update completes, it takes effect\nimmediately and no exceptions of lower priority than the new boosted\npriority can preempt execution.  Because of this erratum, the\npriority boosting does not take place immediately, allowing the\ninstruction after the MSR to be interrupted by an exception of\nlower priority than the new boosted priority. This effect is only\nlimited to the next instruction. Subsequent instructions are\nguaranteed to see the new boosted priority.");
        }

        if (Armv7mHaveIcache.Value)
        {
            Armv7mIcache = this.Config<bool>("ARMV7M_ICACHE")
                .Prompt("Use I-Cache")
                .Default(false);
            if (Symbols.Armv7mIcache.Value)
            {
                Symbols.ArchIcache.Value = true;
            }
        }

        if (Armv7mHaveDcache.Value)
        {
            Armv7mDcache = this.Config<bool>("ARMV7M_DCACHE")
                .Prompt("Use D-Cache")
                .Default(false);
            if (Symbols.Armv7mDcache.Value)
            {
                Symbols.ArchDcache.Value = true;
            }
        }

        if (Armv7mDcache.Value)
        {
            Armv7mDcacheWritethrough = this.Config<bool>("ARMV7M_DCACHE_WRITETHROUGH")
                .Prompt("D-Cache Write-Through")
                .Default(false);
        }

        Armv7mHaveItcm = this.Config<bool>("ARMV7M_HAVE_ITCM")
            .Default(false);

        Armv7mHaveDtcm = this.Config<bool>("ARMV7M_HAVE_DTCM")
            .Default(false);

        if (Armv7mHaveItcm.Value)
        {
            Armv7mItcm = this.Config<bool>("ARMV7M_ITCM")
                .Prompt("Use ITCM")
                .Default(false);
        }

        if (Armv7mHaveDtcm.Value)
        {
            Armv7mDtcm = this.Config<bool>("ARMV7M_DTCM")
                .Prompt("Use DTCM")
                .Default(false);
        }

        if (Symbols.LibcArchElf.Value)
        {
            Armv7mTarget2Prel = this.Config<bool>("ARMV7M_TARGET2_PREL")
                .Prompt("R_ARM_TARGET2 is PC relative")
                .Default(static () => Symbols.CxxException.Value)
                .Help("Perform a PC relative relocation for relocation type R_ARM_TARGET2");
        }

        Armv7mHaveStackcheck = this.Config<bool>("ARMV7M_HAVE_STACKCHECK")
            .Default(false);

        if (Armv7mHaveStackcheck.Value)
        {
            Armv7mStackcheck = this.Config<bool>("ARMV7M_STACKCHECK")
                .Prompt("Check for stack overflow on each function call")
                .Default(false)
                .Help("This check uses R10 to check for a stack overflow within each\nfunction call. This has performances and code size impacts, but it\nwill be able to catch hard to find stack overflows.\n\nCurrently only available only for the STM32, SAM3/4 and SAMA5D\narchitectures.  The changes are not complex and patches for\nother architectures will be accepted.\n\nThis option requires that you are using a GCC toolchain and that\nyou also include -finstrument-functions and -ffixed-r10 in your\nCFLAGS when you compile. This addition to your CFLAGS should probably\nbe added to the definition of the CFFLAGS in your board Make.defs file.");
        }

        if (Armv7mStackcheck.Value)
        {
            Armv7mStackcheckBreakpoint = this.Config<bool>("ARMV7M_STACKCHECK_BREAKPOINT")
                .Prompt("Breakpoint on stack overflow")
                .Default(false)
                .Help("If enabled, a hard-coded breakpoint will be inserted to the stack\noverflow trap. This is useful to stop the execution of the program\nand diagnose the issue before the hardfault handler is called (and\ncontext information is lost).");
        }

        Armv7mItmsyslog = this.Config<bool>("ARMV7M_ITMSYSLOG")
            .Prompt("ITM SYSLOG support")
            .Default(false)
            .Help("Enable hooks to support ITM syslog output.  This requires additional\nMCU support in order to be used.  See arch/arm/src/armv7-m/itm_syslog.h\nfor additional initialization information.");
        if (Symbols.Armv7mItmsyslog.Value)
        {
            Symbols.SyslogRegister.Value = true;
        }

        if (Armv7mItmsyslog.Value)
        {
            Armv7mItmsyslogPort = this.Config<int>("ARMV7M_ITMSYSLOG_PORT")
                .Prompt("ITM SYSLOG Port")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("31"));

            Armv7mItmsyslogSwodiv = this.Config<int>("ARMV7M_ITMSYSLOG_SWODIV")
                .Prompt("ITM SYSLOG SWO divider")
                .Default(15)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8192"));
        }

        if (Symbols.Timer.Value)
        {
            Armv7mSystick = this.Config<bool>("ARMV7M_SYSTICK")
                .Prompt("SysTick timer driver")
                .Help("Enable SysTick timer driver.");
        }

        if (Armv7mSystick.Value)
        {
            Armv7mSystickIrqWqueue = this.Config<bool>("ARMV7M_SYSTICK_IRQ_WQUEUE")
                .Prompt("attach irq by irq_attach_wqueue")
                .Default(false);
        }

        if (Armv7mSystickIrqWqueue.Value)
        {
            Armv7mSystickIrqWqueuePriority = this.Config<int>("ARMV7M_SYSTICK_IRQ_WQUEUE_PRIORITY")
                .Prompt("SYSTICK IRQ WQUEUE PRIORITY")
                .Default(255)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"));

            Armv7mSystickIrqThreadStackSize = this.Config<int>("ARMV7M_SYSTICK_IRQ_THREAD_STACK_SIZE")
                .Prompt("SYSTICK IRQ THREAD STACK SIZE")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw);
        }
    }
}
