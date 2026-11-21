using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Ceva;

internal sealed class CevaMenu : Menu
{
    public Config<bool> ArchXc5 { get; private set; } = null!;
    public Config<bool> ArchXm6 { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<int> ArchItcmSize { get; private set; } = null!;
    public Config<int> ArchDtcmSize { get; private set; } = null!;
    public Config<bool> CevaIcache { get; private set; } = null!;
    public Config<bool> CevaDcache { get; private set; } = null!;
    public Config<int> ArchNrFpus { get; private set; } = null!;
    public Config<bool> ArchMpu { get; private set; } = null!;
    public Config<bool> ArchHaveVintc { get; private set; } = null!;
    public Config<int> ArchHardfaultIrq { get; private set; } = null!;
    public Config<int> ArchNrMemory { get; private set; } = null!;
    public Config<int> ArchNrUserMemory { get; private set; } = null!;
    public Config<int> ArchDefaultHeap { get; private set; } = null!;
    public Config<int> ArchUserDefaultHeap { get; private set; } = null!;
    public Config<int> ArchStackHeap { get; private set; } = null!;
    public Config<int> ArchKernelStackHeap { get; private set; } = null!;
    public Config<int> ArchRtlMajor { get; private set; } = null!;
    public Config<int> ArchRtlMinor { get; private set; } = null!;
    public Config<int> ArchRtlRevision { get; private set; } = null!;
    public Config<bool> ArchHaveHardfaultDebug { get; private set; } = null!;
    public Config<bool> DebugHardfault { get; private set; } = null!;

    internal CevaMenu()
    {
        if (Symbols.ArchCeva.Raw)
        {
            this.Comment("CEVA Options");

            ArchXc5 = this.Config<bool>("ARCH_XC5")
                .Default(false)
                .Help("CEVA-XC5 is a licensable DSP and memory subsystem (MSS) platform\ndesigned for advanced wireless communication, with low power and\nflexible architecture support for both legacy and next-generation\nwireless standards.");

            ArchXm6 = this.Config<bool>("ARCH_XM6")
                .Default(false)
                .Help("CEVA-XM6 is a licensable DSP and memory subsystem (MSS) platform\ntargeted for high-performance computer vision and image-processing\napplications that provide very high processing power while\nmaintaining a small footprint and low power consumption.");
            if (Symbols.ArchXm6.Value)
            {
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveMulticpu.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("xc5", when: () => ArchXc5.Value)
                .Default("xm6", when: () => ArchXm6.Value);

            ArchItcmSize = this.Config<int>("ARCH_ITCM_SIZE")
                .Prompt("ITCM Size");

            ArchDtcmSize = this.Config<int>("ARCH_DTCM_SIZE")
                .Prompt("DTCM Size");

            CevaIcache = this.Config<bool>("CEVA_ICACHE")
                .Prompt("Use I-Cache")
                .Default(false);
            if (Symbols.CevaIcache.Value)
            {
                Symbols.ArchIcache.Value = true;
            }

            CevaDcache = this.Config<bool>("CEVA_DCACHE")
                .Prompt("Use D-Cache")
                .Default(false);
            if (Symbols.CevaDcache.Value)
            {
                Symbols.ArchDcache.Value = true;
            }

            if (Symbols.ArchHaveFpu.Value)
            {
                ArchNrFpus = this.Config<int>("ARCH_NR_FPUS")
                    .Prompt("FPU Number")
                    .Default(1)
                    .Help("Built-in support for the number of Floating Point Unit.\nCheck your chip specifications first; not all CEVA chips\nsupport the FPU.");
            }

            if (Symbols.ArchHaveMpu.Value)
            {
                ArchMpu = this.Config<bool>("ARCH_MPU")
                    .Prompt("MPU support")
                    .Default(false)
                    .Help("Built-in support for the CEVA Memory Protection Unit (MPU).\nAlso used to configure the cache and memory attribute.");
                if (Symbols.ArchMpu.Value)
                {
                    Symbols.ArchUseMpu.Value = true;
                }
            }

            ArchHaveVintc = this.Config<bool>("ARCH_HAVE_VINTC")
                .Default(false);

            ArchHardfaultIrq = this.Config<int>("ARCH_HARDFAULT_IRQ")
                .Prompt("Hard Fault IRQ Number")
                .Default(-1);

            ArchNrMemory = this.Config<int>("ARCH_NR_MEMORY")
                .Prompt("Memory Block Number")
                .Default(1);

            if (Symbols.BuildProtected.Value)
            {
                ArchNrUserMemory = this.Config<int>("ARCH_NR_USER_MEMORY")
                    .Prompt("User Memory Block Number")
                    .Default(1);
            }

            ArchDefaultHeap = this.Config<int>("ARCH_DEFAULT_HEAP")
                .Prompt("Default Heap Index")
                .Default(0);

            if (Symbols.BuildProtected.Value)
            {
                ArchUserDefaultHeap = this.Config<int>("ARCH_USER_DEFAULT_HEAP")
                    .Prompt("User Default Heap Index")
                    .Default(0);
            }

            ArchStackHeap = this.Config<int>("ARCH_STACK_HEAP")
                .Prompt("Stack Heap Index")
                .Default(0);

            if (Symbols.MmKernelHeap.Value)
            {
                ArchKernelStackHeap = this.Config<int>("ARCH_KERNEL_STACK_HEAP")
                    .Prompt("Kernel Stack Heap Index")
                    .Default(0);
            }

            ArchRtlMajor = this.Config<int>("ARCH_RTL_MAJOR")
                .Prompt("RTL Version Major Number");

            ArchRtlMinor = this.Config<int>("ARCH_RTL_MINOR")
                .Prompt("RTL Version Minor Number");

            ArchRtlRevision = this.Config<int>("ARCH_RTL_REVISION")
                .Prompt("RTL Version Revision Number");

            ArchHaveHardfaultDebug = this.Config<bool>("ARCH_HAVE_HARDFAULT_DEBUG")
                .Default(false);

            if (ArchHaveHardfaultDebug.Value && Symbols.DebugAlert.Value)
            {
                DebugHardfault = this.Config<bool>("DEBUG_HARDFAULT")
                    .Prompt("Verbose Hard-Fault Debug")
                    .Default(false)
                    .Help("Enables verbose debug output when a hard fault occurs.  This verbose\noutput is sometimes helpful when debugging difficult hard fault problems,\nbut may be more than you typically want to see.");
            }

            if (ArchXc5.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Ceva.Src.Xc5.Xc5Menu>();
            }

            if (ArchXm6.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Ceva.Src.Xm6.Xm6Menu>();
            }
        }
    }
}
