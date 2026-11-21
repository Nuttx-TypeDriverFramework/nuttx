using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV;

internal sealed class RiscVMenu : Menu
{
    public enum RiscVChipSelection { Fe310, K210, Litex, Bl602, Esp32c3Legacy, Esp32c3, Esp32c6, Esp32h2, Esp32p4, C906, Mpfs, Rv32m1, QemuRv, Hpm6000, Hpm6750, Jh7110, Bl808, K230, Sg2000, Eic7700x, Rp23xxRv, RiscvCustom }
    public enum ToolchainSelection { GnuRv64, GnuRv32, Clang, GnuRv64ilp32 }
    public enum LitexCoreSelection { Vexriscv, VexriscvSmp, Vexiiriscv }
    public Choice<RiscVChipSelection> SelectedRiscVChipSelection { get; private set; } = null!;
    public Config<bool> ArchRv32 { get; private set; } = null!;
    public Config<bool> ArchRv64 { get; private set; } = null!;
    public Config<bool> ArchRv64ilp32 { get; private set; } = null!;
    public Config<bool> ArchRvIsaM { get; private set; } = null!;
    public Config<bool> ArchRvIsaA { get; private set; } = null!;
    public Config<bool> ArchRvIsaC { get; private set; } = null!;
    public Config<bool> ArchRvIsaV { get; private set; } = null!;
    public Config<int> ArchRvVectorByteLength { get; private set; } = null!;
    public Config<bool> ArchRvMachineIsa113 { get; private set; } = null!;
    public Config<bool> ArchRvIsaZicsrZifencei { get; private set; } = null!;
    public Config<string> ArchRvExperimentalExtensions { get; private set; } = null!;
    public Config<string> ArchRvIsaVendorExtensions { get; private set; } = null!;
    public Config<int> ArchRvMmioBits { get; private set; } = null!;
    public Config<bool> ArchRvCpuidMap { get; private set; } = null!;
    public Config<int> ArchRvHartidBase { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<bool> ArchRiscvIntxcptExtensions { get; private set; } = null!;
    public Config<int> ArchRiscvIntxcptExtregs { get; private set; } = null!;
    public Config<bool> ArchMmuTypeSv39 { get; private set; } = null!;
    public Config<bool> ArchMmuTypeSv32 { get; private set; } = null!;
    public Config<bool> ArchMmuExtThead { get; private set; } = null!;
    public Config<bool> ArchHaveSMode { get; private set; } = null!;
    public Config<bool> ArchHaveMisalignException { get; private set; } = null!;
    public Config<bool> RiscvMisalignedHandler { get; private set; } = null!;
    public Config<bool> RiscvPercpuScratch { get; private set; } = null!;
    public Config<bool> ArchUseSMode { get; private set; } = null!;
    public Config<bool> ArchRvExtSstc { get; private set; } = null!;
    public Config<bool> ArchRvHaveAplic { get; private set; } = null!;
    public Config<bool> ArchRvExtAia { get; private set; } = null!;
    public Config<bool> ArchRvHaveImsic { get; private set; } = null!;
    public Choice<ToolchainSelection> SelectedToolchainSelection { get; private set; } = null!;
    public Config<bool> RiscvSemihostingHostfs { get; private set; } = null!;
    public Config<bool> RiscvSemihostingHostfsCacheCoherence { get; private set; } = null!;
    public Choice<LitexCoreSelection> SelectedLitexCoreSelection { get; private set; } = null!;

    internal RiscVMenu()
    {
        if (Symbols.ArchRiscv.Value)
        {
            this.Comment("RISC-V Options");

            SelectedRiscVChipSelection = this.Choice<RiscVChipSelection>(choice =>
            {
                choice.Prompt("RISC-V chip selection");
                choice.Default(RiscVChipSelection.RiscvCustom);

                choice.Option(RiscVChipSelection.Fe310, "ARCH_CHIP_FE310", "SiFive FE310")
                    .Help("SiFive FE310 processor (E31 RISC-V Core with MAC extensions).");
                if (choice.Is(RiscVChipSelection.Fe310))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.K210, "ARCH_CHIP_K210", "Kendryte K210")
                    .Help("Kendryte K210 processor (RISC-V 64bit core with GC extensions)");
                if (choice.Is(RiscVChipSelection.K210))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveTestset.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMisalignException.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Litex, "ARCH_CHIP_LITEX", "Enjoy Digital LITEX VEXRISCV")
                    .Help("Enjoy Digital LITEX VEXRISCV softcore processor (RV32IMA or RV64GC).");
                if (choice.Is(RiscVChipSelection.Litex))
                {
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchDcache.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.LibcFdt.Value = true;
                    Symbols.DeviceTree.Value = true;
                }

                choice.Option(RiscVChipSelection.Bl602, "ARCH_CHIP_BL602", "BouffaloLab BL602")
                    .Help("BouffaloLab BL602(rv32imfc)");
                if (choice.Is(RiscVChipSelection.Bl602))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveMisalignException.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Esp32c3Legacy, "ARCH_CHIP_ESP32C3_LEGACY", "Espressif ESP32-C3 (Legacy)")
                    .Help("Espressif ESP32-C3 (RV32IMC). Legacy implementation.");
                if (choice.Is(RiscVChipSelection.Esp32c3Legacy))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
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
                    Symbols.ArchHaveTextHeap.Value = true;
                    Symbols.ArchHaveBootloader.Value = true;
                    Symbols.ArchHavePerfEvents.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotCount.Value = true;
                    }
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotFastDivision.Value = true;
                    }
                }

                choice.Option(RiscVChipSelection.Esp32c3, "ARCH_CHIP_ESP32C3", "ESP32-C3")
                    .Help("ESP32-C3 chip with a single RISC-V IMC core, no embedded Flash memory");
                if (choice.Is(RiscVChipSelection.Esp32c3))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    if (!Symbols.EspressifSimpleBoot.Value)
                    {
                        Symbols.ArchHaveBootloader.Value = true;
                    }
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveRng.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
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
                    Symbols.EspressifSocRtcMemSupported.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotCount.Value = true;
                    }
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotFastDivision.Value = true;
                    }
                    Symbols.ArchMinimalVectortable.Value = true;
                }

                choice.Option(RiscVChipSelection.Esp32c6, "ARCH_CHIP_ESP32C6", "ESP32-C6")
                    .Help("Espressif ESP32-C6 (RV32IMAC).");
                if (choice.Is(RiscVChipSelection.Esp32c6))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    if (!Symbols.EspressifSimpleBoot.Value)
                    {
                        Symbols.ArchHaveBootloader.Value = true;
                    }
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveRng.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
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
                    Symbols.EspressifSocRtcMemSupported.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotCount.Value = true;
                    }
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotFastDivision.Value = true;
                    }
                    Symbols.ArchMinimalVectortable.Value = true;
                }

                choice.Option(RiscVChipSelection.Esp32h2, "ARCH_CHIP_ESP32H2", "ESP32-H2")
                    .Help("Espressif ESP32-H2 (RV32IMC).");
                if (choice.Is(RiscVChipSelection.Esp32h2))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    if (!Symbols.EspressifSimpleBoot.Value)
                    {
                        Symbols.ArchHaveBootloader.Value = true;
                    }
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveRng.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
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
                    Symbols.EspressifSocRtcMemSupported.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotCount.Value = true;
                    }
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotFastDivision.Value = true;
                    }
                    Symbols.ArchMinimalVectortable.Value = true;
                }

                choice.Option(RiscVChipSelection.Esp32p4, "ARCH_CHIP_ESP32P4", "ESP32-P4")
                    .Help("Espressif ESP32-P4 (RV32IMC).");
                if (choice.Is(RiscVChipSelection.Esp32p4))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    if (!Symbols.EspressifSimpleBoot.Value)
                    {
                        Symbols.ArchHaveBootloader.Value = true;
                    }
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveRng.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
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
                    Symbols.ArchHaveRamfuncs.Value = true;
                    if (Symbols.Oneshot.Value)
                    {
                        Symbols.OneshotCount.Value = true;
                    }
                    Symbols.ArchMinimalVectortable.Value = true;
                }

                choice.Option(RiscVChipSelection.C906, "ARCH_CHIP_C906", "THEAD C906")
                    .Help("THEAD C906 processor (RISC-V 64bit core with GCVX extensions).");
                if (choice.Is(RiscVChipSelection.C906))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Mpfs, "ARCH_CHIP_MPFS", "MicroChip Polarfire (MPFS)")
                    .Help("MicroChip Polarfire processor (RISC-V 64bit core with GCVX extensions).");
                if (choice.Is(RiscVChipSelection.Mpfs))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveSpiCsControl.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.ArchRvCpuidMap.Value = true;
                    Symbols.ArchHavePerfEvents.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Rv32m1, "ARCH_CHIP_RV32M1", "NXP RV32M1")
                    .Help("NXP RV32M1 processor (RISC-V Core with PULP extensions).");
                if (choice.Is(RiscVChipSelection.Rv32m1))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.QemuRv, "ARCH_CHIP_QEMU_RV", "QEMU RV")
                    .Help("QEMU Generic RV32/RV64 processor");
                if (choice.Is(RiscVChipSelection.QemuRv))
                {
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    if (Symbols.ArchChipQemuRv64.Value)
                    {
                        Symbols.ArchMmuTypeSv39.Value = true;
                    }
                    if (Symbols.ArchChipQemuRv32.Value)
                    {
                        Symbols.ArchMmuTypeSv32.Value = true;
                    }
                    if (Symbols.Nuttsbi.Value)
                    {
                        Symbols.NuttsbiLateInit.Value = true;
                    }
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                    Symbols.ArchHaveDebug.Value = true;
                }

                choice.Option(RiscVChipSelection.Hpm6000, "ARCH_CHIP_HPM6000", "Hpmicro HPM6000")
                    .Help("Hpmicro HPM6000 processor (D45 RISC-V Core with MAC extensions).");
                if (choice.Is(RiscVChipSelection.Hpm6000))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Hpm6750, "ARCH_CHIP_HPM6750", "Hpmicro HPM6750")
                    .Help("Hpmicro HPM6750 processor (D45 RISC-V Core with MAC extensions).");
                if (choice.Is(RiscVChipSelection.Hpm6750))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Jh7110, "ARCH_CHIP_JH7110", "StarFive JH7110")
                    .Help("StarFive JH7110 SoC.");
                if (choice.Is(RiscVChipSelection.Jh7110))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Bl808, "ARCH_CHIP_BL808", "Bouffalo Lab BL808")
                    .Help("Bouffalo Lab BL808 SoC.");
                if (choice.Is(RiscVChipSelection.Bl808))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchMmuExtThead.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.K230, "ARCH_CHIP_K230", "Kendryte K230")
                    .Help("Kendryte K230 SoC (RV64GCV and RV64GCVX C908 cores).");
                if (choice.Is(RiscVChipSelection.K230))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMisalignException.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    if (Symbols.Nuttsbi.Value)
                    {
                        Symbols.NuttsbiLateInit.Value = true;
                    }
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Sg2000, "ARCH_CHIP_SG2000", "SOPHGO SG2000")
                    .Help("SOPHGO SG2000 SoC.");
                if (choice.Is(RiscVChipSelection.Sg2000))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchMmuExtThead.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Eic7700x, "ARCH_CHIP_EIC7700X", "ESWIN EIC7700X")
                    .Help("ESWIN EIC7700X SoC.");
                if (choice.Is(RiscVChipSelection.Eic7700x))
                {
                    Symbols.ArchRv64.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchMmuTypeSv39.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveSMode.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(RiscVChipSelection.Rp23xxRv, "ARCH_CHIP_RP23XX_RV", "Raspberry Pi RP23XX RISC-V")
                    .Help("Raspberry Pi RP23XX architectures (RISC-V dual Hazard3).");
                if (choice.Is(RiscVChipSelection.Rp23xxRv))
                {
                    Symbols.ArchRv32.Value = true;
                    Symbols.ArchRvIsaM.Value = true;
                    Symbols.ArchRvIsaA.Value = true;
                    Symbols.ArchRvIsaC.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchBoardCommon.Value = true;
                }

                choice.Option(RiscVChipSelection.RiscvCustom, "ARCH_CHIP_RISCV_CUSTOM", "Custom RISC-V chip")
                    .Help("Select this option if there is no directory for the chip under arch/risc-v/src/.");
                if (choice.Is(RiscVChipSelection.RiscvCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchRv32 = this.Config<bool>("ARCH_RV32")
                .Default(false);

            ArchRv64 = this.Config<bool>("ARCH_RV64")
                .Default(false);
            if (Symbols.ArchRv64.Value)
            {
                if (!Symbols.ArchRv64ilp32.Value)
                {
                    Symbols.Arch64Bit.Value = true;
                }
            }

            if (ArchRv64.Value)
            {
                ArchRv64ilp32 = this.Config<bool>("ARCH_RV64ILP32")
                    .Default(false);
            }

            ArchRvIsaM = this.Config<bool>("ARCH_RV_ISA_M")
                .Default(false);

            ArchRvIsaA = this.Config<bool>("ARCH_RV_ISA_A")
                .Default(false);
            if (Symbols.ArchRvIsaA.Value)
            {
                Symbols.ArchHaveTestset.Value = true;
            }

            ArchRvIsaC = this.Config<bool>("ARCH_RV_ISA_C")
                .Default(false);

            if (Symbols.ArchFpu.Value)
            {
                ArchRvIsaV = this.Config<bool>("ARCH_RV_ISA_V")
                    .Default(false);
            }

            if (ArchRvIsaV.Value)
            {
                ArchRvVectorByteLength = this.Config<int>("ARCH_RV_VECTOR_BYTE_LENGTH")
                    .Prompt("Vector Register Length in bytes")
                    .Default(32)
                    .Help("Predefined vector register length. If CSR vlenb is greater than the\ncurrent reserved value, appropriate memory will be allocated to\nsave/restore the vector registers.\nThe XLEN-bit-wide read-only CSR vlenb holds the value VLEN/8, i.e.,\nthe vector register length in bytes.  The value in vlenb is a\ndesign-time constant in any implementation.  Without this CSR, several\ninstructions are needed to calculate VLEN in bytes. The code has to\ndisturb current vl and vtype settings which require them to be saved and restored.");
            }

            ArchRvMachineIsa113 = this.Config<bool>("ARCH_RV_MACHINE_ISA_1_13")
                .Prompt("Machine ISA Version 1.13 or later")
                .Default(false)
                .Help("Indicates support for Machine ISA Version 1.13 or later.\nThis version defined hardware error and software check exception codes,\nwhich extend the range of exception codes from 0 ~ 15 to 0 ~ 19.");

            ArchRvIsaZicsrZifencei = this.Config<bool>("ARCH_RV_ISA_ZICSR_ZIFENCEI")
                .Prompt("Enable Zicsr and Zifencei extensions (GCC >= 12.1.0.)")
                .Default(true)
                .Help("https://sourceware.org/git/?p=binutils-gdb.git;a=commit;h=aed44286efa8ae8717a77d94b51ac3614e2ca6dc\nhttps://gcc.gnu.org/git/?p=gcc.git;a=commit;h=98416dbb0a62579d4a7a4a76bab51b5b52fec2cd\nGCC-12.1.0 bumped the default ISA spec to the newer 20191213 version,\nwhich moves some instructions from the I extension to the Zicsr and\nZifencei extensions. This requires explicitly specifying Zicsr and\nZifencei when GCC >= 12.1.0. To make life easier, and avoid forcing\ntoolchains that default to a newer ISA spec to version 2.2. For\nclang < 17 or GCC < 11.3.0, for which this is not possible or need\nspecial treatment.");

            if (Symbols.RiscvToolchainClang.Value)
            {
                ArchRvExperimentalExtensions = this.Config<string>("ARCH_RV_EXPERIMENTAL_EXTENSIONS")
                    .Prompt("LLVM RISC-V Experimental Extensions")
                    .Default("")
                    .Help("This option allows the platform to enable experimental extensions,\nLLVM supports (to various degrees) a number of experimental extensions.\nAll experimental extensions have experimental- as a prefix. There is\nexplicitly no compatibility promised between versions of the toolchain,\nand regular users are strongly advised not to make use of experimental\nextensions before they reach ratification.");
            }

            ArchRvIsaVendorExtensions = this.Config<string>("ARCH_RV_ISA_VENDOR_EXTENSIONS")
                .Prompt("Vendor Custom RISC-V Instruction Set Architecture Extensions")
                .Default("")
                .Help("This option allows the platform to enable some vendor-customized ISA extensions,\nE.g OpenHW, SiFive, T-Head.\n\nSiFive Intelligence Extensions:\n    SiFive Vector Coprocessor Interface(VCIX): xsfvcp\n    SiFive FP32-to-int8 Ranged Clip Instructions: Xsfvfnrclipxfqf\n    SiFive Matrix Multiply Accumulate Instructions: Xsfvfwmaccqqq\n    SiFive Int8 Matrix Multiplication Instructions: XSFvqmaccqoq\nCommand Line:\n    xsfvcp0p1_xsfvfnrclipxfqf0p1_xsfvfwmaccqqq0p1_xsfvqmaccqoq0p1");

            ArchRvMmioBits = this.Config<int>("ARCH_RV_MMIO_BITS")
                .Default(32, when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.K230))
                .Default(32, when: () => ArchRv32.Value)
                .Default(64, when: () => ArchRv64.Value);

            ArchRvCpuidMap = this.Config<bool>("ARCH_RV_CPUID_MAP")
                .Prompt("Enable CPUID mapping")
                .Default(false)
                .Help("Enable CPUID mapping for systems where the hardware CPU IDs\nneed to be mapped to logical CPU IDs. This is useful for\nsystems with non-contiguous or non-linear CPU numbering.");

            ArchRvHartidBase = this.Config<int>("ARCH_RV_HARTID_BASE")
                .Prompt("Base hartid of this cluster")
                .Default(0)
                .Help("This setting is used in multi-cluster RISC-V systems where each hardware\nthread (hart) has a globally unique mhartid value.\n\nPurpose:\n- Maps global hardware thread IDs (mhartid) to cluster-local IDs\n- Enables NuttX to work with cluster-local hart IDs while maintaining\n  global uniqueness across the system\n\nExample:\nIn a system with:\n- Cluster A: harts 100-103\n- Cluster B: harts 200-203\n- Cluster C: harts 300-303\n\nIf this is Cluster B's configuration, set ARCH_RV_HARTID_BASE=200.\nNuttX will then map:\n- Global hart 200 -> Local hart 0\n- Global hart 201 -> Local hart 1\n- Global hart 202 -> Local hart 2\n- Global hart 203 -> Local hart 3\n\nKey Points:\n1. SMP_NCPUS defines the number of harts in this cluster\n2. Global hart IDs within a cluster must be consecutive\n3. Some chips like K230 don't use global mhartid numbering\n4. The base value should match the starting mhartid of this cluster\n5. Local hart IDs always start from 0 within each cluster\n\nSpecial Cases:\n- For chips like K230 that don't use global mhartid numbering,\n  this value should typically be set to 0\n- In single-cluster systems, this can usually remain at default (0)");

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("rv32", when: () => ArchRv32.Value)
                .Default("rv64", when: () => ArchRv64.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("fe310", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Fe310))
                .Default("k210", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.K210))
                .Default("litex", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Litex))
                .Default("bl602", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Bl602))
                .Default("esp32c3-legacy", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c3Legacy))
                .Default("esp32c3", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c3))
                .Default("esp32c6", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c6))
                .Default("esp32h2", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32h2))
                .Default("esp32p4", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32p4))
                .Default("c906", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.C906))
                .Default("mpfs", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Mpfs))
                .Default("rv32m1", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Rv32m1))
                .Default("qemu-rv", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.QemuRv))
                .Default("hpm6000", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Hpm6000))
                .Default("hpm6750", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Hpm6750))
                .Default("jh7110", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Jh7110))
                .Default("bl808", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Bl808))
                .Default("k230", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.K230))
                .Default("sg2000", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Sg2000))
                .Default("eic7700x", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Eic7700x))
                .Default("rp23xx-rv", when: () => SelectedRiscVChipSelection.Is(RiscVChipSelection.Rp23xxRv));

            ArchRiscvIntxcptExtensions = this.Config<bool>("ARCH_RISCV_INTXCPT_EXTENSIONS")
                .Prompt("RISC-V Integer Context Extensions")
                .Default(false)
                .Help("RISC-V could be customized with extensions. Some Integer Context\nRegisters have to be saved and restored when Contexts switch.");

            if (ArchRiscvIntxcptExtensions.Value)
            {
                ArchRiscvIntxcptExtregs = this.Config<int>("ARCH_RISCV_INTXCPT_EXTREGS")
                    .Prompt("Number of Extral RISC-V Integer Context Registers")
                    .Default(0);
            }

            ArchMmuTypeSv39 = this.Config<bool>("ARCH_MMU_TYPE_SV39")
                .Default(false);
            if (Symbols.ArchMmuTypeSv39.Value)
            {
                Symbols.ArchHaveMmu.Value = true;
            }

            ArchMmuTypeSv32 = this.Config<bool>("ARCH_MMU_TYPE_SV32")
                .Default(false);
            if (Symbols.ArchMmuTypeSv32.Value)
            {
                Symbols.ArchHaveMmu.Value = true;
            }

            if (Symbols.ArchHaveMmu.Value)
            {
                ArchMmuExtThead = this.Config<bool>("ARCH_MMU_EXT_THEAD")
                    .Prompt("Enable T-Head MMU extension support")
                    .Default(false)
                    .Help("Enable support for T-Head MMU extension.");
            }

            ArchHaveSMode = this.Config<bool>("ARCH_HAVE_S_MODE")
                .Default(false);

            ArchHaveMisalignException = this.Config<bool>("ARCH_HAVE_MISALIGN_EXCEPTION")
                .Default(false)
                .Help("The chip will raise a exception while misaligned memory access.");

            if (ArchHaveMisalignException.Value)
            {
                RiscvMisalignedHandler = this.Config<bool>("RISCV_MISALIGNED_HANDLER")
                    .Prompt("Software misaligned memory access handler")
                    .Default(true);
            }

            RiscvPercpuScratch = this.Config<bool>("RISCV_PERCPU_SCRATCH")
                .Prompt("Enable Scratch-based Per-CPU storage")
                .Default(true, when: static () => Symbols.LibSyscall.Value)
                .Help("In some special chipsets, multiple CPUs may be bundled in one hardware\nthread cluster, which results in hartid and cpuindex not being exactly\nthe same.\nThis option will enable Scratch-based Per-CPU storage to distinguish\nthe real cpu index.");

            if (ArchHaveSMode.Value)
            {
                ArchUseSMode = this.Config<bool>("ARCH_USE_S_MODE")
                    .Prompt("Run NuttX in S-mode")
                    .Default(false)
                    .Help("Most of the RISC-V implementations run in M-mode (flat addressing)\nand/or U-mode (in case of separate kernel-/userspaces). This provides\nan option to run the kernel in S-mode, if the target supports it.");
                if (Symbols.ArchUseSMode.Value)
                {
                    Symbols.RiscvPercpuScratch.Value = true;
                }
            }

            if (ArchUseSMode.Value)
            {
                ArchRvExtSstc = this.Config<bool>("ARCH_RV_EXT_SSTC")
                    .Prompt("Enable RISC-V SSTC extension support")
                    .Default(false);
            }

            ArchRvHaveAplic = this.Config<bool>("ARCH_RV_HAVE_APLIC")
                .Prompt("Enable RISC-V Advanced Platform-Level Interrupt Controller support")
                .Default(false)
                .Help("Instead of PLIC, RISC-V also defines Advanced Platform-Level Interrupt\nController (APLIC) to provide flexible interrupt control. This device\nis not backward compatible with PLIC.");

            ArchRvExtAia = this.Config<bool>("ARCH_RV_EXT_AIA")
                .Prompt("Enable RISC-V SxAIA support")
                .Default(false)
                .Help("Advanced Interrupt Architecture defines necessary features that\nimpact the ISA at a hart. This should not be selected if the\ntarget does not support SxAIA for the operating mode of NuttX.");

            if (ArchRvExtAia.Value)
            {
                ArchRvHaveImsic = this.Config<bool>("ARCH_RV_HAVE_IMSIC")
                    .Prompt("Enable RISC-V AIA Incoming Message Controller support")
                    .Default(false);
            }

            SelectedToolchainSelection = this.Choice<ToolchainSelection>(choice =>
            {
                choice.Prompt("Toolchain Selection");
                choice.Default(ToolchainSelection.GnuRv64);

                choice.Option(ToolchainSelection.GnuRv64, "RISCV_TOOLCHAIN_GNU_RV64", "Generic GNU RV64 toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 5.2 or newer)\nconfigured for riscv64-unknown-elf.");
                if (choice.Is(ToolchainSelection.GnuRv64))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }

                choice.Option(ToolchainSelection.GnuRv32, "RISCV_TOOLCHAIN_GNU_RV32", "Generic GNU RV32 toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 5.2 or newer)\nconfigured for riscv32-unknown-elf.");
                if (choice.Is(ToolchainSelection.GnuRv32))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                }

                choice.Option(ToolchainSelection.Clang, "RISCV_TOOLCHAIN_CLANG", "LLVM Clang toolchain");
                if (choice.Is(ToolchainSelection.Clang))
                {
                    Symbols.ArchToolchainClang.Value = true;
                }

                choice.Option(ToolchainSelection.GnuRv64ilp32, "RISCV_TOOLCHAIN_GNU_RV64ILP32", "Generic GNU RV64ILP32 toolchain")
                    .Help("This option work with Ruyisdk toolchain (GCC 13 or newer)\nconfigured for riscv64-unknown-elf.");
                if (choice.Is(ToolchainSelection.GnuRv64ilp32))
                {
                    Symbols.ArchToolchainGnu.Value = true;
                    Symbols.ArchRv64ilp32.Value = true;
                }
            });

            if (Symbols.FsHostfs.Value)
            {
                RiscvSemihostingHostfs = this.Config<bool>("RISCV_SEMIHOSTING_HOSTFS")
                    .Prompt("Semihosting HostFS")
                    .Help("Mount HostFS through semihosting.\n\nThis doesn't support some directory operations like readdir because\nof the limitations of semihosting mechanism.");
            }

            if (RiscvSemihostingHostfs.Value)
            {
                if (Symbols.ArchDcache.Value)
                {
                    RiscvSemihostingHostfsCacheCoherence = this.Config<bool>("RISCV_SEMIHOSTING_HOSTFS_CACHE_COHERENCE")
                        .Prompt("Cache coherence in semihosting hostfs")
                        .Help("Flush & Invalidate cache before & after bkpt instruction.");
                }
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Litex))
            {
                SelectedLitexCoreSelection = this.Choice<LitexCoreSelection>(choice =>
                {
                    choice.Prompt("LITEX Core Selection");
                    choice.Default(LitexCoreSelection.Vexriscv);

                    choice.Option(LitexCoreSelection.Vexriscv, "LITEX_CORE_VEXRISCV", "vexriscv core");
                    if (choice.Is(LitexCoreSelection.Vexriscv))
                    {
                        Symbols.ArchRv32.Value = true;
                    }

                    choice.Option(LitexCoreSelection.VexriscvSmp, "LITEX_CORE_VEXRISCV_SMP", "vexriscv_smp core");
                    if (choice.Is(LitexCoreSelection.VexriscvSmp))
                    {
                        Symbols.ArchRv32.Value = true;
                        Symbols.ArchHaveMpu.Value = true;
                        Symbols.ArchRvIsaC.Value = true;
                        Symbols.ArchMmuTypeSv32.Value = true;
                        Symbols.ArchHaveAddrenv.Value = true;
                        Symbols.ArchNeedAddrenvMapping.Value = true;
                        Symbols.ArchHaveSMode.Value = true;
                        Symbols.ArchHaveElfExecutable.Value = true;
                        Symbols.ArchHavePerfEvents.Value = true;
                    }

                    choice.Option(LitexCoreSelection.Vexiiriscv, "LITEX_CORE_VEXIIRISCV", "vexiiriscv core");
                    if (choice.Is(LitexCoreSelection.Vexiiriscv))
                    {
                        Symbols.ArchRv64.Value = true;
                        Symbols.ArchRvIsaM.Value = true;
                        Symbols.ArchRvIsaA.Value = true;
                        Symbols.ArchRvIsaC.Value = true;
                        Symbols.ArchHaveFpu.Value = true;
                        Symbols.ArchHaveDpfpu.Value = true;
                        Symbols.ArchHaveMpu.Value = true;
                        Symbols.ArchMmuTypeSv39.Value = true;
                        Symbols.ArchHaveAddrenv.Value = true;
                        Symbols.ArchNeedAddrenvMapping.Value = true;
                        Symbols.ArchHaveSMode.Value = true;
                        Symbols.ArchHaveElfExecutable.Value = true;
                        Symbols.ArchHavePerfEvents.Value = true;
                    }
                });
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Opensbi.OpensbiMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Nuttsbi.NuttsbiMenu>();

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Fe310))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Fe310.Fe310Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.K210))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.K210.K210Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Litex))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Litex.LitexMenu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Bl602))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Bl602.Bl602Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c3Legacy))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c3Legacy.Esp32c3LegacyMenu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c3))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c3.Esp32c3Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32c6))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c6.Esp32c6Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32h2))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32h2.Esp32h2Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Esp32p4))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32p4.Esp32p4Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.C906))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.C906.C906Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Mpfs))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Mpfs.MpfsMenu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Rv32m1))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Rv32m1.Rv32m1Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.QemuRv))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.QemuRv.QemuRvMenu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Hpm6000))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Hpm6000.Hpm6000Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Hpm6750))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Hpm6750.Hpm6750Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Jh7110))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Jh7110.Jh7110Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Bl808))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Bl808.Bl808Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.K230))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.K230.K230Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Sg2000))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Sg2000.Sg2000Menu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Eic7700x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Eic7700x.Eic7700xMenu>();
            }

            if (SelectedRiscVChipSelection.Is(RiscVChipSelection.Rp23xxRv))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Rp23xxRv.Rp23xxRvMenu>();
            }
        }
    }
}
