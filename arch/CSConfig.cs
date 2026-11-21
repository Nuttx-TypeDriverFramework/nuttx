using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch;

internal sealed class ArchMenu : Menu
{
    public enum CpuArchitecture { Arm, Arm64, Avr, Hc, Mips, Misoc, Renesas, Riscv, Sim, X86, X8664, Xtensa, Z16, Z80, Or1k, Sparc, Tricore }
    public enum TrustZoneConfiguration { Disabled, Secure, Nonsecure }
    public enum BootMode { Runfromextsram, Runfromflash, Runfromisram, Runfromsdram, Copytoram }
    public Choice<CpuArchitecture> Architecture { get; private set; } = null!;
    public Config<string> Arch { get; private set; } = null!;
    public Config<bool> ArchChipCustom { get; private set; } = null!;
    public ArchCustomChipConfigurationMenu CustomChipConfiguration { get; private set; } = null!;
    public Config<bool> ArchToolchainGnu { get; private set; } = null!;
    public Config<bool> ArchToolchainArmclang { get; private set; } = null!;
    public Config<bool> ArchToolchainClang { get; private set; } = null!;
    public Config<bool> ArchToolchainGcc { get; private set; } = null!;
    public Config<bool> ArchToolchainGhs { get; private set; } = null!;
    public Config<bool> ArchToolchainIar { get; private set; } = null!;
    public Config<bool> ArchToolchainTasking { get; private set; } = null!;
    public Config<bool> ArchGnuNoWeakfunctions { get; private set; } = null!;
    public Config<bool> ArchSizetLong { get; private set; } = null!;
    public Config<bool> ArchInstrumentAll { get; private set; } = null!;
    public Config<bool> Arch64bit { get; private set; } = null!;
    public Config<bool> ArchNointc { get; private set; } = null!;
    public Config<bool> ArchVecnotirq { get; private set; } = null!;
    public Config<bool> ArchHaveIrqtrigger { get; private set; } = null!;
    public Config<bool> ArchDma { get; private set; } = null!;
    public Config<bool> ArchDmaNoFlashTransfer { get; private set; } = null!;
    public Config<bool> ArchHaveIrqprio { get; private set; } = null!;
    public Config<bool> ArchIcache { get; private set; } = null!;
    public Config<bool> ArchIcacheLock { get; private set; } = null!;
    public Config<bool> ArchDcache { get; private set; } = null!;
    public Config<bool> ArchDcacheLock { get; private set; } = null!;
    public Config<bool> ArchL2cache { get; private set; } = null!;
    public Config<bool> ArchHaveAddrenv { get; private set; } = null!;
    public Config<bool> ArchNeedAddrenvMapping { get; private set; } = null!;
    public Config<bool> ArchHaveExtraHeaps { get; private set; } = null!;
    public Config<bool> ArchHaveTextHeap { get; private set; } = null!;
    public Config<bool> ArchHaveTextHeapSeparateDataAddress { get; private set; } = null!;
    public Config<bool> ArchHaveTextHeapWordAlignedRead { get; private set; } = null!;
    public Config<bool> ArchHaveDataHeap { get; private set; } = null!;
    public Config<bool> ArchHaveCopySection { get; private set; } = null!;
    public Config<bool> ArchHaveMulticpu { get; private set; } = null!;
    public Config<bool> ArchHaveCpuidMapping { get; private set; } = null!;
    public Config<bool> ArchHaveFork { get; private set; } = null!;
    public Config<bool> ArchHaveCrc32 { get; private set; } = null!;
    public Config<bool> ArchHaveFpu { get; private set; } = null!;
    public Config<bool> ArchHaveDpfpu { get; private set; } = null!;
    public Config<bool> ArchHaveQpfpu { get; private set; } = null!;
    public Config<bool> ArchHaveLazyfpu { get; private set; } = null!;
    public Config<bool> ArchHaveMmu { get; private set; } = null!;
    public Config<bool> ArchHaveMpu { get; private set; } = null!;
    public Config<bool> ArchNandHwecc { get; private set; } = null!;
    public Config<bool> ArchHaveExtclk { get; private set; } = null!;
    public Config<bool> ArchHavePoweroff { get; private set; } = null!;
    public Config<bool> ArchHaveProgmem { get; private set; } = null!;
    public Config<bool> ArchHaveProgmemRead { get; private set; } = null!;
    public Config<bool> ArchHaveReset { get; private set; } = null!;
    public Config<bool> ArchLdst16bitNotAtomic { get; private set; } = null!;
    public Config<bool> ArchHaveUdelay { get; private set; } = null!;
    public Config<bool> ArchHaveDynamicUdelay { get; private set; } = null!;
    public Config<bool> ArchHaveTestset { get; private set; } = null!;
    public Config<bool> ArchHaveCustomTestset { get; private set; } = null!;
    public Config<bool> ArchHaveThreadLocal { get; private set; } = null!;
    public Config<bool> ArchHaveFetchadd { get; private set; } = null!;
    public Config<bool> ArchHaveRtcSubseconds { get; private set; } = null!;
    public Config<bool> ArchHaveSyscallHooks { get; private set; } = null!;
    public Config<bool> ArchHaveBacktrace { get; private set; } = null!;
    public Config<bool> ArchHaveDebug { get; private set; } = null!;
    public Config<bool> ArchHaveMemtag { get; private set; } = null!;
    public Config<bool> ArchHavePerfEvents { get; private set; } = null!;
    public Config<bool> ArchHavePerfEventsUserAccess { get; private set; } = null!;
    public Config<bool> ArchPerfEvents { get; private set; } = null!;
    public Config<int> ArchPerfCountBitwidth { get; private set; } = null!;
    public Config<bool> ArchHaveBootloader { get; private set; } = null!;
    public Config<bool> ArchHaveCpuinfo { get; private set; } = null!;
    public Config<int> ArchCpuinfoFreqKhz { get; private set; } = null!;
    public Config<bool> ArchHaveTcbinfo { get; private set; } = null!;
    public Config<bool> ArchHaveElfExecutable { get; private set; } = null!;
    public Config<bool> ArchHaveTrustzone { get; private set; } = null!;
    public Choice<TrustZoneConfiguration> SelectedTrustZoneConfiguration { get; private set; } = null!;
    public Config<bool> ArchFpu { get; private set; } = null!;
    public Config<bool> ArchDpfpu { get; private set; } = null!;
    public Config<bool> ArchQpfpu { get; private set; } = null!;
    public Config<bool> ArchLazyfpu { get; private set; } = null!;
    public Config<bool> ArchUseMmu { get; private set; } = null!;
    public Config<bool> ArchUseMpu { get; private set; } = null!;
    public Config<bool> ArchUseTextHeap { get; private set; } = null!;
    public Config<bool> ArchUseDataHeap { get; private set; } = null!;
    public Config<bool> ArchUseSeparatedSection { get; private set; } = null!;
    public Config<bool> ArchAddrenv { get; private set; } = null!;
    public Config<bool> ArchUseCopySection { get; private set; } = null!;
    public Config<Hex> ArchTextVbase { get; private set; } = null!;
    public Config<Hex> ArchDataVbase { get; private set; } = null!;
    public Config<Hex> ArchHeapVbase { get; private set; } = null!;
    public Config<bool> ArchVmaMapping { get; private set; } = null!;
    public Config<bool> ArchKvmaMapping { get; private set; } = null!;
    public Config<Hex> ArchShmVbase { get; private set; } = null!;
    public Config<Hex> ArchKmapVbase { get; private set; } = null!;
    public Config<int> ArchTextNpages { get; private set; } = null!;
    public Config<int> ArchDataNpages { get; private set; } = null!;
    public Config<int> ArchHeapNpages { get; private set; } = null!;
    public Config<int> ArchShmMaxregions { get; private set; } = null!;
    public Config<int> ArchShmNpages { get; private set; } = null!;
    public Config<int> ArchKmapNpages { get; private set; } = null!;
    public Config<bool> ArchStackDynamic { get; private set; } = null!;
    public Config<Hex> ArchStackVbase { get; private set; } = null!;
    public Config<int> ArchStackNpages { get; private set; } = null!;
    public Config<bool> ArchKernelStack { get; private set; } = null!;
    public Config<int> ArchKernelStacksize { get; private set; } = null!;
    public Config<bool> ArchPgpoolMapping { get; private set; } = null!;
    public Config<Hex> ArchPgpoolPbase { get; private set; } = null!;
    public Config<Hex> ArchPgpoolVbase { get; private set; } = null!;
    public Config<int> ArchPgpoolSize { get; private set; } = null!;
    public Config<int> Ncpus { get; private set; } = null!;
    public Config<bool> Paging { get; private set; } = null!;
    public Config<bool> LegacyPaging { get; private set; } = null!;
    public Config<int> PagingPagesize { get; private set; } = null!;
    public Config<int> PagingNlocked { get; private set; } = null!;
    public Config<bool> PagingCustomBase { get; private set; } = null!;
    public Config<Hex> PagingLockedPbase { get; private set; } = null!;
    public Config<Hex> PagingLockedVbase { get; private set; } = null!;
    public Config<int> PagingNppaged { get; private set; } = null!;
    public Config<int> PagingNvpaged { get; private set; } = null!;
    public Config<int> PagingNdata { get; private set; } = null!;
    public Config<int> PagingDefprio { get; private set; } = null!;
    public Config<int> PagingStacksize { get; private set; } = null!;
    public Config<bool> PagingBlockingfill { get; private set; } = null!;
    public Config<int> PagingWorkperiod { get; private set; } = null!;
    public Config<bool> PagingTimeout { get; private set; } = null!;
    public Config<int> PagingTimeoutTicks { get; private set; } = null!;
    public Config<bool> ArchIrqprio { get; private set; } = null!;
    public Config<bool> ArchStackdump { get; private set; } = null!;
    public Config<bool> ArchHaveRegcpy { get; private set; } = null!;
    public Config<int> ArchStackdumpMaxLength { get; private set; } = null!;
    public Config<bool> ArchUsbdump { get; private set; } = null!;
    public Config<bool> ArchDeadlockdump { get; private set; } = null!;
    public Config<bool> EndianBig { get; private set; } = null!;
    public Config<bool> ArchIdleCustom { get; private set; } = null!;
    public Config<bool> ArchCustomPminit { get; private set; } = null!;
    public Config<bool> ArchHaveRamfuncs { get; private set; } = null!;
    public Config<bool> ArchRamfuncs { get; private set; } = null!;
    public Config<bool> ArchHaveCustomVectors { get; private set; } = null!;
    public Config<bool> ArchHaveRamvectors { get; private set; } = null!;
    public Config<bool> ArchRamvectors { get; private set; } = null!;
    public Config<bool> ArchMinimalVectortable { get; private set; } = null!;
    public Config<bool> ArchMinimalVectortableDynamic { get; private set; } = null!;
    public Config<bool> ArchIrqToNdx { get; private set; } = null!;
    public Config<int> ArchNuserInterrupts { get; private set; } = null!;
    public ArchBringUpOptionsMenu BringUpOptions { get; private set; } = null!;
    public Config<int> BoardLoopspermsec { get; private set; } = null!;
    public Config<bool> ArchHaveInterruptstack { get; private set; } = null!;
    public Config<int> ArchInterruptstack { get; private set; } = null!;
    public Config<bool> ArchHaveHipriInterrupt { get; private set; } = null!;
    public Config<bool> ArchHipriInterrupt { get; private set; } = null!;
    public Choice<BootMode> SelectedBootMode { get; private set; } = null!;
    public ArchBootMemoryConfigurationMenu BootMemoryConfiguration { get; private set; } = null!;

    internal ArchMenu()
    {
        Architecture = this.Choice<CpuArchitecture>(choice =>
        {
            choice.Prompt("CPU Architecture");
            choice.Default(CpuArchitecture.Arm);

            choice.Option(CpuArchitecture.Arm, "ARCH_ARM", "ARM")
                .Help("The ARM architectures");
            if (choice.Is(CpuArchitecture.Arm))
            {
                Symbols.ArchHaveBacktrace.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveFork.Value = true;
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveStdargH.Value = true;
                if (!Symbols.ArchToolchainIar.Value)
                {
                    Symbols.ArchHaveSetjmp.Value = true;
                }
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHaveRdwrMemCpuRun.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveThreadLocal.Value = true;
            }

            choice.Option(CpuArchitecture.Arm64, "ARCH_ARM64", "ARM64")
                .Help("The ARM64 architectures");
            if (choice.Is(CpuArchitecture.Arm64))
            {
                Symbols.AlarmArch.Value = true;
                Symbols.Arch64Bit.Value = true;
                Symbols.ArchHaveBacktrace.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                if (!Symbols.BuildKernel.Value && !Symbols.BuildProtected.Value)
                {
                    Symbols.ArchHaveFork.Value = true;
                }
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveStdargH.Value = true;
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHaveRdwrMemCpuRun.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveThreadLocal.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.Oneshot.Value = true;
                Symbols.OneshotCount.Value = true;
            }

            choice.Option(CpuArchitecture.Avr, "ARCH_AVR", "AVR")
                .Help("Atmel 8-bit bit AVR and 32-bit AVR32 architectures");
            if (choice.Is(CpuArchitecture.Avr))
            {
                Symbols.ArchNointc.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
            }

            choice.Option(CpuArchitecture.Hc, "ARCH_HC", "Freescale HC")
                .Help("Freescale HC architectures (M9S12)");
            if (choice.Is(CpuArchitecture.Hc))
            {
                Symbols.ArchNointc.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
            }

            choice.Option(CpuArchitecture.Mips, "ARCH_MIPS", "MIPS")
                .Help("MIPS architectures (PIC32)");
            if (choice.Is(CpuArchitecture.Mips))
            {
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
            }

            choice.Option(CpuArchitecture.Misoc, "ARCH_MISOC", "MISOC")
                .Help("MISOC");
            if (choice.Is(CpuArchitecture.Misoc))
            {
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveStdargH.Value = true;
            }

            choice.Option(CpuArchitecture.Renesas, "ARCH_RENESAS", "Renesas")
                .Help("Renesas architectures (SH and M16C).");
            if (choice.Is(CpuArchitecture.Renesas))
            {
                Symbols.ArchNointc.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
            }

            choice.Option(CpuArchitecture.Riscv, "ARCH_RISCV", "RISC-V")
                .Help("RISC-V 32 and 64-bit RV32 / RV64 architectures.");
            if (choice.Is(CpuArchitecture.Riscv))
            {
                Symbols.ArchHaveBacktrace.Value = true;
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveFork.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHaveStdargH.Value = true;
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHaveRdwrMemCpuRun.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveThreadLocal.Value = true;
                Symbols.ArchHavePoweroff.Value = true;
                if (Symbols.ArchHaveFpu.Value)
                {
                    Symbols.ArchHaveLazyfpu.Value = true;
                }
                if (Symbols.ArchHaveMulticpu.Value)
                {
                    Symbols.ArchHaveCpuidMapping.Value = true;
                }
            }

            choice.Option(CpuArchitecture.Sim, "ARCH_SIM", "Simulation")
                .Help("Linux/Cygwin user-mode simulation.");
            if (choice.Is(CpuArchitecture.Sim))
            {
                Symbols.ArchHaveBacktrace.Value = true;
                if (!Symbols.ConfigWindowsNative.Raw)
                {
                    Symbols.ArchHaveMulticpu.Value = true;
                }
                Symbols.ArchHaveRtcSubseconds.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHaveTickless.Value = true;
                Symbols.ArchHavePoweroff.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                if (!Symbols.HostWindows.Value)
                {
                    Symbols.ArchHaveFork.Value = true;
                }
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveTextHeap.Value = true;
                Symbols.ArchSetjmpH.Value = true;
                Symbols.AlarmArch.Value = true;
                Symbols.Oneshot.Value = true;
                Symbols.OneshotCount.Value = true;
                Symbols.SerialConsole.Value = true;
                Symbols.SerialIflowcontrol.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.ArchHaveCpuinfo.Value = true;
            }

            choice.Option(CpuArchitecture.X86, "ARCH_X86", "x86")
                .Help("Intel x86 architectures.");
            if (choice.Is(CpuArchitecture.X86))
            {
                Symbols.ArchHaveTcbinfo.Value = true;
            }

            choice.Option(CpuArchitecture.X8664, "ARCH_X86_64", "x86_64")
                .Help("x86-64 architectures.");
            if (choice.Is(CpuArchitecture.X8664))
            {
                Symbols.Arch64Bit.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveThreadLocal.Value = true;
                if (Symbols.Pci.Value)
                {
                    Symbols.PciLateDriversRegister.Value = true;
                }
                Symbols.ArchToolchainGnu.Value = true;
                Symbols.ArchHaveBacktrace.Value = true;
                if (!Symbols.BuildKernel.Value)
                {
                    Symbols.ArchHaveFork.Value = true;
                }
                Symbols.ArchHaveSetjmp.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
                Symbols.ArchHavePoweroff.Value = true;
            }

            choice.Option(CpuArchitecture.Xtensa, "ARCH_XTENSA", "Xtensa")
                .Help("Cadence\u00ae Tensilica\u00ae Xtensa\u00ae actictures.");
            if (choice.Is(CpuArchitecture.Xtensa))
            {
                Symbols.ArchHaveBacktrace.Value = true;
                Symbols.ArchHaveCpuinfo.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveThreadLocal.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveStdargH.Value = true;
                if (Symbols.ArchToolchainGnu.Value)
                {
                    Symbols.ArchHaveSetjmp.Value = true;
                }
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHavePerfEvents.Value = true;
            }

            choice.Option(CpuArchitecture.Z16, "ARCH_Z16", "ZNEO")
                .Help("ZiLOG ZNEO 16-bit architectures (z16f).");
            if (choice.Is(CpuArchitecture.Z16))
            {
                Symbols.ArchHaveHeap2.Value = true;
            }

            choice.Option(CpuArchitecture.Z80, "ARCH_Z80", "z80")
                .Help("ZiLOG 8-bit architectures (z80, ez80, z8).");
            if (choice.Is(CpuArchitecture.Z80))
            {
                Symbols.ArchHaveHeap2.Value = true;
            }

            choice.Option(CpuArchitecture.Or1k, "ARCH_OR1K", "OpenRISC")
                .Help("OpenRISC architectures.");

            choice.Option(CpuArchitecture.Sparc, "ARCH_SPARC", "SPARC")
                .Help("SPARC architectures (SPARC V8)");
            if (choice.Is(CpuArchitecture.Sparc))
            {
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
            }

            choice.Option(CpuArchitecture.Tricore, "ARCH_TRICORE", "Infineon TriCore")
                .Help("Infineon 32-bit AURIX TriCore architectures");
            if (choice.Is(CpuArchitecture.Tricore))
            {
                Symbols.ArchHaveBacktrace.Value = true;
                Symbols.ArchHaveInterruptstack.Value = true;
                Symbols.ArchHaveStackcheck.Value = true;
                Symbols.ArchHaveSyscallHooks.Value = true;
                Symbols.ArchHaveCustomopt.Value = true;
                Symbols.ArchHaveTcbinfo.Value = true;
                Symbols.ArchHaveRegcpy.Value = true;
            }
        });

        Arch = this.Config<string>("ARCH")
            .Default("arm", when: () => Architecture.Is(CpuArchitecture.Arm))
            .Default("arm64", when: () => Architecture.Is(CpuArchitecture.Arm64))
            .Default("avr", when: () => Architecture.Is(CpuArchitecture.Avr))
            .Default("hc", when: () => Architecture.Is(CpuArchitecture.Hc))
            .Default("mips", when: () => Architecture.Is(CpuArchitecture.Mips))
            .Default("misoc", when: () => Architecture.Is(CpuArchitecture.Misoc))
            .Default("renesas", when: () => Architecture.Is(CpuArchitecture.Renesas))
            .Default("risc-v", when: () => Architecture.Is(CpuArchitecture.Riscv))
            .Default("sim", when: () => Architecture.Is(CpuArchitecture.Sim))
            .Default("x86", when: () => Architecture.Is(CpuArchitecture.X86))
            .Default("x86_64", when: () => Architecture.Is(CpuArchitecture.X8664))
            .Default("xtensa", when: () => Architecture.Is(CpuArchitecture.Xtensa))
            .Default("z16", when: () => Architecture.Is(CpuArchitecture.Z16))
            .Default("z80", when: () => Architecture.Is(CpuArchitecture.Z80))
            .Default("or1k", when: () => Architecture.Is(CpuArchitecture.Or1k))
            .Default("sparc", when: () => Architecture.Is(CpuArchitecture.Sparc))
            .Default("tricore", when: () => Architecture.Is(CpuArchitecture.Tricore));

        if (Architecture.Is(CpuArchitecture.Arm))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.ArmMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Arm64))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Arm64Menu>();
        }

        if (Architecture.Is(CpuArchitecture.Avr))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Avr.AvrMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Hc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Hc.HcMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Mips))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.MipsMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Misoc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc.MisocMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Renesas))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.RenesasMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Riscv))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.RiscVMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Sim))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sim.SimMenu>();
        }

        if (Architecture.Is(CpuArchitecture.X86))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X86.X86Menu>();
        }

        if (Architecture.Is(CpuArchitecture.X8664))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.X8664Menu>();
        }

        if (Architecture.Is(CpuArchitecture.Xtensa))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.XtensaMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Z16))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z16.Z16Menu>();
        }

        if (Architecture.Is(CpuArchitecture.Z80))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z80.Z80Menu>();
        }

        if (Architecture.Is(CpuArchitecture.Or1k))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Or1k.Or1kMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Sparc))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.SparcMenu>();
        }

        if (Architecture.Is(CpuArchitecture.Tricore))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Tricore.TricoreMenu>();
        }

        ArchChipCustom = this.Config<bool>("ARCH_CHIP_CUSTOM")
            .Prompt("Custom Chip Support")
            .Default(false);

        if (ArchChipCustom.Value)
        {
            CustomChipConfiguration = this.Add(new ArchCustomChipConfigurationMenu());
        }

        this.Mount(ConfigMount.Architecture);

        ArchToolchainGnu = this.Config<bool>("ARCH_TOOLCHAIN_GNU")
            .Default(false);

        ArchToolchainArmclang = this.Config<bool>("ARCH_TOOLCHAIN_ARMCLANG")
            .Default(false);
        if (Symbols.ArchToolchainArmclang.Value)
        {
            Symbols.ArchToolchainGnu.Value = true;
        }

        ArchToolchainClang = this.Config<bool>("ARCH_TOOLCHAIN_CLANG")
            .Default(false);
        if (Symbols.ArchToolchainClang.Value)
        {
            Symbols.ArchToolchainGnu.Value = true;
        }

        ArchToolchainGcc = this.Config<bool>("ARCH_TOOLCHAIN_GCC")
            .Default(false);
        if (Symbols.ArchToolchainGcc.Value)
        {
            Symbols.ArchToolchainGnu.Value = true;
        }

        ArchToolchainGhs = this.Config<bool>("ARCH_TOOLCHAIN_GHS")
            .Default(false);
        if (Symbols.ArchToolchainGhs.Value)
        {
            Symbols.ArchToolchainGnu.Value = true;
        }

        ArchToolchainIar = this.Config<bool>("ARCH_TOOLCHAIN_IAR")
            .Default(false);

        ArchToolchainTasking = this.Config<bool>("ARCH_TOOLCHAIN_TASKING")
            .Default(false);

        if (ArchToolchainGnu.Value)
        {
            ArchGnuNoWeakfunctions = this.Config<bool>("ARCH_GNU_NO_WEAKFUNCTIONS")
                .Default(false)
                .Help("Disable support for weak functions.");
        }

        ArchSizetLong = this.Config<bool>("ARCH_SIZET_LONG")
            .Prompt("size_t is type long")
            .Default(false)
            .Help("size_t may be type long or type int.  This matters for some\nC++ library routines because the NuttX size_t might not have\nthe same underlying type as your toolchain's size_t.");

        ArchInstrumentAll = this.Config<bool>("ARCH_INSTRUMENT_ALL")
            .Prompt("Instrument All")
            .Default(false)
            .Help("Add instrument to all source files. we can use instrument_register\nto register the instrument function.");

        this.Comment("Architecture Options");

        Arch64bit = this.Config<bool>("ARCH_64BIT")
            .Default(false)
            .Help("Indicates that the current architecture is 64-bit.");

        ArchNointc = this.Config<bool>("ARCH_NOINTC")
            .Default(false);

        ArchVecnotirq = this.Config<bool>("ARCH_VECNOTIRQ")
            .Default(false);

        if (!ArchNointc.Value)
        {
            ArchHaveIrqtrigger = this.Config<bool>("ARCH_HAVE_IRQTRIGGER")
                .Default(false);
        }

        ArchDma = this.Config<bool>("ARCH_DMA")
            .Default(false);

        ArchDmaNoFlashTransfer = this.Config<bool>("ARCH_DMA_NO_FLASH_TRANSFER")
            .Default(false);

        ArchHaveIrqprio = this.Config<bool>("ARCH_HAVE_IRQPRIO")
            .Default(false);

        ArchIcache = this.Config<bool>("ARCH_ICACHE")
            .Default(false);

        if (ArchIcache.Value)
        {
            ArchIcacheLock = this.Config<bool>("ARCH_ICACHE_LOCK")
                .Default(false);
        }

        ArchDcache = this.Config<bool>("ARCH_DCACHE")
            .Default(false);

        if (ArchDcache.Value)
        {
            ArchDcacheLock = this.Config<bool>("ARCH_DCACHE_LOCK")
                .Default(false);
        }

        ArchL2cache = this.Config<bool>("ARCH_L2CACHE")
            .Default(false);

        ArchHaveAddrenv = this.Config<bool>("ARCH_HAVE_ADDRENV")
            .Default(false);

        ArchNeedAddrenvMapping = this.Config<bool>("ARCH_NEED_ADDRENV_MAPPING")
            .Default(false);

        ArchHaveExtraHeaps = this.Config<bool>("ARCH_HAVE_EXTRA_HEAPS")
            .Default(false)
            .Help("Special memory regions used as separate heaps");

        ArchHaveTextHeap = this.Config<bool>("ARCH_HAVE_TEXT_HEAP")
            .Default(false)
            .Help("Special memory region for dynamic code loading");

        ArchHaveTextHeapSeparateDataAddress = this.Config<bool>("ARCH_HAVE_TEXT_HEAP_SEPARATE_DATA_ADDRESS")
            .Default(false)
            .Help("Textheap might have separate instruction/data mappings");

        ArchHaveTextHeapWordAlignedRead = this.Config<bool>("ARCH_HAVE_TEXT_HEAP_WORD_ALIGNED_READ")
            .Default(false)
            .Help("Loads from the instruction mapping of textheap need to be word-aligned");

        ArchHaveDataHeap = this.Config<bool>("ARCH_HAVE_DATA_HEAP")
            .Default(false)
            .Help("Special memory region for dynamic data loading");

        ArchHaveCopySection = this.Config<bool>("ARCH_HAVE_COPY_SECTION")
            .Default(false)
            .Help("Section copying for dynamic code loading");

        ArchHaveMulticpu = this.Config<bool>("ARCH_HAVE_MULTICPU")
            .Default(false);

        if (ArchHaveMulticpu.Value)
        {
            ArchHaveCpuidMapping = this.Config<bool>("ARCH_HAVE_CPUID_MAPPING")
                .Default(false);
        }

        ArchHaveFork = this.Config<bool>("ARCH_HAVE_FORK")
            .Default(false);

        ArchHaveCrc32 = this.Config<bool>("ARCH_HAVE_CRC32")
            .Default(false)
            .Help("Architecture supports CRC32 instruction");

        ArchHaveFpu = this.Config<bool>("ARCH_HAVE_FPU")
            .Default(false);

        ArchHaveDpfpu = this.Config<bool>("ARCH_HAVE_DPFPU")
            .Default(false);
        if (Symbols.ArchHaveDpfpu.Value)
        {
            Symbols.ArchHaveFpu.Value = true;
        }

        ArchHaveQpfpu = this.Config<bool>("ARCH_HAVE_QPFPU")
            .Default(false);
        if (Symbols.ArchHaveQpfpu.Value)
        {
            Symbols.ArchHaveDpfpu.Value = true;
        }

        if (ArchHaveFpu.Value)
        {
            ArchHaveLazyfpu = this.Config<bool>("ARCH_HAVE_LAZYFPU")
                .Default(false);
        }

        ArchHaveMmu = this.Config<bool>("ARCH_HAVE_MMU")
            .Default(false);

        ArchHaveMpu = this.Config<bool>("ARCH_HAVE_MPU")
            .Default(false);

        ArchNandHwecc = this.Config<bool>("ARCH_NAND_HWECC")
            .Default(false);

        ArchHaveExtclk = this.Config<bool>("ARCH_HAVE_EXTCLK")
            .Default(false);

        ArchHavePoweroff = this.Config<bool>("ARCH_HAVE_POWEROFF")
            .Default(false);

        ArchHaveProgmem = this.Config<bool>("ARCH_HAVE_PROGMEM")
            .Default(false);

        if (ArchHaveProgmem.Value)
        {
            ArchHaveProgmemRead = this.Config<bool>("ARCH_HAVE_PROGMEM_READ")
                .Default(false);
        }

        ArchHaveReset = this.Config<bool>("ARCH_HAVE_RESET")
            .Default(false);

        ArchLdst16bitNotAtomic = this.Config<bool>("ARCH_LDST_16BIT_NOT_ATOMIC")
            .Default(false)
            .Help("This configuration option denotes architecture incapable of loading\n16-bit values atomically, ie. in a single instruction. If this is set,\nit means that the architecture needs two (or more) instructions\nto perform such load AND that a interrupt service routine may run\nbetween their execution. The same applies for stores.\n\nIf set, any code running in non-interrupt context that reads 16-bit\nvariable that may be written in interrupt context must disable\ninterrupts or use another method that makes the read atomic.\n(The same applies for non-interrupt context write and interrupt\ncontext read.)");
        if (Symbols.ArchLdst16BitNotAtomic.Value)
        {
            Symbols.ArchHave8BitSerialBufsize.Value = true;
        }

        ArchHaveUdelay = this.Config<bool>("ARCH_HAVE_UDELAY")
            .Default(false)
            .Help("This configuration option is set for architectures that define\ntheir own version of up_udelay. That function is defined as weak\nbut due to linker behaviour with regards to static libraries,\nit was found that the overriding definition is not included\nin the resulting binary, the default (weak) one is still used.\n\n(Found with GCC 14.2 on AVR and Risc-V but likely present\nelsewhere too. Manifests when up_udelay override is the only\nfunction in the source file.)\n\nIf set, the default up_udelay function is excluded from build.");

        if (ArchHaveUdelay.Value)
        {
            ArchHaveDynamicUdelay = this.Config<bool>("ARCH_HAVE_DYNAMIC_UDELAY")
                .Default(false)
                .Help("This configuration option is set if architecture-specific up_udelay\nfunction does not use CONFIG_BOARD_LOOPSPERMSEC. This should be used\nfor architectures/boards where the user has the option to choose\nclock frequency of the CPU.\n\n(Keep in mind that up_udelay function may also be used in situations\nafter a failure - the implementation should always re-read current\nhardware settings as anything stored in memory may be corrupted.)");
        }

        ArchHaveTestset = this.Config<bool>("ARCH_HAVE_TESTSET")
            .Default(false);

        ArchHaveCustomTestset = this.Config<bool>("ARCH_HAVE_CUSTOM_TESTSET")
            .Default(false);
        if (Symbols.ArchHaveCustomTestset.Value)
        {
            Symbols.ArchHaveTestset.Value = true;
        }

        ArchHaveThreadLocal = this.Config<bool>("ARCH_HAVE_THREAD_LOCAL")
            .Default(false);

        ArchHaveFetchadd = this.Config<bool>("ARCH_HAVE_FETCHADD")
            .Default(false);

        ArchHaveRtcSubseconds = this.Config<bool>("ARCH_HAVE_RTC_SUBSECONDS")
            .Default(false);

        ArchHaveSyscallHooks = this.Config<bool>("ARCH_HAVE_SYSCALL_HOOKS")
            .Default(false)
            .Help("Indicates that the architecture supports the system call hooks as\nrequired if CONFIG_SCHED_INSTRUMENTATION_SYSCALL is enabled.  Refer\nto sched/CSConfig.cs for additional information.");

        ArchHaveBacktrace = this.Config<bool>("ARCH_HAVE_BACKTRACE")
            .Default(false);

        ArchHaveDebug = this.Config<bool>("ARCH_HAVE_DEBUG")
            .Prompt("Architecture have debug support")
            .Default(false);

        ArchHaveMemtag = this.Config<bool>("ARCH_HAVE_MEMTAG")
            .Prompt("Architecture have memory tagging support")
            .Default(false);

        ArchHavePerfEvents = this.Config<bool>("ARCH_HAVE_PERF_EVENTS")
            .Default(false)
            .Help("The architecture supports hardware performance counting.");

        ArchHavePerfEventsUserAccess = this.Config<bool>("ARCH_HAVE_PERF_EVENTS_USER_ACCESS")
            .Default(false)
            .Help("Select if hardware allows userspace perf counter access.");
        if (Symbols.ArchHavePerfEventsUserAccess.Value)
        {
            Symbols.ArchHavePerfEvents.Value = true;
        }

        if (ArchHavePerfEvents.Value)
        {
            ArchPerfEvents = this.Config<bool>("ARCH_PERF_EVENTS")
                .Prompt("Configure hardware performance counting")
                .Default(true, when: static () => Symbols.SchedCritmonitor.Value || Symbols.SchedIrqmonitor.Value || Symbols.RpmsgPing.Value || Symbols.SeggerSysview.Value)
                .Default(false)
                .Help("Enable hardware performance counter support for perf events. If\ndisabled, perf events will use software events only.");
        }

        if (Symbols.PerfOverflowCorrection.Value)
        {
            ArchPerfCountBitwidth = this.Config<int>("ARCH_PERF_COUNT_BITWIDTH")
                .Prompt("Bit width of the perf count")
                .Default(31, when: () => Architecture.Is(CpuArchitecture.Tricore))
                .Default(32, when: () => !Architecture.Is(CpuArchitecture.Tricore))
                .Help("Bit width of the perf count. When arch is tricore, the value is 31.\nWhen arch is not tricore, the value is 32.");
        }

        ArchHaveBootloader = this.Config<bool>("ARCH_HAVE_BOOTLOADER")
            .Default(false);

        ArchHaveCpuinfo = this.Config<bool>("ARCH_HAVE_CPUINFO")
            .Default(false);

        if (ArchHaveCpuinfo.Value)
        {
            ArchCpuinfoFreqKhz = this.Config<int>("ARCH_CPUINFO_FREQ_KHZ")
                .Prompt("Default CPU frequency")
                .Default(0)
                .Help("Defines the CPU's default maximum frequency. Frequency unit KHZ.");
        }

        ArchHaveTcbinfo = this.Config<bool>("ARCH_HAVE_TCBINFO")
            .Default(false);

        ArchHaveElfExecutable = this.Config<bool>("ARCH_HAVE_ELF_EXECUTABLE")
            .Default(false);

        ArchHaveTrustzone = this.Config<bool>("ARCH_HAVE_TRUSTZONE")
            .Default(false)
            .Help("Automatically selected to indicate that the ARM CPU supports\nTrustZone.");

        if (ArchHaveTrustzone.Value)
        {
            SelectedTrustZoneConfiguration = this.Choice<TrustZoneConfiguration>(choice =>
            {
                choice.Prompt("TrustZone Configuration");
                choice.Default(TrustZoneConfiguration.Disabled);

                choice.Option(TrustZoneConfiguration.Disabled, "ARCH_TRUSTZONE_DISABLED", "TrustZone disabled, all CPUs operate in secure state");

                choice.Option(TrustZoneConfiguration.Secure, "ARCH_TRUSTZONE_SECURE", "TrustZone enabled, all CPUs operate secure state");

                choice.Option(TrustZoneConfiguration.Nonsecure, "ARCH_TRUSTZONE_NONSECURE", "TrustZone enabled, all CPUs operate non-secure state");
            });
        }

        if (ArchHaveFpu.Value)
        {
            ArchFpu = this.Config<bool>("ARCH_FPU")
                .Prompt("FPU support")
                .Default(true)
                .Help("Build in support for the Floating Point Unit (FPU).\nCheck your chip specifications first; not all chips support the FPU.");
        }

        if (ArchFpu.Value && ArchHaveDpfpu.Value)
        {
            ArchDpfpu = this.Config<bool>("ARCH_DPFPU")
                .Prompt("Double precision FPU support")
                .Default(true)
                .Help("Enable toolchain support for double precision (64-bit) floating\npoint if both the toolchain and the hardware support it.");
        }

        if (ArchFpu.Value && ArchHaveDpfpu.Value && ArchHaveQpfpu.Value)
        {
            ArchQpfpu = this.Config<bool>("ARCH_QPFPU")
                .Prompt("Quad-Precision FPU support")
                .Default(true)
                .Help("Enable toolchain support for quadruple precision (128 bits or 16 bytes) floating\npoint if both the toolchain and the hardware support it.");
        }

        if (ArchFpu.Value && ArchHaveLazyfpu.Value)
        {
            ArchLazyfpu = this.Config<bool>("ARCH_LAZYFPU")
                .Prompt("Enable lazy FPU state save / restore")
                .Default(false)
                .Help("Enable lazy FPU state save and restore. Normally FPU state is saved\nand restored with the integer context registers, if the task is using\nFPU. The state is typically saved into the task's user stack upon\nexception entry or context switch out, and restored when the\nexception returns or context switches back in.\n\nAs the kernel does not use FPU, this can be optimized with the help\nof the FPU hardware status and a bit of code logic inside the kernel.\nThe logic keeps track of the FPU state, which can be \"unused\",\n\"dirty\" or \"clean\". A clean state means the FPU has not been used\nsince the last state save, while the dirty state indicates that the\nFPU has been used.\n\nThe optimization saves / restores FPU registers only if:\n- A context change has happened, save and restore does not happen\n  during exception entry / return to the same task\n- FPU is in use (state is not unused) and\n- FPU status is dirty, i.e. FPU has been used after the last\n- FPU restore happens when status is in dirty or clean\n\nThis saves CPU time as the FPU registers do not have to be moved in\nand out when handling an exception that does not result in a context\nswitch.\n\nThe tradeoff with the lazy FPU feature is that it requires a static\nmemory allocation from the task's TCB to store the FPU registers,\nwhile the non-lazy style can use stack memory for storing the FPU\nregisters, saving memory as the stack frame for the FPU registers can\nbe skipped if the FPU is not in use.");
        }

        if (ArchHaveMmu.Value)
        {
            ArchUseMmu = this.Config<bool>("ARCH_USE_MMU")
                .Prompt("Enable MMU")
                .Default(false)
                .Help("The architecture supports supports an MMU.  Enable this option in\norder to enable use of the MMU.  For most architectures, this is\nnot really an option:  It is required to use the MMU.  In those\ncases, this selection will always be forced.");
        }

        if (ArchHaveMpu.Value)
        {
            ArchUseMpu = this.Config<bool>("ARCH_USE_MPU")
                .Prompt("Enable MPU")
                .Default(false)
                .Help("The architecture supports supports an MPU.  Enable this option in\norder to enable use of the MPU.  For most architectures, this option\nis enabled by other, platform-specific logic.  In those cases, this\nselection will always be forced.");
        }

        if (ArchHaveTextHeap.Value)
        {
            ArchUseTextHeap = this.Config<bool>("ARCH_USE_TEXT_HEAP")
                .Prompt("Enable separate text allocation for dynamic code loading")
                .Default(false)
                .Help("This option enables architecture-specific memory allocator\nfor dynamic code loading. For example, ESP32 has separate memory\nregions for instruction and data and the memory region used for\nusual malloc doesn't work for instruction.");
        }

        if (ArchHaveDataHeap.Value)
        {
            ArchUseDataHeap = this.Config<bool>("ARCH_USE_DATA_HEAP")
                .Prompt("Enable separate data allocation for dynamic data loading")
                .Default(false)
                .Help("This option enables architecture-specific memory allocator\nfor dynamic data loading.");
        }

        if (ArchUseTextHeap.Value || ArchUseDataHeap.Value)
        {
            ArchUseSeparatedSection = this.Config<bool>("ARCH_USE_SEPARATED_SECTION")
                .Prompt("Enable separate section allocation for dynamic loading")
                .Default(false)
                .Help("This option enables loading different sections into different\nmemory areas, allowing for different speeds.");
        }

        if (ArchHaveAddrenv.Value && Symbols.SchedLpwork.Value)
        {
            ArchAddrenv = this.Config<bool>("ARCH_ADDRENV", isMenu: true)
                .Prompt("Address environments")
                .Default(false)
                .Help("Support per-task address environments using the MMU... i.e., support\n\"processes\"");
        }

        if (ArchHaveCopySection.Value)
        {
            ArchUseCopySection = this.Config<bool>("ARCH_USE_COPY_SECTION")
                .Prompt("Enable arch copy section by self for dynamic code loading")
                .Default(false)
                .Help("This option enables architecture-specific memory copy for\ndynamic code loading. For example, Ambiq has MRAM regions\nfor instruction which can't load by the memcpy directly.");
        }

        if (ArchAddrenv.Value && ArchNeedAddrenvMapping.Value)
        {
            ArchTextVbase = this.Config<Hex>("ARCH_TEXT_VBASE")
                .Prompt("Virtual .text base")
                .Default(static () => RuleValue.From("0x0"))
                .Help("The virtual address of the beginning the .text region");

            ArchDataVbase = this.Config<Hex>("ARCH_DATA_VBASE")
                .Prompt("Virtual .bss/.data base")
                .Default(static () => RuleValue.From("0x0"))
                .Help("The virtual address of the beginning of the .bss/.data region.");

            ArchHeapVbase = this.Config<Hex>("ARCH_HEAP_VBASE")
                .Prompt("Virtual heap base")
                .Default(static () => RuleValue.From("0x0"))
                .Help("The virtual address of the beginning of the heap region.");

            ArchVmaMapping = this.Config<bool>("ARCH_VMA_MAPPING")
                .Prompt("Support runtime memory mapping into SHM area")
                .Default(false);

            ArchKvmaMapping = this.Config<bool>("ARCH_KVMA_MAPPING")
                .Default(false);

            if (ArchVmaMapping.Value)
            {
                ArchShmVbase = this.Config<Hex>("ARCH_SHM_VBASE")
                    .Prompt("Shared memory base")
                    .Help("The virtual address of the beginning of the shared memory region.");
            }

            if (ArchKvmaMapping.Value)
            {
                ArchKmapVbase = this.Config<Hex>("ARCH_KMAP_VBASE")
                    .Prompt("Kernel dynamic virtual mappings base")
                    .Help("The virtual address of the beginning of the kernel dynamic mapping\nregion.");
            }

            ArchTextNpages = this.Config<int>("ARCH_TEXT_NPAGES")
                .Prompt("Max .text pages")
                .Default(1)
                .Help("The maximum number of pages that can allocated for the .text region.\nThis, along with knowledge of the page size, determines the size of\nthe .text virtual address space. Default is 1.");

            ArchDataNpages = this.Config<int>("ARCH_DATA_NPAGES")
                .Prompt("Max .bss/.data pages")
                .Default(1)
                .Help("The maximum number of pages that can allocated for the .bss/.data\nregion. This, along with knowledge of the page size, determines the\nsize of the .bss/.data virtual address space. Default is 1.");

            ArchHeapNpages = this.Config<int>("ARCH_HEAP_NPAGES")
                .Prompt("Max heap pages")
                .Default(1)
                .Help("The maximum number of pages that can allocated for the heap region.\nThis, along with knowledge of the page size, determines the size of\nthe heap virtual address space. Default is 1.");

            if (ArchVmaMapping.Value)
            {
                ArchShmMaxregions = this.Config<int>("ARCH_SHM_MAXREGIONS")
                    .Prompt("Max shared memory regions")
                    .Default(1)
                    .Help("The maximum number of regions that can be used with SysV shared\nmemory interface. This hard-coded value permits static allocation of\nthe shared memory data structures and serves no other purpose.\nDefault is 1.");

                ArchShmNpages = this.Config<int>("ARCH_SHM_NPAGES")
                    .Prompt("Max size of userspace VM mapping in pages")
                    .Default(1)
                    .Help("The max size of the virtual memory region for shared memory,\nuserspace device mappings etc.");
            }

            if (ArchKvmaMapping.Value)
            {
                ArchKmapNpages = this.Config<int>("ARCH_KMAP_NPAGES")
                    .Prompt("Max kernel dynamic mapping pages")
                    .Default(1)
                    .Help("The maximum amount of pages that a kernel can use for dynamically\nmapping physical pages to itself.");
            }

            if (Symbols.BuildKernel.Value && Symbols.Experimental.Value)
            {
                ArchStackDynamic = this.Config<bool>("ARCH_STACK_DYNAMIC")
                    .Prompt("Dynamic user stack")
                    .Default(false)
                    .Help("Select this option if the user process stack resides in its own\naddress space.  The naming of this selection implies that dynamic\nstack allocation is supported.  Certainly this option must be set if\ndynamic stack allocation is supported by a platform.  But the more\ngeneral meaning of this configuration environment is simply that the\nstack has its own address space.\n\nNOTE:  This option not yet fully implemented in the code base.\nHence, it is marked EXPERIMENTAL:  Do not enable it unless you plan\nfinish the implementation.");
            }

            if (ArchStackDynamic.Value)
            {
                ArchStackVbase = this.Config<Hex>("ARCH_STACK_VBASE")
                    .Prompt("Virtual stack base")
                    .Help("The virtual address of the beginning the stack region");

                ArchStackNpages = this.Config<int>("ARCH_STACK_NPAGES")
                    .Prompt("Max. stack pages")
                    .Default(1)
                    .Help("The maximum number of pages that can allocated for the stack region.\nThis, along with knowledge of the page size, determines the size of\nthe stack virtual address space. Default is 1.");
            }

            if (Symbols.BuildKernel.Value || Symbols.BuildProtected.Value)
            {
                ArchKernelStack = this.Config<bool>("ARCH_KERNEL_STACK")
                    .Prompt("Kernel process stack")
                    .Default(static () => Symbols.LibcExecfuncs.Value)
                    .Help("It this option is selected, then every user process will have two\nstacks:  A large, potentially dynamically sized user stack and small\nkernel stack that is used during system call process.\n\nIf this option is not selected, then kernel system calls will simply\nuse the caller's user stack.  So, in most cases, this option is not\nrequired.  However, this option is *required* if both BUILD_KERNEL\nand LIBC_EXECFUNCS are selected.  Why?  Because when we instantiate\nand initialize the address environment of the new user process, we\nwill temporarily lose the address environment of the old user\nprocess, including its stack contents.  The kernel C logic will\ncrash immediately with no valid stack in place.\n\nWhen this option is selected, the smaller kernel stack stays in\nplace during system call processing event though the original user\nstack may or may not be accessible.");
            }

            if (ArchKernelStack.Value)
            {
                ArchKernelStacksize = this.Config<int>("ARCH_KERNEL_STACKSIZE")
                    .Prompt("Kernel stack size")
                    .Default(1568)
                    .Help("The common size of each process's kernel stack");
            }

            ArchPgpoolMapping = this.Config<bool>("ARCH_PGPOOL_MAPPING")
                .Prompt("Have page pool mapping")
                .Default(false)
                .Help("If there is a MMU mapping in place for the page pool memory, then\nthis mapping can be utilized to simplify some page table operations.\nOtherwise, a temporary mapping will have to be established each time\nit is necessary to modify the contents of a page.");

            if (ArchPgpoolMapping.Value)
            {
                ArchPgpoolPbase = this.Config<Hex>("ARCH_PGPOOL_PBASE")
                    .Prompt("Page pool physical address")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("The physical address of the start of the page pool memory.  This\nsetting is probably equivalent to other platform specific definitions\nbut is required again in order to modularize the common address\nenvironment logic.");

                ArchPgpoolVbase = this.Config<Hex>("ARCH_PGPOOL_VBASE")
                    .Prompt("Page pool virtual address")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("The virtual address of the start of the page pool memory.  This\nsetting is probably equivalent to other platform specific definitions\nbut is required again in order to modularize the common address\nenvironment logic.");

                ArchPgpoolSize = this.Config<int>("ARCH_PGPOOL_SIZE")
                    .Prompt("Page pool size (bytes)")
                    .Default(0)
                    .Help("The size of the page pool memory in bytes.  This setting is probably\nequivalent  to other platform specific definitions but is required again\nin order to modularize the common address environment logic.");
            }
        }

        Ncpus = this.Config<int>("NCPUS")
            .Prompt("Number of CPUs we will use")
            .Default(static () => Symbols.SmpNcpus.Raw, when: static () => Symbols.Smp.Value)
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
            .Help("Number of CPUs we will use.");

        if (Symbols.BuildKernel.Value && ArchUseMmu.Value && !Symbols.ArchRompgtable.Value && !Symbols.LegacyPaging.Value)
        {
            Paging = this.Config<bool>("PAGING")
                .Prompt("On-demand paging")
                .Default(false)
                .Help("If set =y in your configuration file, this setting will enable on-demand\npaging, which relies on a MMU to enable larger virtual memory spaces\nand map it to physical memory on-demand (usually during a page-fault\nexception).");
        }

        if (Symbols.Experimental.Value && ArchUseMmu.Value && !Symbols.ArchRompgtable.Value)
        {
            LegacyPaging = this.Config<bool>("LEGACY_PAGING", isMenu: true)
                .Prompt("Legacy On-demand paging")
                .Default(false)
                .Help("If set =y in your configuration file, this setting will enable lazy loading\nbacked up by the experimental on-demand paging feature as described in\nhttps://nuttx.apache.org/docs/latest/components/paging.html.");
        }

        if (LegacyPaging.Value)
        {
            PagingPagesize = this.Config<int>("PAGING_PAGESIZE")
                .Prompt("Page size (bytes)")
                .Default(4096)
                .Help("The size of one managed page.  This must be a value supported by the\nprocessor's memory management unit");

            PagingNlocked = this.Config<int>("PAGING_NLOCKED")
                .Prompt("Number of locked pages")
                .Default(48)
                .Help("This is the number of locked pages in the memory map.");

            PagingCustomBase = this.Config<bool>("PAGING_CUSTOM_BASE")
                .Prompt("Custom paging base address")
                .Default(false)
                .Help("By default, the page begins at RAM_START/VSTART.  That base address\ncan be changed if this value is selected.");

            if (PagingCustomBase.Value)
            {
                PagingLockedPbase = this.Config<Hex>("PAGING_LOCKED_PBASE")
                    .Prompt("Physical base address");

                PagingLockedVbase = this.Config<Hex>("PAGING_LOCKED_VBASE")
                    .Prompt("Virtual base address");
            }

            PagingNppaged = this.Config<int>("PAGING_NPPAGED")
                .Prompt("Number of physical pages")
                .Default(256)
                .Help("This is the number of physical pages available to support the paged\ntext region.");

            PagingNvpaged = this.Config<int>("PAGING_NVPAGED")
                .Prompt("Number of virtual pages")
                .Default(1024)
                .Help("This actual size of the virtual paged text region (in pages).  This\nis also the number of virtual pages required to span the entire\npaged region. The on-demand paging  feature is intended to support\nonly the case where the virtual paged text area is much larger the\navailable physical pages.  Otherwise, why would you enable on-demand paging?");

            PagingNdata = this.Config<int>("PAGING_NDATA")
                .Prompt("Number of data pages")
                .Default(256)
                .Help("This is the number of data pages in the memory map.  The data region\nwill extend to the end of RAM unless overridden by a setting in the\nconfiguration file.\n\nNOTE:  In some architectures, it may be necessary to take some memory\nfrom the end of RAM for page tables or other system usage.  The\nconfiguration settings and linker directives must be cognizant of\nthat: PAGING_NDATA should be defined to prevent the data region from\nextending all the way to the end of memory.");

            PagingDefprio = this.Config<int>("PAGING_DEFPRIO")
                .Prompt("Page fill worker thread priority")
                .Default(100)
                .Help("The default, minimum priority of the page fill worker thread.  The\npriority of the page fill work thread will be boosted  boosted\ndynamically so that it matches the priority of the task on behalf\nof which it performs the fill.  This defines the minimum priority\nthat will be used. Default: 100.");

            PagingStacksize = this.Config<int>("PAGING_STACKSIZE")
                .Prompt("Page fill worker thread stack size")
                .Default(1024)
                .Help("Defines the size of the allocated stack for the page fill worker\nthread. Default: 1024.");

            PagingBlockingfill = this.Config<bool>("PAGING_BLOCKINGFILL")
                .Prompt("Blocking fill")
                .Default(false)
                .Help("The architecture specific up_fillpage() function may be blocking\nor non-blocking.  If defined, this setting indicates that the\nup_fillpage() implementation will block until the transfer is\ncompleted. Default:  Undefined (non-blocking).");

            PagingWorkperiod = this.Config<int>("PAGING_WORKPERIOD")
                .Prompt("Work period (usec)")
                .Default(500000)
                .Help("The page fill worker thread will wake periodically even if there\nis no mapping to do.  This selection controls that wake-up period\n(in microseconds).  This wake-up a failsafe that will handle any\ncases where a single is lost (that would really be a bug and\nshouldn't happen!) and also supports timeouts for case of non-\nblocking, asynchronous fills (see CONFIG_PAGING_TIMEOUT_TICKS).");

            PagingTimeout = this.Config<bool>("PAGING_TIMEOUT")
                .Prompt("Paging timeout")
                .Default(false)
                .Help("If defined, the implementation will monitor the (asynchronous) page\nfill logic.  If the fill takes longer than than a timeout value,\nthen a fatal error will be declared. Default: No timeouts monitored");

            if (PagingTimeout.Value)
            {
                PagingTimeoutTicks = this.Config<int>("PAGING_TIMEOUT_TICKS")
                    .Prompt("Paging timeout ticks")
                    .Default(10)
                    .Help("If PAGING_TIMEOUT is defined, then implementation will monitor the\n(asynchronous) page fill logic.  If the fill takes longer than this\nnumber if microseconds, then a fatal error will be declared.\nDefault: No timeouts monitored");
            }
        }

        if (ArchHaveIrqprio.Value)
        {
            ArchIrqprio = this.Config<bool>("ARCH_IRQPRIO")
                .Prompt("Prioritized interrupt support")
                .Default(false)
                .Help("Enable support for prioritized interrupts.\n\nNOTE: The use of interrupt priorities implies that you also have\nsupport for nested interrupts.  Most architectures do not support\nnesting of interrupts or, if they do, they only supported nested\ninterrupts with certain configuration options.  So this selection\nshould be used with caution.");
        }

        ArchStackdump = this.Config<bool>("ARCH_STACKDUMP")
            .Prompt("Dump stack on assertions")
            .Default(false)
            .Help("Enable to do stack dumps after assertions");
        if (Symbols.ArchStackdump.Value)
        {
            Symbols.DebugAlert.Value = true;
        }

        ArchHaveRegcpy = this.Config<bool>("ARCH_HAVE_REGCPY")
            .Prompt("common copy of cpu regs")
            .Default(false)
            .Help("Supports context data copying with different architectures");

        if (ArchStackdump.Value)
        {
            ArchStackdumpMaxLength = this.Config<int>("ARCH_STACKDUMP_MAX_LENGTH")
                .Prompt("The maximum length for dump stack on assertions")
                .Default(0);
        }

        if (Symbols.UsbdevTrace.Value)
        {
            ArchUsbdump = this.Config<bool>("ARCH_USBDUMP")
                .Prompt("Dump USB trace data")
                .Default(false)
                .Help("Enable to do USB trace after assertions");
        }

        ArchDeadlockdump = this.Config<bool>("ARCH_DEADLOCKDUMP")
            .Prompt("Dump dead lock thread")
            .Default(static () => RuleValue.From("n"))
            .Help("This option will dump the dead lock thread when assert happen..");

        if (!Architecture.Is(CpuArchitecture.Riscv))
        {
            EndianBig = this.Config<bool>("ENDIAN_BIG")
                .Prompt("Big Endian Architecture")
                .Default(false)
                .Help("Select if architecture operates using big-endian byte ordering.");
        }

        ArchIdleCustom = this.Config<bool>("ARCH_IDLE_CUSTOM")
            .Prompt("Custom IDLE loop")
            .Default(false)
            .Help("Each architecture provides a \"default\" IDLE loop that exits when the\nMCU has nothing else to do.  This default IDLE loop can be replaced\nby a custom, board-specific IDLE loop by setting this option.  Such\na custom IDLE loop may do things like a continuous built-in test or\nperhaps or IDLE low power operations.\n\nNOTE: As of this writing, this capability is only supported by ARM\nand MIPS architectures.  However, the implementation is trivial:  If\nCONFIG_ARCH_IDLE_CUSTOM is defined, then the default IDLE loop file\nis not included in the MCU-specific Make.defs file.");

        if (Symbols.Pm.Value)
        {
            ArchCustomPminit = this.Config<bool>("ARCH_CUSTOM_PMINIT")
                .Prompt("Custom PM initialization")
                .Default(false)
                .Help("Each architecture provides default power management (PM)\ninitialization that is called automatically when the system is\nstarted. This default PM initialization can be replaced by custom,\nboard-specific PM initialization by setting this option.  Such a\ncustom initialization may do additional PM-related initialization\nthat is unique to the board power management requirements.\n\nNOTE: As of this writing, this capability is only supported by the\nSTM32.  However, the implementation is trivial:  If CONFIG_ARCH_CUSTOM_PMINIT,\nthen the default PM initialization is not included in the MCU-specific\nMake.defs file.");
        }

        ArchHaveRamfuncs = this.Config<bool>("ARCH_HAVE_RAMFUNCS")
            .Default(false);

        if (ArchHaveRamfuncs.Value)
        {
            ArchRamfuncs = this.Config<bool>("ARCH_RAMFUNCS")
                .Prompt("Copy functions to RAM on startup")
                .Default(true)
                .Help("Copy some functions to RAM at boot time.  This is done in some\narchitectures to improve performance.  In other cases, it is done\nso that FLASH can be reconfigured while the MCU executes out of\nSRAM.");
        }

        ArchHaveCustomVectors = this.Config<bool>("ARCH_HAVE_CUSTOM_VECTORS")
            .Default(false)
            .Help("If ARCH_HAVE_CUSTOM_VECTORS is defined, Chip should provide vectors\ntable as an optimization.");

        ArchHaveRamvectors = this.Config<bool>("ARCH_HAVE_RAMVECTORS")
            .Default(false);

        if (ArchHaveRamvectors.Value)
        {
            ArchRamvectors = this.Config<bool>("ARCH_RAMVECTORS")
                .Prompt("Support RAM interrupt vectors")
                .Default(false)
                .Help("If ARCH_RAMVECTORS is defined, then the architecture will support\nmodifiable vectors in a RAM-based vector table.");
        }

        ArchMinimalVectortable = this.Config<bool>("ARCH_MINIMAL_VECTORTABLE")
            .Prompt("Minimal RAM usage for vector table")
            .Default(false)
            .Help("Use a minimum amount of RAM for the vector table.\n\nInstead of allowing irq_attach() to work for all interrupt vectors,\nrestrict to only working for a select few (defined in your board\nconfiguration). This can dramatically reduce the amount of RAM used\nbe your vector table.\n\nTo use this setting, you must have a file in your board config that\nprovides:\n\n  #include <nuttx/arch.h>\n  const irq_mapped_t g_irqmap[NR_IRQS] =\n  {\n    ... IRQ to index mapping values ...\n  };\n\nThis table is index by the hardware IRQ number and provides a value\nin the range of 0 to CONFIG_ARCH_NUSER_INTERRUPTS that is the new,\nmapped index into the vector table.  Unused, unmapped interrupts\nshould be set to IRQMAPPED_MAX.  So, for example, if g_irqmap[37]\n== 24, then the hardware interrupt vector 37 will be mapped to the\ninterrupt vector table at index 24.  if g_irqmap[42] ==\nIRQMAPPED_MAX, then hardware interrupt vector 42 is not used and\nif it occurs will result in an unexpected interrupt crash.");

        if (ArchMinimalVectortable.Value)
        {
            ArchMinimalVectortableDynamic = this.Config<bool>("ARCH_MINIMAL_VECTORTABLE_DYNAMIC")
                .Prompt("Dynamic Minimal RAM usage for vector table")
                .Default(false)
                .Help("Use a minimum amount of RAM for the vector table.");
        }

        if (ArchMinimalVectortableDynamic.Value)
        {
            ArchIrqToNdx = this.Config<bool>("ARCH_IRQ_TO_NDX")
                .Prompt("IRQ to index mapping")
                .Default(false)
                .Help("Use architecture-specific up_irq_to_ndx() interface to map IRQ\nnumbers to vector table indices, instead of using a RAM-based\ng_irqmap[] array.\n\nThis feature allows architectures to leverage hardware resources\n(such as registers or other storage) to maintain the IRQ-to-index\nmapping, significantly reducing RAM usage.");
        }

        if (ArchMinimalVectortable.Value)
        {
            ArchNuserInterrupts = this.Config<int>("ARCH_NUSER_INTERRUPTS")
                .Prompt("Number of interrupts")
                .Default(0)
                .Help("If CONFIG_ARCH_MINIMAL_VECTORTABLE is defined, then this setting\ndefines the actual number of valid, mapped interrupts in g_irqmap.\nThis number will be the new size of the OS vector table");
        }

        if (Symbols.DebugFeatures.Value)
        {
            BringUpOptions = this.Add(new ArchBringUpOptionsMenu());
        }

        this.Comment("Board Settings");

        if (!ArchHaveDynamicUdelay.Value)
        {
            BoardLoopspermsec = this.Config<int>("BOARD_LOOPSPERMSEC")
                .Prompt("Delay loops per millisecond")
                .Default(-1)
                .Help("Simple delay loops are used by some logic, especially during boot-up,\ndriver initialization. These delay loops must be calibrated for each\nboard in order to assure accurate timing by the delay loops. You can\ndo so with `calib_udelay` (EXAMPLES_CALIB_UDELAY).");
        }

        this.Comment("Interrupt options");

        ArchHaveInterruptstack = this.Config<bool>("ARCH_HAVE_INTERRUPTSTACK")
            .Default(false);

        if (ArchHaveInterruptstack.Value)
        {
            ArchInterruptstack = this.Config<int>("ARCH_INTERRUPTSTACK")
                .Prompt("Interrupt Stack Size")
                .Default(0)
                .Help("This architecture supports an interrupt stack. If defined, this symbol\nwill be the size of the interrupt stack in bytes.  If not defined (or\ndefined to be zero), the user task stacks will be used during interrupt\nhandling.");
        }

        ArchHaveHipriInterrupt = this.Config<bool>("ARCH_HAVE_HIPRI_INTERRUPT")
            .Default(false);

        if (ArchHaveHipriInterrupt.Value && ArchHaveIrqprio.Value)
        {
            ArchHipriInterrupt = this.Config<bool>("ARCH_HIPRI_INTERRUPT")
                .Prompt("High priority interrupts")
                .Default(false)
                .Help("NOTE: This description is currently unique to the Cortex-M family\nwhich is the only family that currently supports this feature.  The\ngeneral feature is not conceptually unique to the Cortex-M but if it\nis extended to any other family, then this discussion will have to\nbe generalized.\n\nIn the normal cases, interrupts are not nest-able and all interrupts\nrun at an execution priority between NVIC_SYSH_PRIORITY_MIN and\nNVIC_SYSH_PRIORITY_MAX (with NVIC_SYSH_PRIORITY_MAX reserved for\nSVCall).\n\nIf, in addition, ARCH_HIPRI_INTERRUPT is defined, then special high\npriority interrupts are supported.  These are not \"nested\" in the\nnormal sense of the word.  These high priority interrupts can\ninterrupt normal processing but execute outside of OS (although they\ncan \"get back into the game\" via a PendSV interrupt).\n\nHow do you specify a high priority interrupt?  You need to do two\nthings:\n\n        1) You need to change the address in the vector table so that\n           the high priority interrupt vectors to your special C\n           interrupt handler.  There are two ways to do this:\n\n           a) If you select CONFIG_ARCH_RAMVECTORS, then vectors will\n              be kept in RAM and the system will support the interface:\n\n              int up_ramvec_attach(int irq, up_vector_t vector)\n\n              that can be used to attach your C interrupt handler to the\n              vector at run time.\n\n           b) Alternatively, you could keep your vectors in FLASH but in\n              order to this, you would have to develop your own custom\n              vector table.\n\n        2) Then set the priority of your interrupt to NVIC to\n           NVIC_SYSH_HIGH_PRIORITY using the standard interface:\n\n           int up_prioritize_irq(int irq, int priority)\n\nNOTE: ARCH_INTERRUPTSTACK must be set in kernel mode (BUILD_KERNEL).\nIn kernel mode without an interrupt stack, the interrupt handler\nwill set the MSP to the stack pointer of the interrupted thread.  If\nthe interrupted thread was a privileged thread, that will be the MSP\notherwise it will be the PSP.  If the PSP is used, then the value of\nthe MSP will be invalid when the interrupt handler returns because\nit will be a pointer to an old position in the unprivileged stack.\nThen when the high priority interrupt occurs and uses this stale MSP,\nthere will most likely be a system failure.\n\nIf the interrupt stack is selected, on the other hand, then the\ninterrupt handler will always set the MSP to the interrupt\nstack.  So when the high priority interrupt occurs, it will either\nuse the MSP of the last privileged thread to run or, in the case of\nthe nested interrupt, the interrupt stack if no privileged task has\nrun");
            if (Symbols.ArchHipriInterrupt.Value)
            {
                Symbols.ArchIrqprio.Value = true;
            }
        }

        this.Comment("Boot options");

        SelectedBootMode = this.Choice<BootMode>(choice =>
        {
            choice.Prompt("Boot Mode");
            choice.Default(BootMode.Runfromflash);

            choice.Option(BootMode.Runfromextsram, "BOOT_RUNFROMEXTSRAM", "Run from external SRAM")
                .Help("Some configuration support booting and running from external SRAM.");

            choice.Option(BootMode.Runfromflash, "BOOT_RUNFROMFLASH", "Boot and run from flash")
                .Help("Most configurations support XIP operation from FLASH but must copy\ninitialized .data sections to RAM. (This is the default).");

            choice.Option(BootMode.Runfromisram, "BOOT_RUNFROMISRAM", "Boot and run from internal SRAM")
                .Help("Some configuration support booting and running from internal SRAM.");

            choice.Option(BootMode.Runfromsdram, "BOOT_RUNFROMSDRAM", "Boot and run from external SDRAM")
                .Help("Some configuration support booting and running from external SDRAM.");

            choice.Option(BootMode.Copytoram, "BOOT_COPYTORAM", "Boot from FLASH but copy to ram")
                .Help("Some configurations boot in FLASH but copy themselves entirely into\nRAM for better performance.");
        });

        BootMemoryConfiguration = this.Add(new ArchBootMemoryConfigurationMenu());
    }
}

internal sealed class ArchCustomChipConfigurationMenu : Menu
{
    public Config<string> ArchChipCustomName { get; private set; } = null!;

    internal ArchCustomChipConfigurationMenu() : base("Custom Chip Configuration")
    {
        ArchChipCustomName = this.Config<string>("ARCH_CHIP_CUSTOM_NAME")
            .Prompt("Custom chip name")
            .Default("")
            .Help("This is a name for the chip.  It is not used except to return the\ninformation via the NSH uname command.");
    }
}

internal sealed class ArchBringUpOptionsMenu : Menu
{
    public Config<bool> SuppressClockConfig { get; private set; } = null!;
    public Config<bool> SuppressInterrupts { get; private set; } = null!;
    public Config<bool> SuppressTimerInts { get; private set; } = null!;
    public Config<bool> SuppressSerialInts { get; private set; } = null!;
    public Config<bool> SuppressUartConfig { get; private set; } = null!;

    internal ArchBringUpOptionsMenu() : base("Bring-Up Options")
    {
        SuppressClockConfig = this.Config<bool>("SUPPRESS_CLOCK_CONFIG")
            .Prompt("Suppress clock configuration")
            .Default(false)
            .Help("Do not configure clocking.  Instead relies on the reset clock\nconfiguration (or clock configuration provided by a bootloader).");

        SuppressInterrupts = this.Config<bool>("SUPPRESS_INTERRUPTS")
            .Prompt("Suppress all interrupts")
            .Default(false)
            .Help("Do not enable interrupts");

        SuppressTimerInts = this.Config<bool>("SUPPRESS_TIMER_INTS")
            .Prompt("No timer")
            .Default(false)
            .Help("Do not initialize or enable the system timer");

        SuppressSerialInts = this.Config<bool>("SUPPRESS_SERIAL_INTS")
            .Prompt("Suppress serial interrupts")
            .Default(false)
            .Help("Console will poll");

        SuppressUartConfig = this.Config<bool>("SUPPRESS_UART_CONFIG")
            .Prompt("Do no re-configure UART")
            .Default(false)
            .Help("Do not re-configure the serial console UART from its start-up state.\nThis is useful when a boot loader has already initialized the serial\nport.");
    }
}

internal sealed class ArchBootMemoryConfigurationMenu : Menu
{
    public Config<Hex> RamStart { get; private set; } = null!;
    public Config<Hex> RamVstart { get; private set; } = null!;
    public Config<int> RamSize { get; private set; } = null!;
    public Config<Hex> FlashStart { get; private set; } = null!;
    public Config<Hex> FlashVstart { get; private set; } = null!;
    public Config<int> FlashSize { get; private set; } = null!;
    public Config<bool> ArchHaveSdram { get; private set; } = null!;
    public Config<bool> BootSdramData { get; private set; } = null!;

    internal ArchBootMemoryConfigurationMenu() : base("Boot Memory Configuration")
    {
        RamStart = this.Config<Hex>("RAM_START")
            .Prompt("Primary RAM start address (physical)")
            .Default(static () => RuleValue.From("0x0"))
            .Help("The physical start address of primary installed RAM.  \"Primary\" RAM\nrefers to the RAM that you link program code into.  If program code\ndoes not execute out of RAM but from FLASH, then you may designate\nany block of RAM as \"primary.\"");

        if (Symbols.ArchUseMmu.Value)
        {
            RamVstart = this.Config<Hex>("RAM_VSTART")
                .Prompt("Primary RAM start address (virtual)")
                .Default(static () => RuleValue.From("0x0"))
                .Help("The virtual start address of installed primary RAM. \"Primary\" RAM\nrefers to the RAM that you link program code into.  If program code\ndoes not execute out of RAM but from FLASH, then you may designate\nany block of RAM as \"primary.\"");
        }

        RamSize = this.Config<int>("RAM_SIZE")
            .Prompt("Primary RAM size")
            .Default(0)
            .Help("The size in bytes of the installed primary RAM. \"Primary\" RAM\nrefers to the RAM that you link program code into.  If program code\ndoes not execute out of RAM but from FLASH, then you may designate\nany block of RAM as \"primary.\"");

        if (Symbols.BootRunfromflash.Value)
        {
            FlashStart = this.Config<Hex>("FLASH_START")
                .Prompt("Boot FLASH start address (physical)")
                .Default(static () => RuleValue.From("0x0"))
                .Help("The physical start address of installed boot FLASH.  \"Boot\" FLASH\nrefers to the FLASH that you link program code into.");

            if (Symbols.ArchUseMmu.Value)
            {
                FlashVstart = this.Config<Hex>("FLASH_VSTART")
                    .Prompt("Boot FLASH start address (virtual)")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("The virtual start address of installed boot FLASH.  \"Boot\" FLASH\nrefers to the FLASH that you link program code into.");
            }

            FlashSize = this.Config<int>("FLASH_SIZE")
                .Prompt("Boot FLASH size")
                .Default(0)
                .Help("The size in bytes of the installed boot FLASH.  \"Boot\" FLASH\nrefers to the FLASH that you link program code into.");
        }

        ArchHaveSdram = this.Config<bool>("ARCH_HAVE_SDRAM")
            .Default(false);

        if (ArchHaveSdram.Value && !Symbols.BootRunfromsdram.Value)
        {
            BootSdramData = this.Config<bool>("BOOT_SDRAM_DATA")
                .Prompt("Data in SDRAM")
                .Default(false)
                .Help("This selection should be set if data lies in SDRAM (vs. SRAM) and if\nSDRAM was not previously initialized by a loader.  Obviously, this\ndoes not apply if we booting from SDRAM because SDRAM must have been\ninitialized priority to loading NuttX into SDRAM.\n\nIn the case where SDRAM must be initialized by NuttX, the\ninitialization sequence is a little different: Normally, .data and\n.bss must be initialized before starting the system.  But in this\ncase SDRAM must be configured by board-specific logic before the\n.data and .bss sections can be initialized.");
        }
    }
}
