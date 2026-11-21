using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa;

internal sealed class XtensaMenu : Menu
{
    public enum XtensaArchitectureSelection { Esp32, Esp32s2, Esp32s3, XtensaCustom }
    public enum ToolchainSelection { Xcc, Xclang, Esp }
    public Choice<XtensaArchitectureSelection> SelectedXtensaArchitectureSelection { get; private set; } = null!;
    public Config<bool> XtensaHaveIcache { get; private set; } = null!;
    public Config<bool> XtensaHaveDcache { get; private set; } = null!;
    public Config<bool> XtensaHaveIcacheLock { get; private set; } = null!;
    public Config<bool> XtensaHaveDcacheLock { get; private set; } = null!;
    public Config<bool> XtensaHaveGeneralExceptionHooks { get; private set; } = null!;
    public Config<bool> XtensaHaveWindowExceptionHooks { get; private set; } = null!;
    public Config<bool> XtensaIcache { get; private set; } = null!;
    public Config<bool> XtensaDcache { get; private set; } = null!;
    public Config<bool> XtensaIcacheLock { get; private set; } = null!;
    public Config<bool> XtensaDcacheLock { get; private set; } = null!;
    public Config<bool> XtensaOneshot { get; private set; } = null!;
    public Config<bool> ArchFamilyLx6 { get; private set; } = null!;
    public Config<bool> ArchFamilyLx7 { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<bool> XtensaCpLazy { get; private set; } = null!;
    public Config<bool> XtensaUseOvly { get; private set; } = null!;
    public Config<Hex> XtensaCpInitset { get; private set; } = null!;
    public Config<bool> XtensaIntbacktrace { get; private set; } = null!;
    public Config<bool> XtensaImemUseSeparateHeap { get; private set; } = null!;
    public Config<Hex> XtensaImemRegionSize { get; private set; } = null!;
    public Config<bool> XtensaExtmemBss { get; private set; } = null!;
    public Config<bool> XtensaSemihostingHostfs { get; private set; } = null!;
    public Config<bool> XtensaTargetIss { get; private set; } = null!;
    public Config<bool> XtensaSemihostingHostfsCacheCoherence { get; private set; } = null!;
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;

    internal XtensaMenu()
    {
        if (Symbols.ArchXtensa.Value)
        {
            SelectedXtensaArchitectureSelection = this.Choice<XtensaArchitectureSelection>(choice =>
            {
                choice.Prompt("XTENSA architecture selection");
                choice.Default(XtensaArchitectureSelection.Esp32);

                choice.Option(XtensaArchitectureSelection.Esp32, "ARCH_CHIP_ESP32", "Espressif ESP32")
                    .Help("The ESP32 is a dual-core system from Espressif with two Harvard\narchitecture Xtensa LX6 CPUs. All embedded memory, external memory\nand peripherals are located on the data bus and/or the instruction\nbus of these CPUs. With some minor exceptions, the address mapping\nof two CPUs is symmetric, meaning they use the same addresses to\naccess the same memory.\n\nThe two CPUs are named \"PRO_CPU\" and \"APP_CPU\" (for \"protocol\" and\n\"application\"), however for most purposes the two CPUs are\ninterchangeable.");
                if (choice.Is(XtensaArchitectureSelection.Esp32))
                {
                    Symbols.ArchFamilyLx6.Value = true;
                    Symbols.XtensaHaveInterrupts.Raw = "y";
                    Symbols.ArchHaveBootloader.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveTestset.Value = true;
                    Symbols.ArchHaveTextHeap.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchMinimalVectortable.Value = true;
                    Symbols.LibcPreventStringKernel.Value = true;
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemchr.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemcmp.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemmove.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemset.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrchr.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrcmp.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrlcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrncpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrlen.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrnlen.Value = true;
                    }
                }

                choice.Option(XtensaArchitectureSelection.Esp32s2, "ARCH_CHIP_ESP32S2", "Espressif ESP32-S2")
                    .Help("ESP32-S2 is a truly secure, highly integrated, low-power, 2.4 GHz Wi-Fi\nMicrocontroller SoC supporting Wi-Fi HT40 and having 43 GPIOs.\nBased on an Xtensa single-core 32-bit LX7 processor, it can be clocked\nat up to 240 MHz.");
                if (choice.Is(XtensaArchitectureSelection.Esp32s2))
                {
                    Symbols.ArchFamilyLx7.Value = true;
                    Symbols.XtensaHaveInterrupts.Raw = "y";
                    Symbols.ArchHaveBootloader.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveTextHeap.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchMinimalVectortable.Value = true;
                    Symbols.LibcArchMemcpy.Value = true;
                    Symbols.LibcArchMemchr.Value = true;
                    Symbols.LibcArchMemcmp.Value = true;
                    Symbols.LibcArchMemmove.Value = true;
                    Symbols.LibcArchMemset.Value = true;
                    Symbols.LibcArchStrchr.Value = true;
                    Symbols.LibcArchStrcmp.Value = true;
                    Symbols.LibcArchStrcpy.Value = true;
                    Symbols.LibcArchStrlcpy.Value = true;
                    Symbols.LibcArchStrncpy.Value = true;
                    Symbols.LibcArchStrlen.Value = true;
                    Symbols.LibcArchStrnlen.Value = true;
                }

                choice.Option(XtensaArchitectureSelection.Esp32s3, "ARCH_CHIP_ESP32S3", "Espressif ESP32-S3")
                    .Help("ESP32-S3 is a dual-core Xtensa LX7 MCU, capable of running at 240 MHz.\nApart from its 512 KB of internal SRAM, it also comes with integrated 2.4 GHz,\n802.11 b/g/n Wi-Fi and Bluetooth 5 (LE) connectivity that provides long-range\nsupport.");
                if (choice.Is(XtensaArchitectureSelection.Esp32s3))
                {
                    Symbols.ArchFamilyLx7.Value = true;
                    Symbols.XtensaHaveInterrupts.Raw = "y";
                    if (!Symbols.EspressifSimpleBoot.Value)
                    {
                        Symbols.ArchHaveBootloader.Value = true;
                    }
                    Symbols.ArchHaveCopySection.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveTextHeap.Value = true;
                    Symbols.ArchHaveTextHeapSeparateDataAddress.Value = true;
                    Symbols.ArchHaveTextHeapWordAlignedRead.Value = true;
                    Symbols.ArchHaveTestset.Value = true;
                    Symbols.ArchDcache.Value = true;
                    Symbols.ArchIcache.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchMinimalVectortable.Value = true;
                    Symbols.LibcPreventStringKernel.Value = true;
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemchr.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemcmp.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemmove.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchMemset.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrchr.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrcmp.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrlcpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrncpy.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrlen.Value = true;
                    }
                    if (Symbols.BuildFlat.Value)
                    {
                        Symbols.LibcArchStrnlen.Value = true;
                    }
                }

                choice.Option(XtensaArchitectureSelection.XtensaCustom, "ARCH_CHIP_XTENSA_CUSTOM", "Custom XTENSA chip")
                    .Help("Select this option if there is no directory for the chip under arch/xtensa/src/.");
                if (choice.Is(XtensaArchitectureSelection.XtensaCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            XtensaHaveIcache = this.Config<bool>("XTENSA_HAVE_ICACHE")
                .Default(false);

            XtensaHaveDcache = this.Config<bool>("XTENSA_HAVE_DCACHE")
                .Default(false);

            XtensaHaveIcacheLock = this.Config<bool>("XTENSA_HAVE_ICACHE_LOCK")
                .Default(false);

            XtensaHaveDcacheLock = this.Config<bool>("XTENSA_HAVE_DCACHE_LOCK")
                .Default(false);

            XtensaHaveGeneralExceptionHooks = this.Config<bool>("XTENSA_HAVE_GENERAL_EXCEPTION_HOOKS")
                .Default(false);

            XtensaHaveWindowExceptionHooks = this.Config<bool>("XTENSA_HAVE_WINDOW_EXCEPTION_HOOKS")
                .Default(false);

            if (XtensaHaveIcache.Value)
            {
                XtensaIcache = this.Config<bool>("XTENSA_ICACHE")
                    .Prompt("Use I-Cache")
                    .Default(false)
                    .Help("Enable Xtensa I-Cache");
                if (Symbols.XtensaIcache.Value)
                {
                    Symbols.ArchIcache.Value = true;
                }
            }

            if (XtensaHaveDcache.Value)
            {
                XtensaDcache = this.Config<bool>("XTENSA_DCACHE")
                    .Prompt("Use D-Cache")
                    .Default(false)
                    .Help("Enable Xtensa D-Cache");
                if (Symbols.XtensaDcache.Value)
                {
                    Symbols.ArchDcache.Value = true;
                }
            }

            if (XtensaHaveIcache.Value)
            {
                if (XtensaHaveIcacheLock.Value)
                {
                    XtensaIcacheLock = this.Config<bool>("XTENSA_ICACHE_LOCK")
                        .Prompt("Use I-Cache lock & unlock feature")
                        .Default(false)
                        .Help("Enable Xtensa I-Cache lock & unlock feature");
                    if (Symbols.XtensaIcacheLock.Value)
                    {
                        Symbols.ArchIcacheLock.Value = true;
                    }
                }
            }

            if (XtensaHaveDcache.Value)
            {
                if (XtensaHaveDcacheLock.Value)
                {
                    XtensaDcacheLock = this.Config<bool>("XTENSA_DCACHE_LOCK")
                        .Prompt("Use D-Cache lock & unlock feature")
                        .Default(false)
                        .Help("Enable Xtensa D-Cache lock & unlock feature");
                    if (Symbols.XtensaDcacheLock.Value)
                    {
                        Symbols.ArchDcacheLock.Value = true;
                    }
                }
            }

            if (Symbols.Oneshot.Value)
            {
                XtensaOneshot = this.Config<bool>("XTENSA_ONESHOT")
                    .Prompt("Xtensa oneshot lower half driver")
                    .Default(false)
                    .Help("Enable Xtensa oneshot driver.");
            }

            ArchFamilyLx6 = this.Config<bool>("ARCH_FAMILY_LX6")
                .Default(false)
                .Help("Cadence\u00ae Tensilica\u00ae Xtensa\u00ae LX6 data plane processing unit (DPU).\nThe LX6 is a configurable and extensible processor core.");

            ArchFamilyLx7 = this.Config<bool>("ARCH_FAMILY_LX7")
                .Default(false)
                .Help("Cadence\u00ae Tensilica\u00ae Xtensa\u00ae LX7 data plane processing unit (DPU).\nThe LX7 is a configurable and extensible processor core.");

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("esp32", when: () => SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32))
                .Default("esp32s2", when: () => SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32s2))
                .Default("esp32s3", when: () => SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32s3));

            if (Symbols.Experimental.Value)
            {
                XtensaCpLazy = this.Config<bool>("XTENSA_CP_LAZY")
                    .Prompt("Lazy co-processor state restoration")
                    .Default(false)
                    .Help("NuttX logic saves and restores the co-processor enabled (CPENABLE)\nregister on each context switch.  This has disadvantages in that (1)\nco-processor context will be saved and restored even if the co-\nprocessor was never used, and (2) tasks must explicitly enable and\ndisable co-processors.\n\nAn alternative, \"lazy\" co-processor state restore is enabled with\nthis option.  That logic works like as follows:\n\na. CPENABLE is set to zero on each context switch, disabling all co-\n   processors.\nb. If/when the task attempts to use the disabled co-processor, an\n   exception occurs\nc. The co-processor exception handler re-enables the co-processor.");
            }

            XtensaUseOvly = this.Config<bool>("XTENSA_USE_OVLY")
                .Default(false)
                .Help("Enable code overlay support. This option is currently unsupported.");

            if (!XtensaCpLazy.Value)
            {
                XtensaCpInitset = this.Config<Hex>("XTENSA_CP_INITSET")
                    .Prompt("Default co-processor enables")
                    .Default(static () => RuleValue.From("0x0001"))
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("0xffff"))
                    .Help("Co-processors may be enabled on a thread by calling xtensa_coproc_enable()\nand disabled by calling xtensa_coproc_disable().  Some co-processors\nshould be enabled on all threads by default.  That set of co-processors\nis provided by CONFIG_XTENSA_CP_INITSET.  Each bit corresponds to one\ncoprocessor with the same bit layout as for the CPENABLE register.");
            }

            if (Symbols.SchedBacktrace.Value)
            {
                XtensaIntbacktrace = this.Config<bool>("XTENSA_INTBACKTRACE")
                    .Default(true)
                    .Help("This is selected by default if SCHED_BACKTRACE is enabled. This option\nis required even if an exception occurs during normal task execution\nbecause the exception behaves like an interrupt handler.");
            }

            XtensaImemUseSeparateHeap = this.Config<bool>("XTENSA_IMEM_USE_SEPARATE_HEAP")
                .Prompt("Use a separate heap for internal memory")
                .Default(false)
                .Help("This is a separate internal heap that's used by drivers when certain operations\nare not possible with the provided buffer(s).\nMainly, when the provided buffer comes from external RAM and a DMA or flash\noperation is going to be performed.\nThis separate heap will be part of the internal DRAM.");
            if (Symbols.XtensaImemUseSeparateHeap.Value)
            {
                Symbols.ArchHaveExtraHeaps.Value = true;
            }

            if (XtensaImemUseSeparateHeap.Value)
            {
                XtensaImemRegionSize = this.Config<Hex>("XTENSA_IMEM_REGION_SIZE")
                    .Prompt("DRAM region size for internal use")
                    .Default(static () => RuleValue.From("0x18000"));
            }

            XtensaExtmemBss = this.Config<bool>("XTENSA_EXTMEM_BSS")
                .Prompt("Allow BSS section in external memory")
                .Default(false)
                .Help("Adds a section and an attribute that allows to force variables into\nthe external memory.");

            if (Symbols.FsHostfs.Value)
            {
                XtensaSemihostingHostfs = this.Config<bool>("XTENSA_SEMIHOSTING_HOSTFS")
                    .Prompt("Semihosting HostFS")
                    .Help("Mount HostFS through semihosting.\n\nThis doesn't support some directory operations like readdir because\nof the limitations of semihosting mechanism.");
            }

            XtensaTargetIss = this.Config<bool>("XTENSA_TARGET_ISS")
                .Prompt("Target machine is Instruction Set Simulator")
                .Default(false)
                .Help("This setting determines whether the target is Cadence Instruction\nSet Simulator, which might have some special characteristics such\nas how to open a file nonblock.");

            if (XtensaSemihostingHostfs.Value)
            {
                if (Symbols.ArchDcache.Value)
                {
                    XtensaSemihostingHostfsCacheCoherence = this.Config<bool>("XTENSA_SEMIHOSTING_HOSTFS_CACHE_COHERENCE")
                        .Prompt("Cache coherence in semihosting hostfs")
                        .Help("Flush & Invalidate cache before & after sim call.");
                }
            }

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.Esp);

                choice.Option(ToolchainSelection.Xcc, "XTENSA_TOOLCHAIN_XCC", "Xtensa Toolchain use GCC as front end");
                if (choice.Is(ToolchainSelection.Xcc))
                {
                    Symbols.ArchToolchainGcc.Value = true;
                }

                choice.Option(ToolchainSelection.Xclang, "XTENSA_TOOLCHAIN_XCLANG", "Xtensa Toolchain use CLANG as front end");
                if (choice.Is(ToolchainSelection.Xclang))
                {
                    Symbols.ArchToolchainClang.Value = true;
                }

                choice.Option(ToolchainSelection.Esp, "XTENSA_TOOLCHAIN_ESP", "ESP toolchain for xtensa");
                if (choice.Is(ToolchainSelection.Esp))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }
            });

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Lx6.Lx6Menu>();

            if (SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32.Esp32Menu>();
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Lx7.Lx7Menu>();

            if (SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32s2))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s2.Esp32s2Menu>();
            }

            if (SelectedXtensaArchitectureSelection.Is(XtensaArchitectureSelection.Esp32s3))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s3.Esp32s3Menu>();
            }
        }
    }
}
