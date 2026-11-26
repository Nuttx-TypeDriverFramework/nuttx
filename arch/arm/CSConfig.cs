using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm;

internal sealed class ArmMenu : Menu
{
    public enum ArmToolchainSelection { Iar, Buildroot, BuildrootOabi, GnuEabi, GnuOabi, Clang, Armclang, Ghs }
    public enum ChooseArmUnwinder { FramePointer, StackPointer, Arm }
    public Choice<ArmToolchainSelection> SelectedArmToolchainSelection { get; private set; } = null!;
    public Config<bool> ArchArm7tdmi { get; private set; } = null!;
    public Config<bool> ArchArm920t { get; private set; } = null!;
    public Config<bool> ArchArm926ejs { get; private set; } = null!;
    public Config<bool> ArchArm1136j { get; private set; } = null!;
    public Config<bool> ArchArm1156t2 { get; private set; } = null!;
    public Config<bool> ArchArm1176jz { get; private set; } = null!;
    public Config<bool> ArchArmv6m { get; private set; } = null!;
    public Config<bool> ArchCortexm0 { get; private set; } = null!;
    public Config<bool> ArchArmv7m { get; private set; } = null!;
    public Config<bool> ArchCortexm3 { get; private set; } = null!;
    public Config<bool> ArchCortexm4 { get; private set; } = null!;
    public Config<bool> ArchCortexm7 { get; private set; } = null!;
    public Config<bool> ArchArmv7a { get; private set; } = null!;
    public Config<bool> ArchCortexa5 { get; private set; } = null!;
    public Config<bool> ArchCortexa7 { get; private set; } = null!;
    public Config<bool> ArchCortexa8 { get; private set; } = null!;
    public Config<bool> ArchCortexa9 { get; private set; } = null!;
    public Config<bool> ArchArmv7r { get; private set; } = null!;
    public Config<bool> ArchCortexr4 { get; private set; } = null!;
    public Config<bool> ArchCortexr5 { get; private set; } = null!;
    public Config<bool> ArchCortexr7 { get; private set; } = null!;
    public Config<bool> ArchCortexr52 { get; private set; } = null!;
    public Config<bool> ArchArmv8m { get; private set; } = null!;
    public Config<bool> ArchCortexm23 { get; private set; } = null!;
    public Config<bool> ArchCortexm33 { get; private set; } = null!;
    public Config<bool> ArchCortexm35p { get; private set; } = null!;
    public Config<bool> ArchCortexm55 { get; private set; } = null!;
    public Config<bool> ArchCortexm85 { get; private set; } = null!;
    public Config<bool> ArchArmv8r { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<bool> ArmThumb { get; private set; } = null!;
    public Config<bool> ArmHaveWfeSev { get; private set; } = null!;
    public Config<bool> ArmHaveDpfpu32 { get; private set; } = null!;
    public Config<bool> ArmHaveNeon { get; private set; } = null!;
    public Config<bool> ArmHaveDsp { get; private set; } = null!;
    public Config<bool> ArmHaveMve { get; private set; } = null!;
    public Config<bool> ArmHavePacbti { get; private set; } = null!;
    public Config<bool> ArmFpuAbiSoft { get; private set; } = null!;
    public Config<bool> ArmDpfpu32 { get; private set; } = null!;
    public Config<bool> ArmNeon { get; private set; } = null!;
    public Config<bool> ArmDsp { get; private set; } = null!;
    public Config<bool> ArmPacbti { get; private set; } = null!;
    public Config<bool> ArmHaveMpuUnified { get; private set; } = null!;
    public Config<bool> ArmHaveMpcore { get; private set; } = null!;
    public Config<bool> ArmMpu { get; private set; } = null!;
    public Config<int> ArmMpuNregions { get; private set; } = null!;
    public Config<bool> ArmMpuReset { get; private set; } = null!;
    public Config<bool> ArmMpuEarlyReset { get; private set; } = null!;
    public Config<bool> ArmCoredumpRegion { get; private set; } = null!;
    public Config<bool> ArchHaveLowvectors { get; private set; } = null!;
    public Config<bool> ArchLowvectors { get; private set; } = null!;
    public Config<bool> ArchRompgtable { get; private set; } = null!;
    public Config<bool> ArchHaveHardfaultDebug { get; private set; } = null!;
    public Config<bool> DebugHardfaultAlert { get; private set; } = null!;
    public Config<bool> DebugHardfaultInfo { get; private set; } = null!;
    public Config<bool> ArchHaveMemfaultDebug { get; private set; } = null!;
    public Config<bool> DebugMemfault { get; private set; } = null!;
    public Config<bool> ArchHaveBusfaultDebug { get; private set; } = null!;
    public Config<bool> DebugBusfault { get; private set; } = null!;
    public Config<bool> ArchHaveUsagefaultDebug { get; private set; } = null!;
    public Config<bool> DebugUsagefault { get; private set; } = null!;
    public Config<bool> ArchHaveSecurefaultDebug { get; private set; } = null!;
    public Config<bool> DebugSecurefault { get; private set; } = null!;
    public Choice<ChooseArmUnwinder> SelectedChooseArmUnwinder { get; private set; } = null!;

    internal ArmMenu()
    {
        if (Symbols.ArchArm.Value)
        {
            this.Comment("ARM Options");

            SelectedArmToolchainSelection = this.Choice<ArmToolchainSelection>(choice =>
            {
                choice.Prompt("ARM Toolchain Selection");
                choice.Default(ArmToolchainSelection.GnuEabi);

                choice.Option(ArmToolchainSelection.Iar, "ARM_TOOLCHAIN_IAR", "IAR ANSI C/C++ toolchain");
                if (choice.Is(ArmToolchainSelection.Iar))
                {
                    if (Symbols.WindowsCygwin.Value)
                    {
                        Symbols.CygwinWintool.Value = true;
                    }
                }

                if (!Symbols.WindowsNative.Value)
                {
                    choice.Option(ArmToolchainSelection.Buildroot, "ARM_TOOLCHAIN_BUILDROOT", "Buildroot (Cygwin or Linux)");
                    if (choice.Is(ArmToolchainSelection.Buildroot))
                    {
                        Symbols.ArchToolchainGcc.Value = true;
                    }
                }

                if (!Symbols.WindowsNative.Value)
                {
                    choice.Option(ArmToolchainSelection.BuildrootOabi, "ARM_TOOLCHAIN_BUILDROOT_OABI", "OABI (vs EABI)")
                        .Help("Most of the older buildroot toolchains are OABI");
                    if (choice.Is(ArmToolchainSelection.BuildrootOabi))
                    {
                        Symbols.ArchToolchainGcc.Value = true;
                    }
                }

                choice.Option(ArmToolchainSelection.GnuEabi, "ARM_TOOLCHAIN_GNU_EABI", "Generic GNU EABI toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)");
                if (choice.Is(ArmToolchainSelection.GnuEabi))
                {
                    Symbols.ArchToolchainGcc.Value = true;
                }

                choice.Option(ArmToolchainSelection.GnuOabi, "ARM_TOOLCHAIN_GNU_OABI", "Generic GNU OABI toolchain")
                    .Help("This option should work for any GNU toolchain.");
                if (choice.Is(ArmToolchainSelection.GnuOabi))
                {
                    Symbols.ArchToolchainGcc.Value = true;
                }

                if (!Symbols.LibmToolchain.Value)
                {
                    choice.Option(ArmToolchainSelection.Clang, "ARM_TOOLCHAIN_CLANG", "LLVM Clang toolchain");
                    if (choice.Is(ArmToolchainSelection.Clang))
                    {
                        Symbols.ArchToolchainClang.Value = true;
                    }
                }

                choice.Option(ArmToolchainSelection.Armclang, "ARM_TOOLCHAIN_ARMCLANG", "ARM Compiler Clang toolchain");
                if (choice.Is(ArmToolchainSelection.Armclang))
                {
                    Symbols.ArchToolchainArmclang.Value = true;
                }

                choice.Option(ArmToolchainSelection.Ghs, "ARM_TOOLCHAIN_GHS", "ARM Compiler Green Hills Software toolchain");
                if (choice.Is(ArmToolchainSelection.Ghs))
                {
                    Symbols.ArchToolchainGhs.Value = true;
                }
            });

            ArchArm7tdmi = this.Config<bool>("ARCH_ARM7TDMI")
                .Default(false)
                .Help("The Arm7TDMI-S is an excellent workhorse processor capable of a wide\narray of applications. Traditionally used in mobile handsets, the\nprocessor is now broadly in many non-mobile applications.");
            if (Symbols.ArchArm7tdmi.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
            }

            ArchArm920t = this.Config<bool>("ARCH_ARM920T")
                .Default(false)
                .Help("The ARM9 processor family is built around the ARM9TDMI processor and\nincorporates the 16-bit Thumb instruction set. The ARM9 Thumb family\nincludes the ARM920T and ARM922T cached processor macrocells:\n\n- Dual 16k caches for applications running Symbian OS, Palm OS,\n  Linux and Windows CE,\n- Dual 8k caches for applications running Symbian OS, Palm OS, Linux\n  and Windows CE Applications");
            if (Symbols.ArchArm920t.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
            }

            ArchArm926ejs = this.Config<bool>("ARCH_ARM926EJS")
                .Default(false)
                .Help("Arm926EJ-S is the entry point processor capable of supporting full\nOperating Systems including Linux, WindowsCE, and Symbian.\n\nThe ARM9E processor family enables single processor solutions for\nmicrocontroller, DSP and Java applications. The ARM9E family of\nproducts are DSP-enhanced 32-bit RISC processors, for applications\nrequiring a mix of DSP and microcontroller performance. The family\nincludes the ARM926EJ-S, ARM946E-S, ARM966E-S, and ARM968E-S\nprocessor macrocells. They include signal processing extensions to\nenhance 16-bit fixed point performance using a single-cycle 32 x 16\nmultiply-accumulate (MAC) unit, and implement the 16-bit Thumb\ninstruction set. The ARM926EJ-S processor also includes ARM Jazelle\ntechnology which enables the direct execution of Java bytecodes in\nhardware.");
            if (Symbols.ArchArm926ejs.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
            }

            ArchArm1136j = this.Config<bool>("ARCH_ARM1136J")
                .Default(false)
                .Help("Arm1136J(F)-S is very similar to Arm926EJ-S, but includes an\nextended pipeline, basic SIMD (Single Instruction Multiple Data)\ninstructions, and improved frequency and performance.");
            if (Symbols.ArchArm1136j.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
            }

            ArchArm1156t2 = this.Config<bool>("ARCH_ARM1156T2")
                .Default(false)
                .Help("Arm1156T2(F)-S is the highest-performance processor in the real-time\nClassic Arm family.");
            if (Symbols.ArchArm1156t2.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
            }

            ArchArm1176jz = this.Config<bool>("ARCH_ARM1176JZ")
                .Default(false)
                .Help("Arm1176JZ(F)-S is the highest-performance single-core processor in\nthe Classic Arm family. It also introduced TrustZone technology to\nenable secure execution outside of the reach of malicious code.");
            if (Symbols.ArchArm1176jz.Value)
            {
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
            }

            ArchArmv6m = this.Config<bool>("ARCH_ARMV6M")
                .Default(false);
            if (Symbols.ArchArmv6m.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
            }

            ArchCortexm0 = this.Config<bool>("ARCH_CORTEXM0")
                .Default(false);
            if (Symbols.ArchCortexm0.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv6m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
            }

            ArchArmv7m = this.Config<bool>("ARCH_ARMV7M")
                .Default(false);
            if (Symbols.ArchArmv7m.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
            }

            ArchCortexm3 = this.Config<bool>("ARCH_CORTEXM3")
                .Default(false);
            if (Symbols.ArchCortexm3.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv7m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
            }

            ArchCortexm4 = this.Config<bool>("ARCH_CORTEXM4")
                .Default(false);
            if (Symbols.ArchCortexm4.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv7m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
            }

            ArchCortexm7 = this.Config<bool>("ARCH_CORTEXM7")
                .Default(false);
            if (Symbols.ArchCortexm7.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv7m.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
            }

            ArchArmv7a = this.Config<bool>("ARCH_ARMV7A")
                .Default(false);
            if (Symbols.ArchArmv7a.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.ArmHaveWfeSev.Value = true;
            }

            ArchCortexa5 = this.Config<bool>("ARCH_CORTEXA5")
                .Default(false);
            if (Symbols.ArchCortexa5.Value)
            {
                Symbols.ArchArmv7a.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArmHaveMpcore.Value = true;
            }

            ArchCortexa7 = this.Config<bool>("ARCH_CORTEXA7")
                .Default(false);
            if (Symbols.ArchCortexa7.Value)
            {
                Symbols.ArchArmv7a.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArmHaveMpcore.Value = true;
            }

            ArchCortexa8 = this.Config<bool>("ARCH_CORTEXA8")
                .Default(false);
            if (Symbols.ArchCortexa8.Value)
            {
                Symbols.ArchArmv7a.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchCortexa9 = this.Config<bool>("ARCH_CORTEXA9")
                .Default(false);
            if (Symbols.ArchCortexa9.Value)
            {
                Symbols.ArchArmv7a.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchUseMmu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArmHaveMpcore.Value = true;
            }

            ArchArmv7r = this.Config<bool>("ARCH_ARMV7R")
                .Default(false);
            if (Symbols.ArchArmv7r.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.ArchHavePerfEventsUserAccess.Value = true;
            }

            ArchCortexr4 = this.Config<bool>("ARCH_CORTEXR4")
                .Default(false);
            if (Symbols.ArchCortexr4.Value)
            {
                Symbols.ArchArmv7r.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchCortexr5 = this.Config<bool>("ARCH_CORTEXR5")
                .Default(false);
            if (Symbols.ArchCortexr5.Value)
            {
                Symbols.ArchArmv7r.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchCortexr7 = this.Config<bool>("ARCH_CORTEXR7")
                .Default(false);
            if (Symbols.ArchCortexr7.Value)
            {
                Symbols.ArchArmv7r.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchCortexr52 = this.Config<bool>("ARCH_CORTEXR52")
                .Default(false);
            if (Symbols.ArchCortexr52.Value)
            {
                Symbols.ArchArmv8r.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchArmv8m = this.Config<bool>("ARCH_ARMV8M")
                .Default(false);
            if (Symbols.ArchArmv8m.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
            }

            ArchCortexm23 = this.Config<bool>("ARCH_CORTEXM23")
                .Default(false);
            if (Symbols.ArchCortexm23.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv8m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
            }

            ArchCortexm33 = this.Config<bool>("ARCH_CORTEXM33")
                .Default(false);
            if (Symbols.ArchCortexm33.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv8m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
                if (Symbols.ArchTrustzoneSecure.Value)
                {
                    Symbols.ArchHaveSecurefaultDebug.Value = true;
                }
            }

            ArchCortexm35p = this.Config<bool>("ARCH_CORTEXM35P")
                .Default(false);
            if (Symbols.ArchCortexm35p.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv8m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
                if (Symbols.ArchTrustzoneSecure.Value)
                {
                    Symbols.ArchHaveSecurefaultDebug.Value = true;
                }
            }

            ArchCortexm55 = this.Config<bool>("ARCH_CORTEXM55")
                .Default(false);
            if (Symbols.ArchCortexm55.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv8m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
                if (Symbols.ArchTrustzoneSecure.Value)
                {
                    Symbols.ArchHaveSecurefaultDebug.Value = true;
                }
            }

            ArchCortexm85 = this.Config<bool>("ARCH_CORTEXM85")
                .Default(false);
            if (Symbols.ArchCortexm85.Value)
            {
                Symbols.ArmThumb.Value = true;
                Symbols.ArchArmv8m.Value = true;
                Symbols.ArchHaveIrqprio.Value = true;
                Symbols.ArchHaveIrqtrigger.Value = true;
                Symbols.ArchHaveRamvectors.Value = true;
                Symbols.ArchHaveHipriInterrupt.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveHardfaultDebug.Value = true;
                Symbols.ArchHaveMemfaultDebug.Value = true;
                Symbols.ArchHaveBusfaultDebug.Value = true;
                Symbols.ArchHaveUsagefaultDebug.Value = true;
                if (Symbols.ArchTrustzoneSecure.Value)
                {
                    Symbols.ArchHaveSecurefaultDebug.Value = true;
                }
            }

            ArchArmv8r = this.Config<bool>("ARCH_ARMV8R")
                .Default(false);
            if (Symbols.ArchArmv8r.Value)
            {
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("arm", when: () => ArchArm7tdmi.Value || ArchArm920t.Value || ArchArm926ejs.Value || ArchArm1136j.Value || ArchArm1156t2.Value || ArchArm1176jz.Value)
                .Default("armv6-m", when: () => ArchArmv6m.Value)
                .Default("armv7-a", when: () => ArchArmv7a.Value)
                .Default("armv7-m", when: () => ArchArmv7m.Value)
                .Default("armv7-r", when: () => ArchArmv7r.Value)
                .Default("armv8-m", when: () => ArchArmv8m.Value)
                .Default("armv8-r", when: () => ArchArmv8r.Value);

            ArchChip = this.Config<string>("ARCH_CHIP");

            ArmThumb = this.Config<bool>("ARM_THUMB")
                .Prompt("Thumb Mode")
                .Default(false);

            ArmHaveWfeSev = this.Config<bool>("ARM_HAVE_WFE_SEV")
                .Default(false)
                .Help("Use WFE and SEV instructions for spinlock to reduce power consumption");

            ArmHaveDpfpu32 = this.Config<bool>("ARM_HAVE_DPFPU32")
                .Default(false)
                .Help("FPU implemented in the VFPv[3|4]-D32 format that supports\n32 double-precision floating-point registers.");
            if (Symbols.ArmHaveDpfpu32.Value)
            {
                Symbols.ArchHaveDpfpu.Value = true;
            }

            ArmHaveNeon = this.Config<bool>("ARM_HAVE_NEON")
                .Default(false)
                .Help("Decide whether support NEON instruction");
            if (Symbols.ArmHaveNeon.Value)
            {
                Symbols.ArmHaveDpfpu32.Value = true;
            }

            ArmHaveDsp = this.Config<bool>("ARM_HAVE_DSP")
                .Default(false)
                .Help("Decide whether support DSP instruction");

            ArmHaveMve = this.Config<bool>("ARM_HAVE_MVE")
                .Default(false)
                .Help("Decide whether support MVE instruction");

            ArmHavePacbti = this.Config<bool>("ARM_HAVE_PACBTI")
                .Default(false)
                .Help("Decide whether support PACBTI(Pointer Authentication and Branch Target Identification) Extension");

            if (Symbols.ArchHaveFpu.Value)
            {
                ArmFpuAbiSoft = this.Config<bool>("ARM_FPU_ABI_SOFT")
                    .Prompt("Soft Float ABI")
                    .Default(false)
                    .Help("Pass float value via integer register (-mfloat-abi=softfp)");
            }

            if (Symbols.ArchDpfpu.Value && ArmHaveDpfpu32.Value)
            {
                ArmDpfpu32 = this.Config<bool>("ARM_DPFPU32")
                    .Prompt("FPU with 32 double-precision register")
                    .Default(true);
            }

            if (ArmHaveNeon.Value && ArmDpfpu32.Value)
            {
                ArmNeon = this.Config<bool>("ARM_NEON")
                    .Prompt("Advanced SIMD (NEON) Extension")
                    .Default(true);
            }

            if (ArmHaveDsp.Value)
            {
                ArmDsp = this.Config<bool>("ARM_DSP")
                    .Prompt("Advanced DSP Extension")
                    .Default(true)
                    .Help("Enables DSP Extension");
            }

            if (ArmHavePacbti.Value)
            {
                ArmPacbti = this.Config<bool>("ARM_PACBTI")
                    .Prompt("Advanced PACBTI Extension")
                    .Default(true)
                    .Help("Enables PACBTI(Pointer Authentication and Branch Target Identification) Extension");
            }

            ArmHaveMpuUnified = this.Config<bool>("ARM_HAVE_MPU_UNIFIED")
                .Default(false)
                .Help("Automatically selected to indicate that the CPU supports a\nunified MPU for both instruction and data addresses.");

            ArmHaveMpcore = this.Config<bool>("ARM_HAVE_MPCORE")
                .Default(false)
                .Help("Decide whether support MPCore extension");

            if (Symbols.ArchHaveMpu.Value)
            {
                ArmMpu = this.Config<bool>("ARM_MPU")
                    .Prompt("MPU support")
                    .Default(false)
                    .Help("Build in support for the ARM Cortex-M3/4/7 Memory Protection Unit (MPU).\nCheck your chip specifications first; not all Cortex-M3/4/7 chips\nsupport the MPU.");
                if (Symbols.ArmMpu.Value)
                {
                    Symbols.ArchUseMpu.Value = true;
                }
            }

            if (ArmMpu.Value)
            {
                ArmMpuNregions = this.Config<int>("ARM_MPU_NREGIONS")
                    .Prompt("Number of MPU regions")
                    .Default(16, when: () => ArchCortexm7.Value)
                    .Default(8, when: () => !ArchCortexm7.Value)
                    .Help("This is the number of protection regions supported by the MPU.");
            }

            if (ArmMpu.Value)
            {
                ArmMpuReset = this.Config<bool>("ARM_MPU_RESET")
                    .Prompt("MPU Reset before MPU initialization")
                    .Default(false)
                    .Help("Configures the MPU initialization sequence to disable the MPU\nbefore configuring it.\n\nThis may be needed in a system with a bootloader that has\nconfigured the MPU prior to running NuttX. This may be all that is\nneeded to allow booting if the previous MPU configuration allow\nthe system to execute the MPU initialization code. If not use\nARM_MPU_EARLY_RESET.");
            }

            if (Symbols.ArchHaveMpu.Value)
            {
                ArmMpuEarlyReset = this.Config<bool>("ARM_MPU_EARLY_RESET")
                    .Prompt("MPU Early Reset")
                    .Default(false)
                    .Help("Configures the early system initialization sequence to disable the MPU.\n\nThis may be needed in a system with a bootloader that has\nconfigured the MPU prior to running NuttX. This is useful if the system\nfaults during bbs, or data initialization or before the\nstm32_mpuinitialize can be called.\n\nNote: This can be used without MPU Support enabled.");
            }

            if (Symbols.Coredump.Value)
            {
                ArmCoredumpRegion = this.Config<bool>("ARM_COREDUMP_REGION")
                    .Prompt("Add coredump region")
                    .Default(false)
                    .Help("Add coredump region includes nvic and mpu for cortex-M.");
            }

            ArchHaveLowvectors = this.Config<bool>("ARCH_HAVE_LOWVECTORS");

            if (ArchHaveLowvectors.Value)
            {
                ArchLowvectors = this.Config<bool>("ARCH_LOWVECTORS")
                    .Prompt("Vectors in low memory")
                    .Default(false)
                    .Help("Support ARM vectors in low memory.");
            }

            if (Symbols.ArchUseMmu.Value)
            {
                ArchRompgtable = this.Config<bool>("ARCH_ROMPGTABLE")
                    .Prompt("ROM page table")
                    .Default(false)
                    .Help("Support a fixed memory mapping use a (read-only) page table in\nROM/FLASH.");
            }

            ArchHaveHardfaultDebug = this.Config<bool>("ARCH_HAVE_HARDFAULT_DEBUG")
                .Default(false);

            if (ArchHaveHardfaultDebug.Value && Symbols.DebugAlert.Value)
            {
                DebugHardfaultAlert = this.Config<bool>("DEBUG_HARDFAULT_ALERT")
                    .Prompt("Hard-Fault Alert Debug")
                    .Default(false)
                    .Help("Enables debug alert output to the SYSLOG when a hard fault\noccurs.  This output is sometimes helpful when debugging difficult\nhard fault problems.");
            }

            if (ArchHaveHardfaultDebug.Value && Symbols.DebugInfo.Value)
            {
                DebugHardfaultInfo = this.Config<bool>("DEBUG_HARDFAULT_INFO")
                    .Prompt("Hard-Fault Informational Output")
                    .Default(false)
                    .Help("Enables informational alert output to the SYSLOG when a hard fault\noccurs.  This output is sometimes helpful when debugging difficult\nhard fault problems but may be more than you want to see in some\ncases.");
            }

            ArchHaveMemfaultDebug = this.Config<bool>("ARCH_HAVE_MEMFAULT_DEBUG")
                .Default(false);

            if (ArchHaveMemfaultDebug.Value && Symbols.DebugAlert.Value && Symbols.ArchUseMpu.Value)
            {
                DebugMemfault = this.Config<bool>("DEBUG_MEMFAULT")
                    .Prompt("Verbose Mem-Fault Debug")
                    .Default(false)
                    .Help("Enables verbose debug output when a mem fault occurs.  This verbose\noutput is sometimes helpful when debugging difficult mem fault problems,\nbut may be more than you typically want to see.");
            }

            ArchHaveBusfaultDebug = this.Config<bool>("ARCH_HAVE_BUSFAULT_DEBUG")
                .Default(false);

            if (ArchHaveBusfaultDebug.Value && Symbols.DebugAlert.Value)
            {
                DebugBusfault = this.Config<bool>("DEBUG_BUSFAULT")
                    .Prompt("Verbose Bus-Fault Debug")
                    .Default(false)
                    .Help("Enables verbose debug output when a bus fault occurs.  This verbose\noutput is sometimes helpful when debugging difficult bus fault problems,\nbut may be more than you typically want to see.");
            }

            ArchHaveUsagefaultDebug = this.Config<bool>("ARCH_HAVE_USAGEFAULT_DEBUG")
                .Default(false);

            if (ArchHaveUsagefaultDebug.Value && Symbols.DebugAlert.Value)
            {
                DebugUsagefault = this.Config<bool>("DEBUG_USAGEFAULT")
                    .Prompt("Verbose Usage-Fault Debug")
                    .Default(false)
                    .Help("Enables verbose debug output when a usage fault occurs.  This verbose\noutput is sometimes helpful when debugging difficult usage fault problems,\nbut may be more than you typically want to see.");
            }

            ArchHaveSecurefaultDebug = this.Config<bool>("ARCH_HAVE_SECUREFAULT_DEBUG")
                .Default(false);

            if (ArchHaveSecurefaultDebug.Value && Symbols.DebugAlert.Value)
            {
                DebugSecurefault = this.Config<bool>("DEBUG_SECUREFAULT")
                    .Prompt("Verbose Secure-Fault Debug")
                    .Default(false)
                    .Help("Enables verbose debug output when a usage fault is occurs.  This verbose\noutput is sometimes helpful when debugging difficult usage fault problems,\nbut may be more than you typically want to see.");
            }

            if (Symbols.SchedBacktrace.Value)
            {
                SelectedChooseArmUnwinder = this.Choice<ChooseArmUnwinder>(choice =>
                {
                    choice.Prompt("Choose ARM unwinder");
                    choice.Default(ChooseArmUnwinder.Arm);
                    choice.Help("This determines which method will be used for unwinding nuttx stack\ntraces for debug.");

                    choice.Option(ChooseArmUnwinder.FramePointer, "UNWINDER_FRAME_POINTER", "Frame pointer unwinder")
                        .Help("This option enables the frame pointer unwinder for unwinding\nnuttx stack traces.");
                    if (choice.Is(ChooseArmUnwinder.FramePointer))
                    {
                        Symbols.FramePointer.Value = true;
                    }

                    choice.Option(ChooseArmUnwinder.StackPointer, "UNWINDER_STACK_POINTER", "Stack pointer unwinder")
                        .Help("This option enables the stack pointer unwinder for unwinding\nnuttx stack traces.");

                    choice.Option(ChooseArmUnwinder.Arm, "UNWINDER_ARM", "ARM EHABI stack unwinder")
                        .Help("This option enables stack unwinding support in the nuttx\nusing the information automatically generated by the\ncompiler. The resulting nuttx image is slightly bigger but\nthe performance is not affected. Currently, this feature\nonly works with EABI compilers.");
                    if (choice.Is(ChooseArmUnwinder.Arm))
                    {
                        Symbols.FramePointer.Value = true;
                    }
                });
            }

            if (ArchArmv7m.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7M.Armv7MMenu>();
            }
        }
    }
}
