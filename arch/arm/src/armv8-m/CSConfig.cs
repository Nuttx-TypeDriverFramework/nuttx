using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv8M;

internal sealed class Armv8MMenu : Menu
{
    public enum SelectTheStackProtectionSchema { StackcheckNone, Stackcheck, StackcheckHardware }
    public Config<bool> Armv8mHaveIcache { get; private set; } = null!;
    public Config<bool> Armv8mHaveDcache { get; private set; } = null!;
    public Config<bool> Armv8mIcache { get; private set; } = null!;
    public Config<bool> Armv8mDcache { get; private set; } = null!;
    public Config<bool> Armv8mDcacheWritethrough { get; private set; } = null!;
    public Config<bool> Armv8mHaveItcm { get; private set; } = null!;
    public Config<bool> Armv8mHaveDtcm { get; private set; } = null!;
    public Config<bool> Armv8mItcm { get; private set; } = null!;
    public Config<bool> Armv8mDtcm { get; private set; } = null!;
    public Config<bool> Armv8mTarget2Prel { get; private set; } = null!;
    public Choice<SelectTheStackProtectionSchema> SelectedSelectTheStackProtectionSchema { get; private set; } = null!;
    public Config<bool> Armv8mStackcheckBreakpoint { get; private set; } = null!;
    public Config<bool> Armv8mItmsyslog { get; private set; } = null!;
    public Config<int> Armv8mItmsyslogPort { get; private set; } = null!;
    public Config<int> Armv8mItmsyslogSwodiv { get; private set; } = null!;
    public Config<bool> Armv8mSystick { get; private set; } = null!;
    public Config<bool> Armv8mTrustzoneHybrid { get; private set; } = null!;
    public Config<Hex> Armv8mTrustzoneCpuBitmask { get; private set; } = null!;
    public Config<bool> Armv8mCmse { get; private set; } = null!;

    internal Armv8MMenu()
    {
        this.Comment("ARMv8-M Configuration Options");

        Armv8mHaveIcache = this.Config<bool>("ARMV8M_HAVE_ICACHE")
            .Default(false);

        Armv8mHaveDcache = this.Config<bool>("ARMV8M_HAVE_DCACHE")
            .Default(false);

        if (Armv8mHaveIcache.Value)
        {
            Armv8mIcache = this.Config<bool>("ARMV8M_ICACHE")
                .Prompt("Use I-Cache")
                .Default(false);
            if (Symbols.Armv8mIcache.Value)
            {
                Symbols.ArchIcache.Value = true;
            }
        }

        if (Armv8mHaveDcache.Value)
        {
            Armv8mDcache = this.Config<bool>("ARMV8M_DCACHE")
                .Prompt("Use D-Cache")
                .Default(false);
            if (Symbols.Armv8mDcache.Value)
            {
                Symbols.ArchDcache.Value = true;
            }
        }

        if (Armv8mDcache.Value)
        {
            Armv8mDcacheWritethrough = this.Config<bool>("ARMV8M_DCACHE_WRITETHROUGH")
                .Prompt("D-Cache Write-Through")
                .Default(false);
        }

        Armv8mHaveItcm = this.Config<bool>("ARMV8M_HAVE_ITCM")
            .Default(false);

        Armv8mHaveDtcm = this.Config<bool>("ARMV8M_HAVE_DTCM")
            .Default(false);

        if (Armv8mHaveItcm.Value)
        {
            Armv8mItcm = this.Config<bool>("ARMV8M_ITCM")
                .Prompt("Use ITCM")
                .Default(false);
        }

        if (Armv8mHaveDtcm.Value)
        {
            Armv8mDtcm = this.Config<bool>("ARMV8M_DTCM")
                .Prompt("Use DTCM")
                .Default(false);
        }

        if (Symbols.LibcArchElf.Value)
        {
            Armv8mTarget2Prel = this.Config<bool>("ARMV8M_TARGET2_PREL")
                .Prompt("R_ARM_TARGET2 is PC relative")
                .Default(static () => Symbols.CxxException.Value)
                .Help("Perform a PC relative relocation for relocation type R_ARM_TARGET2");
        }

        SelectedSelectTheStackProtectionSchema = this.Choice<SelectTheStackProtectionSchema>(choice =>
        {
            choice.Prompt("Select the stack protection Schema");
            choice.Default(SelectTheStackProtectionSchema.StackcheckHardware, when: static () => Symbols.DebugFeatures.Value);
            choice.Default(SelectTheStackProtectionSchema.StackcheckNone);

            choice.Option(SelectTheStackProtectionSchema.StackcheckNone, "ARMV8M_STACKCHECK_NONE", "Do not check for stack overflow");

            choice.Option(SelectTheStackProtectionSchema.Stackcheck, "ARMV8M_STACKCHECK", "Check for stack overflow on each function call")
                .Help("This check uses R10 to check for a stack overflow within each\nfunction call. This has performances and code size impacts, but it\nwill be able to catch hard to find stack overflows.\n\nCurrently only available only for the STM32, SAM3/4 and SAMA5D\narchitectures.  The changes are not complex and patches for\nother architectures will be accepted.\n\nThis option requires that you are using a GCC toolchain and that\nyou also include -finstrument-functions in your CFLAGS when you\ncompile.  This addition to your CFLAGS should probably be added\nto the definition of the CFFLAGS in your board Make.defs file.");

            choice.Option(SelectTheStackProtectionSchema.StackcheckHardware, "ARMV8M_STACKCHECK_HARDWARE", "Check for stack overflow by stack pointer limit register")
                .Help("This option signifies the CPU has the MSPLIM, PSPLIM registers.\n\nThe stack pointer limit registers, MSPLIM, PSPLIM, limit the\nextend to which the Main and Process Stack Pointers, respectively,\ncan descend. MSPLIM, PSPLIM are always present in ARMv8-M\nMCUs that implement the ARMv8-M Main Extension (Mainline).\n\nIn an ARMv8-M Mainline implementation with the Security Extension\nthe MSPLIM, PSPLIM registers have additional Secure instances.\nIn an ARMv8-M Baseline implementation with the Security Extension\nthe MSPLIM, PSPLIM registers have only Secure instances.");
        });

        if (SelectedSelectTheStackProtectionSchema.Is(SelectTheStackProtectionSchema.Stackcheck))
        {
            Armv8mStackcheckBreakpoint = this.Config<bool>("ARMV8M_STACKCHECK_BREAKPOINT")
                .Prompt("Breakpoint on stack overflow")
                .Default(false)
                .Help("If enabled, a hard-coded breakpoint will be inserted to the stack\noverflow trap. This is useful to stop the execution of the program\nand diagnose the issue before the hardfault handler is called (and\ncontext information is lost).");
        }

        Armv8mItmsyslog = this.Config<bool>("ARMV8M_ITMSYSLOG")
            .Prompt("ITM SYSLOG support")
            .Default(false)
            .Help("Enable hooks to support ITM syslog output.  This requires additional\nMCU support in order to be used.  See arch/arm/src/armv8-m/itm_syslog.h\nfor additional initialization information.");
        if (Symbols.Armv8mItmsyslog.Value)
        {
            Symbols.SyslogRegister.Value = true;
        }

        if (Armv8mItmsyslog.Value)
        {
            Armv8mItmsyslogPort = this.Config<int>("ARMV8M_ITMSYSLOG_PORT")
                .Prompt("ITM SYSLOG Port")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("31"));

            Armv8mItmsyslogSwodiv = this.Config<int>("ARMV8M_ITMSYSLOG_SWODIV")
                .Prompt("ITM SYSLOG SWO divider")
                .Default(15)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8192"));
        }

        if (Symbols.Timer.Value)
        {
            Armv8mSystick = this.Config<bool>("ARMV8M_SYSTICK")
                .Prompt("SysTick timer driver")
                .Help("Enable SysTick timer driver.");
        }

        if (Symbols.Smp.Value)
        {
            Armv8mTrustzoneHybrid = this.Config<bool>("ARMV8M_TRUSTZONE_HYBRID")
                .Prompt("Hybrid with secure and non-secure.")
                .Default(false)
                .Help("Enable the hybrid with secure and non-secure domain.\nIn SMP mode, you can enable this configuration when one\ncore supports secure and the other does not.");
        }

        if (Armv8mTrustzoneHybrid.Value)
        {
            Armv8mTrustzoneCpuBitmask = this.Config<Hex>("ARMV8M_TRUSTZONE_CPU_BITMASK")
                .Prompt("Security support bitmap for multicore.")
                .Default(static () => RuleValue.From("0"))
                .Help("Set Security bitmap for multicore, bit 0 means core 0.");
        }

        Armv8mCmse = this.Config<bool>("ARMV8M_CMSE")
            .Prompt("ARMv8-M Security Extensions")
            .Help("Enable ARMv8-M Security Extensions.");
    }
}
