using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm;

internal sealed class ArmMenu : Menu
{
    public enum ArmToolchainSelection { Iar, Buildroot, BuildrootOabi, GnuEabi, GnuOabi, Clang, Armclang, Ghs }
    public enum ArmMcuSelection { A1x, Am335x, Am67, FvpArmv8rAarch32, C5471, Csk6, Dm320, Efm32, Eoss3, Gd32f4, Imx1, Imx6, Imx9CortexM, Imxrt, Kinetis, Kl, Lc823450, Lm, Lpc17xx40xx, Lpc214x, Lpc2378, Lpc31xx, Lpc43xx, Lpc54xx, Max326xx, Moxart, Nrf52, Nrf53, Nrf91, Nuc1xx, McxNxxx, Ra4, Rp2040, Rp23xx, S32k1xx, S32k3xx, Sama5, Samd2x, Saml2x, Samd5x, Same5x, Sam34, Samv7, Simplelink, Stm32f1, Stm32f2, Stm32f3, Stm32f4, Stm32g4, Stm32l1, Stm32f0, Stm32l0, Stm32g0, Stm32c0, Stm32f7, Stm32l4, Stm32h5, Stm32n6, Stm32l5, Stm32u5, Stm32wb, Stm32wl5, Str71x, Tms570, Tiva, Xmc4, Mx8mp, Cxd56xx, Phy62xx, Tlsr82, Mps, QemuArm, GoldfishArm, At32, Cxd32xx, Ht32f491x3, ArmCustom }
    public enum ChooseArmUnwinder { FramePointer, StackPointer, Arm }
    public Choice<ArmToolchainSelection> SelectedArmToolchainSelection { get; private set; } = null!;
    public Choice<ArmMcuSelection> SelectedArmMcuSelection { get; private set; } = null!;
    public Config<bool> ArchChipStm32 { get; private set; } = null!;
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
    public Config<bool> ArmHavePsci { get; private set; } = null!;
    public Config<bool> ArmHaveWfeSev { get; private set; } = null!;
    public Config<bool> ArmHaveDpfpu32 { get; private set; } = null!;
    public Config<bool> ArmHaveNeon { get; private set; } = null!;
    public Config<bool> ArmHaveDsp { get; private set; } = null!;
    public Config<bool> ArmHaveMve { get; private set; } = null!;
    public Config<bool> ArmHavePacbti { get; private set; } = null!;
    public Config<bool> ArmPsci { get; private set; } = null!;
    public Config<bool> ArmFpuAbiSoft { get; private set; } = null!;
    public Config<bool> ArmBusyWait { get; private set; } = null!;
    public Config<Hex> ArmBusyWaitFlagAddr { get; private set; } = null!;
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
    public Config<bool> ArmSemihostingPoweroff { get; private set; } = null!;
    public Config<bool> ArmSemihostingSyslog { get; private set; } = null!;
    public Config<bool> ArmSemihostingHostfs { get; private set; } = null!;
    public Config<bool> ArmSemihostingHostfsCacheCoherence { get; private set; } = null!;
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

            SelectedArmMcuSelection = this.Choice<ArmMcuSelection>(choice =>
            {
                choice.Prompt("ARM MCU selection");
                choice.Default(ArmMcuSelection.Stm32f1);

                if (Symbols.BootRunfromsdram.Value)
                {
                    choice.Option(ArmMcuSelection.A1x, "ARCH_CHIP_A1X", "Allwinner A1X")
                        .Help("Allwinner A1X family: A10, A10S (A12), A13 (ARM Cortex-A8)");
                    if (choice.Is(ArmMcuSelection.A1x))
                    {
                        Symbols.ArchCortexa8.Value = true;
                        Symbols.ArmHaveNeon.Value = true;
                        Symbols.ArchHaveIrqprio.Value = true;
                        Symbols.ArchHaveLowvectors.Value = true;
                        Symbols.ArchHaveFetchadd.Value = true;
                        Symbols.ArchHaveSdram.Value = true;
                        Symbols.ArchHaveAddrenv.Value = true;
                        Symbols.ArchNeedAddrenvMapping.Value = true;
                    }
                }

                if (Symbols.BootRunfromsdram.Value)
                {
                    choice.Option(ArmMcuSelection.Am335x, "ARCH_CHIP_AM335X", "TI AM335X")
                        .Help("TI AM335X family: AM3356, AM3357, AM3358, AM3359 (ARM Cortex-A8)");
                    if (choice.Is(ArmMcuSelection.Am335x))
                    {
                        Symbols.ArchCortexa8.Value = true;
                        Symbols.ArmHaveNeon.Value = true;
                        Symbols.ArchHaveIrqprio.Value = true;
                        Symbols.ArchHaveLowvectors.Value = true;
                        Symbols.ArchHaveFetchadd.Value = true;
                        Symbols.ArchHaveSdram.Value = true;
                        Symbols.ArchHaveAddrenv.Value = true;
                        Symbols.ArchNeedAddrenvMapping.Value = true;
                    }
                }

                choice.Option(ArmMcuSelection.Am67, "ARCH_CHIP_AM67", "AM67")
                    .Help("TI AM67 family");
                if (choice.Is(ArmMcuSelection.Am67))
                {
                    Symbols.ArchCortexr5.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                }

                choice.Option(ArmMcuSelection.FvpArmv8rAarch32, "ARCH_CHIP_FVP_ARMV8R_AARCH32", "ARM FVP virt platform (ARMv8r AARCH32)")
                    .Help("ARM FVP virt platform (ARMv8r)");
                if (choice.Is(ArmMcuSelection.FvpArmv8rAarch32))
                {
                    Symbols.ArchCortexr52.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchHaveHipriInterrupt.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(ArmMcuSelection.C5471, "ARCH_CHIP_C5471", "TMS320 C5471")
                    .Help("TI TMS320 C5471, A180, or DA180 (ARM7TDMI)");
                if (choice.Is(ArmMcuSelection.C5471))
                {
                    Symbols.ArchArm7tdmi.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                    Symbols.OtherUartSerialdriver.Value = true;
                }

                choice.Option(ArmMcuSelection.Csk6, "ARCH_CHIP_CSK6", "LISTEANAI CSK6 6001A/6011B/6012")
                    .Help("LISTEANAI CSK6 architectures (ARM Cortex-M33).");
                if (choice.Is(ArmMcuSelection.Csk6))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                    Symbols.ArchCortexm33.Value = true;
                }

                choice.Option(ArmMcuSelection.Dm320, "ARCH_CHIP_DM320", "TMS320 DM320")
                    .Help("TI DMS320 DM320 (ARM926EJS)");
                if (choice.Is(ArmMcuSelection.Dm320))
                {
                    Symbols.ArchArm926ejs.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                choice.Option(ArmMcuSelection.Efm32, "ARCH_CHIP_EFM32", "Energy Micro EFM32")
                    .Help("Energy Micro EFM32 microcontrollers (ARM Cortex-M).");
                if (choice.Is(ArmMcuSelection.Efm32))
                {
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                }

                choice.Option(ArmMcuSelection.Eoss3, "ARCH_CHIP_EOSS3", "QuickLogic EOS S3")
                    .Help("QuickLogic EOS S3 (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.Eoss3))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(ArmMcuSelection.Gd32f4, "ARCH_CHIP_GD32F4", "GD32MCU GD32 F4")
                    .Help("GD32MCU GD32 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Gd32f4))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Imx1, "ARCH_CHIP_IMX1", "NXP/Freescale iMX.1")
                    .Help("Freescale iMX.1 architectures (ARM920T)");
                if (choice.Is(ArmMcuSelection.Imx1))
                {
                    Symbols.ArchArm920t.Value = true;
                    Symbols.ArchHaveHeap2.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                if (Symbols.BootRunfromsdram.Value)
                {
                    choice.Option(ArmMcuSelection.Imx6, "ARCH_CHIP_IMX6", "NXP/Freescale iMX.6")
                        .Help("Freescale iMX.6 architectures (Cortex-A9)");
                    if (choice.Is(ArmMcuSelection.Imx6))
                    {
                        Symbols.ArchCortexa9.Value = true;
                        Symbols.ArmThumb.Value = true;
                        Symbols.Armv7aHaveL2ccPl310.Value = true;
                        Symbols.ArmHaveNeon.Value = true;
                        Symbols.ArchHaveTrustzone.Value = true;
                        Symbols.ArchHaveLowvectors.Value = true;
                        Symbols.ArchHaveFetchadd.Value = true;
                        Symbols.ArchHaveSdram.Value = true;
                        Symbols.ArchHaveAddrenv.Value = true;
                        Symbols.ArchNeedAddrenvMapping.Value = true;
                    }
                }

                choice.Option(ArmMcuSelection.Imx9CortexM, "ARCH_CHIP_IMX9_CORTEX_M", "NXP iMX.9 Cortex-M7")
                    .Help("iMX.9 architectures (Cortex-M7)");
                if (choice.Is(ArmMcuSelection.Imx9CortexM))
                {
                    Symbols.ArchCortexm7.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveSpiCsControl.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Imxrt, "ARCH_CHIP_IMXRT", "NXP/Freescale iMX.RT")
                    .Help("NXP i.MX RT (ARM Cortex-M7) architectures");
                if (choice.Is(ArmMcuSelection.Imxrt))
                {
                    Symbols.ArchCortexm7.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveSpiCsControl.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Kinetis, "ARCH_CHIP_KINETIS", "NXP/Freescale Kinetis")
                    .Help("Freescale Kinetis Architectures (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.Kinetis))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(ArmMcuSelection.Kl, "ARCH_CHIP_KL", "NXP/Freescale Kinetis L")
                    .Help("Freescale Kinetis L Architectures (ARM Cortex-M0+)");
                if (choice.Is(ArmMcuSelection.Kl))
                {
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Lc823450, "ARCH_CHIP_LC823450", "ON Semiconductor LC823450")
                    .Help("ON Semiconductor LC823450 architectures (ARM dual Cortex-M3)");
                if (choice.Is(ArmMcuSelection.Lc823450))
                {
                    Symbols.ArchCortexm3.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveCustomTestset.Value = true;
                }

                choice.Option(ArmMcuSelection.Lm, "ARCH_CHIP_LM", "TI/Luminary Stellaris")
                    .Help("TI/Luminary Stellaris LMS3 and LM4F architectures (ARM Cortex-M3/4)");
                if (choice.Is(ArmMcuSelection.Lm))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc17xx40xx, "ARCH_CHIP_LPC17XX_40XX", "NXP LPC17xx/LPC40xx")
                    .Help("NXP LPC17xx & LPC40xx architectures (ARM Cortex-M3/4)");
                if (choice.Is(ArmMcuSelection.Lpc17xx40xx))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc214x, "ARCH_CHIP_LPC214X", "NXP LPC214x")
                    .Help("NXP LPC2145x architectures (ARM7TDMI)");
                if (choice.Is(ArmMcuSelection.Lpc214x))
                {
                    Symbols.ArchArm7tdmi.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc2378, "ARCH_CHIP_LPC2378", "NXP LPC2378")
                    .Help("NXP LPC2145x architectures (ARM7TDMI)");
                if (choice.Is(ArmMcuSelection.Lpc2378))
                {
                    Symbols.ArchArm7tdmi.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc31xx, "ARCH_CHIP_LPC31XX", "NXP LPC31XX")
                    .Help("NPX LPC31XX architectures (ARM926EJS).");
                if (choice.Is(ArmMcuSelection.Lpc31xx))
                {
                    Symbols.ArchArm926ejs.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc43xx, "ARCH_CHIP_LPC43XX", "NXP LPC43XX")
                    .Help("NPX LPC43XX architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Lpc43xx))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                }

                choice.Option(ArmMcuSelection.Lpc54xx, "ARCH_CHIP_LPC54XX", "NXP LPC54XX")
                    .Help("NPX LPC54XX architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Lpc54xx))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                }

                choice.Option(ArmMcuSelection.Max326xx, "ARCH_CHIP_MAX326XX", "Maxim Integrated MAX326XX")
                    .Help("Maxim Integrated MAX326XX microcontrollers (ARM Cortex-M4F).");
                if (choice.Is(ArmMcuSelection.Max326xx))
                {
                    Symbols.ArchHaveFetchadd.Value = true;
                }

                choice.Option(ArmMcuSelection.Moxart, "ARCH_CHIP_MOXART", "MoxART")
                    .Help("MoxART family");
                if (choice.Is(ArmMcuSelection.Moxart))
                {
                    Symbols.ArchArm7tdmi.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(ArmMcuSelection.Nrf52, "ARCH_CHIP_NRF52", "Nordic nRF52")
                    .Help("Nordic nRF52 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Nrf52))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.ArchDmaNoFlashTransfer.Value = true;
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(ArmMcuSelection.Nrf53, "ARCH_CHIP_NRF53", "Nordic nRF53")
                        .Help("Nordic nRF53 architectures (ARM dual Cortex-M33).");
                    if (choice.Is(ArmMcuSelection.Nrf53))
                    {
                        Symbols.ArchCortexm33.Value = true;
                        Symbols.ArchDmaNoFlashTransfer.Value = true;
                    }
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(ArmMcuSelection.Nrf91, "ARCH_CHIP_NRF91", "Nordic nRF91")
                        .Help("Nordic nRF91 architectures (ARM Cortex-M33 with integrated\nLTE-M/NB-IoT modem and GNSS).");
                    if (choice.Is(ArmMcuSelection.Nrf91))
                    {
                        Symbols.ArchCortexm33.Value = true;
                        Symbols.ArchHaveTrustzone.Value = true;
                        Symbols.ArchHaveTickless.Value = true;
                        Symbols.ArchDmaNoFlashTransfer.Value = true;
                        Symbols.ArchHaveFpu.Value = true;
                    }
                }

                choice.Option(ArmMcuSelection.Nuc1xx, "ARCH_CHIP_NUC1XX", "Nuvoton NUC100/120")
                    .Help("Nuvoton NUC100/120 architectures (ARM Cortex-M0).");
                if (choice.Is(ArmMcuSelection.Nuc1xx))
                {
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.McxNxxx, "ARCH_CHIP_MCX_NXXX", "NXP MCX NXXx Cortex-M33")
                    .Help("NXXx architectures (Cortex-M33)");
                if (choice.Is(ArmMcuSelection.McxNxxx))
                {
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDfpu.Raw = "y";
                }

                choice.Option(ArmMcuSelection.Ra4, "ARCH_CHIP_RA4", "Renesas RA4")
                    .Help("Renesas RA4 Architecture (ARM Cortex-M4F/M33).");

                choice.Option(ArmMcuSelection.Rp2040, "ARCH_CHIP_RP2040", "Raspberry Pi RP2040")
                    .Help("Raspberry Pi RP2040 architectures (ARM dual Cortex-M0+).");
                if (choice.Is(ArmMcuSelection.Rp2040))
                {
                    Symbols.ArchCortexm0.Value = true;
                    Symbols.ArchHaveRamvectors.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArmHaveWfeSev.Value = true;
                    Symbols.ArchBoardCommon.Value = true;
                    Symbols.ArchHaveCustomTestset.Value = true;
                }

                choice.Option(ArmMcuSelection.Rp23xx, "ARCH_CHIP_RP23XX", "Raspberry Pi RP23XX")
                    .Help("Raspberry Pi RP23XX architectures (ARM dual Cortex-M33 or RISC-V).");
                if (choice.Is(ArmMcuSelection.Rp23xx))
                {
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.ArchHaveRamvectors.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArmHaveWfeSev.Value = true;
                    Symbols.ArmHaveDsp.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveCustomTestset.Value = true;
                    Symbols.ArchBoardCommon.Value = true;
                }

                choice.Option(ArmMcuSelection.S32k1xx, "ARCH_CHIP_S32K1XX", "NXP S32K1XX")
                    .Help("NPX S32K1XX architectures (ARM Cortex-M0+ and Cortex-M4F).");
                if (choice.Is(ArmMcuSelection.S32k1xx))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(ArmMcuSelection.S32k3xx, "ARCH_CHIP_S32K3XX", "NXP S32K3XX")
                    .Help("NPX S32K3XX architectures (ARM Cortex-M7).");
                if (choice.Is(ArmMcuSelection.S32k3xx))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(ArmMcuSelection.Sama5, "ARCH_CHIP_SAMA5", "Atmel SAMA5")
                    .Help("Atmel SAMA5 (ARM Cortex-A5)");
                if (choice.Is(ArmMcuSelection.Sama5))
                {
                    Symbols.ArchCortexa5.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                }

                choice.Option(ArmMcuSelection.Samd2x, "ARCH_CHIP_SAMD2X", "Microchip/Atmel SAMD2x")
                    .Help("Microchip (formerly Atmel) SAMD2X (ARM Cortex-M0+)");
                if (choice.Is(ArmMcuSelection.Samd2x))
                {
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Saml2x, "ARCH_CHIP_SAML2X", "Microchip/Atmel SAML2x")
                    .Help("Microchip (formerly Atmel) SAML2X (ARM Cortex-M0+)");
                if (choice.Is(ArmMcuSelection.Saml2x))
                {
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Samd5x, "ARCH_CHIP_SAMD5X", "Microchip SAMD5x")
                    .Help("Microchip SAMD5X (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.Samd5x))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                }

                choice.Option(ArmMcuSelection.Same5x, "ARCH_CHIP_SAME5X", "Microchip SAME5x")
                    .Help("Microchip SAME5x (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.Same5x))
                {
                    Symbols.ArchCortexm4.Value = true;
                }

                choice.Option(ArmMcuSelection.Sam34, "ARCH_CHIP_SAM34", "Atmel SAM3/SAM4")
                    .Help("Atmel SAM3 (ARM Cortex-M3) and SAM4 (ARM Cortex-M4) architectures");
                if (choice.Is(ArmMcuSelection.Sam34))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Samv7, "ARCH_CHIP_SAMV7", "Atmel SAMV7")
                    .Help("Atmel SAMV7 (ARM Cortex-M7) architectures");
                if (choice.Is(ArmMcuSelection.Samv7))
                {
                    Symbols.ArchCortexm7.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveSpiCsControl.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                if (Symbols.Experimental.Value)
                {
                    choice.Option(ArmMcuSelection.Simplelink, "ARCH_CHIP_SIMPLELINK", "TI SimpleLink")
                        .Help("TI SimpleLink CCxxx architectures (ARM Cortex-M3 or M4)");
                    if (choice.Is(ArmMcuSelection.Simplelink))
                    {
                        Symbols.ArchHaveMpu.Value = true;
                        Symbols.ArmHaveMpuUnified.Value = true;
                        Symbols.ArchHaveFetchadd.Value = true;
                    }
                }

                choice.Option(ArmMcuSelection.Stm32f1, "ARCH_CHIP_STM32F1", "STMicro STM32 F1")
                    .Help("STMicro STM32F1 architectures (ARM Cortex-M3).");
                if (choice.Is(ArmMcuSelection.Stm32f1))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32f2, "ARCH_CHIP_STM32F2", "STMicro STM32 F2")
                    .Help("STMicro STM32F2 architectures (ARM Cortex-M3).");
                if (choice.Is(ArmMcuSelection.Stm32f2))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32f3, "ARCH_CHIP_STM32F3", "STMicro STM32 F3")
                    .Help("STMicro STM32F3 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Stm32f3))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32f4, "ARCH_CHIP_STM32F4", "STMicro STM32 F4")
                    .Help("STMicro STM32F4 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Stm32f4))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32g4, "ARCH_CHIP_STM32G4", "STMicro STM32 G4")
                    .Help("STMicro STM32G4 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Stm32g4))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32l1, "ARCH_CHIP_STM32L1", "STMicro STM32 L1")
                    .Help("STMicro STM32L1 architectures (ARM Cortex-M3).");
                if (choice.Is(ArmMcuSelection.Stm32l1))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveAdjtime.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32f0, "ARCH_CHIP_STM32F0", "STMicro STM32 F0")
                    .Help("STMicro STM32F0 architectures (ARM Cortex-M0).");
                if (choice.Is(ArmMcuSelection.Stm32f0))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32l0, "ARCH_CHIP_STM32L0", "STMicro STM32 L0")
                    .Help("STMicro STM32L0 architectures (ARM Cortex-M0+).");
                if (choice.Is(ArmMcuSelection.Stm32l0))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32g0, "ARCH_CHIP_STM32G0", "STMicro STM32 G0")
                    .Help("STMicro STM32G0 architectures (ARM Cortex-M0+).");
                if (choice.Is(ArmMcuSelection.Stm32g0))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm0.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32c0, "ARCH_CHIP_STM32C0", "STMicro STM32 C0")
                    .Help("STMicro STM32C0 architectures (ARM Cortex-M0+).");
                if (choice.Is(ArmMcuSelection.Stm32c0))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32f7, "ARCH_CHIP_STM32F7", "STMicro STM32 F7")
                    .Help("STMicro STM32 architectures (ARM Cortex-M7).");
                if (choice.Is(ArmMcuSelection.Stm32f7))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm7.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32l4, "ARCH_CHIP_STM32L4", "STMicro STM32 L4")
                    .Help("STMicro STM32 architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Stm32l4))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32h5, "ARCH_CHIP_STM32H5", "STMicro STM32 H5")
                    .Help("STMicro STM32 H5 architectures (ARM Cortex-M33).");
                if (choice.Is(ArmMcuSelection.Stm32h5))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveDsp.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTrustzone.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32n6, "ARCH_CHIP_STM32N6", "STMicro STM32 N6")
                    .Help("STMicro STM32N6 architectures (ARM Cortex-M55).");
                if (choice.Is(ArmMcuSelection.Stm32n6))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm55.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveDsp.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveTrustzone.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32l5, "ARCH_CHIP_STM32L5", "STMicro STM32 L5")
                    .Help("STMicro STM32 L5 architectures (ARM Cortex-M33).");
                if (choice.Is(ArmMcuSelection.Stm32l5))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveDsp.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTrustzone.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32u5, "ARCH_CHIP_STM32U5", "STMicro STM32 U5")
                    .Help("STMicro STM32 U5 architectures (ARM Cortex-M33).");
                if (choice.Is(ArmMcuSelection.Stm32u5))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveDsp.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveHeap2.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveTrustzone.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32wb, "ARCH_CHIP_STM32WB", "STMicro STM32 WB")
                    .Help("STMicro STM32WB architectures (ARM Cortex-M4).");
                if (choice.Is(ArmMcuSelection.Stm32wb))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Stm32wl5, "ARCH_CHIP_STM32WL5", "STMicro STM32 WL5")
                    .Help("STMicro STM32WL5 architectures (dual CPU ARM Cortex-M4 Cortex-M0).");
                if (choice.Is(ArmMcuSelection.Stm32wl5))
                {
                    Symbols.ArchChipStm32.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Str71x, "ARCH_CHIP_STR71X", "STMicro STR71x")
                    .Help("STMicro STR71x architectures (ARM7TDMI).");
                if (choice.Is(ArmMcuSelection.Str71x))
                {
                    Symbols.ArchArm7tdmi.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                }

                choice.Option(ArmMcuSelection.Tms570, "ARCH_CHIP_TMS570", "TI TMS570")
                    .Help("TI TMS570 family");
                if (choice.Is(ArmMcuSelection.Tms570))
                {
                    Symbols.EndianBig.Value = true;
                    Symbols.ArchHaveLowvectors.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.Armv7rMeminit.Value = true;
                    Symbols.Armv7rHaveDecodefiq.Value = true;
                }

                choice.Option(ArmMcuSelection.Tiva, "ARCH_CHIP_TIVA", "TI Tiva")
                    .Help("TI Tiva TM4C architectures (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.Tiva))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                }

                choice.Option(ArmMcuSelection.Xmc4, "ARCH_CHIP_XMC4", "Infineon XMC4xxx")
                    .Help("Infineon XMC4xxx(ARM Cortex-M4) architectures");
                if (choice.Is(ArmMcuSelection.Xmc4))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                }

                choice.Option(ArmMcuSelection.Mx8mp, "ARCH_CHIP_MX8MP", "NXP i.MX8MP")
                    .Help("NXP i.MX8MP (ARM Cortex-M7) architectures");
                if (choice.Is(ArmMcuSelection.Mx8mp))
                {
                    Symbols.ArchCortexm7.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveIcache.Value = true;
                    Symbols.Armv7mHaveDcache.Value = true;
                    Symbols.Armv7mHaveItcm.Value = true;
                    Symbols.Armv7mHaveDtcm.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Cxd56xx, "ARCH_CHIP_CXD56XX", "Sony CXD56xx")
                    .Help("Sony CXD56XX (ARM Cortex-M4) architectures");
                if (choice.Is(ArmMcuSelection.Cxd56xx))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveTextHeap.Value = true;
                    if (Symbols.Mmcsd.Value)
                    {
                        Symbols.ArchHaveSdio.Value = true;
                    }
                    Symbols.ArchHaveMathH.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveCustomTestset.Value = true;
                    if (Symbols.Smp.Value)
                    {
                        Symbols.LibcArchAtomic.Value = true;
                    }
                }

                choice.Option(ArmMcuSelection.Phy62xx, "ARCH_CHIP_PHY62XX", "Phyplus PHY62XX BLE")
                    .Help("Phyplus PHY62XX architectures (ARM Cortex-M0).");
                if (choice.Is(ArmMcuSelection.Phy62xx))
                {
                    Symbols.ArchCortexm0.Value = true;
                }

                choice.Option(ArmMcuSelection.Tlsr82, "ARCH_CHIP_TLSR82", "Telink TLSR82XX")
                    .Help("Telink tlsr82xx architectures (Customed armv6m)");
                if (choice.Is(ArmMcuSelection.Tlsr82))
                {
                    Symbols.ArchArmv6m.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                }

                choice.Option(ArmMcuSelection.Mps, "ARCH_CHIP_MPS", "MPS ARM Series")
                    .Help("MPS platform (MPS2 MPS3)");

                choice.Option(ArmMcuSelection.QemuArm, "ARCH_CHIP_QEMU_ARM", "QEMU virt platform (ARMv7a)")
                    .Help("QEMU virt platform (ARMv7a)");
                if (choice.Is(ArmMcuSelection.QemuArm))
                {
                    Symbols.ArchHavePoweroff.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchIdleCustom.Value = true;
                }

                choice.Option(ArmMcuSelection.GoldfishArm, "ARCH_CHIP_GOLDFISH_ARM", "GOLDFISH virt platform (ARMv7a)")
                    .Help("GOLDFISH virt platform (ARMv7a)");
                if (choice.Is(ArmMcuSelection.GoldfishArm))
                {
                    Symbols.ArchHavePoweroff.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArmHavePsci.Value = true;
                    Symbols.ArmHaveNeon.Value = true;
                }

                choice.Option(ArmMcuSelection.At32, "ARCH_CHIP_AT32", "Artery AT32 F4")
                    .Help("Artery AT32 architectures (ARM Cortex-M4)");
                if (choice.Is(ArmMcuSelection.At32))
                {
                    Symbols.ArchHaveMpu.Value = true;
                    Symbols.ArchHaveFetchadd.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveHeapcheck.Value = true;
                    Symbols.ArchHaveProgmem.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveTimekeeping.Value = true;
                    Symbols.ArmHaveMpuUnified.Value = true;
                    Symbols.Armv7mHaveStackcheck.Value = true;
                }

                choice.Option(ArmMcuSelection.Cxd32xx, "ARCH_CHIP_CXD32XX", "Sony CXD32xx")
                    .Help("Sony CXD32XX (ARM Cortex-M4) architectures");
                if (choice.Is(ArmMcuSelection.Cxd32xx))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.LibcArchAtomic.Value = true;
                }

                choice.Option(ArmMcuSelection.Ht32f491x3, "ARCH_CHIP_HT32F491X3", "Holtek HT32F491x3")
                    .Help("Holtek HT32F491x3 (ARM Cortex-M4) architectures");
                if (choice.Is(ArmMcuSelection.Ht32f491x3))
                {
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.LibcArchAtomic.Value = true;
                }

                choice.Option(ArmMcuSelection.ArmCustom, "ARCH_CHIP_ARM_CUSTOM", "Custom ARM chip")
                    .Help("Select this option if there is no directory for the chip under arch/arm/src/.");
                if (choice.Is(ArmMcuSelection.ArmCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchChipStm32 = this.Config<bool>("ARCH_CHIP_STM32")
                .Default(false)
                .Help("Common STM32 architecture selector.  This is selected by the concrete\nSTM32 family options and gates shared STM32 configuration options.");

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
                Symbols.Oneshot.Value = true;
                Symbols.OneshotCount.Value = true;
                Symbols.AlarmArch.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("arm", when: () => ArchArm7tdmi.Value || ArchArm920t.Value || ArchArm926ejs.Value || ArchArm1136j.Value || ArchArm1156t2.Value || ArchArm1176jz.Value)
                .Default("armv6-m", when: () => ArchArmv6m.Value)
                .Default("armv7-a", when: () => ArchArmv7a.Value)
                .Default("armv7-m", when: () => ArchArmv7m.Value)
                .Default("armv7-r", when: () => ArchArmv7r.Value)
                .Default("armv8-m", when: () => ArchArmv8m.Value)
                .Default("armv8-r", when: () => ArchArmv8r.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("a1x", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.A1x))
                .Default("am335x", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Am335x))
                .Default("am67", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Am67))
                .Default("fvp-v8r-aarch32", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.FvpArmv8rAarch32))
                .Default("c5471", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.C5471))
                .Default("dm320", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Dm320))
                .Default("efm32", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Efm32))
                .Default("eoss3", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Eoss3))
                .Default("gd32f4", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Gd32f4))
                .Default("imx1", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Imx1))
                .Default("imx6", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Imx6))
                .Default("imx9", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Imx9CortexM))
                .Default("imxrt", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Imxrt))
                .Default("kinetis", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Kinetis))
                .Default("kl", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Kl))
                .Default("lc823450", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lc823450))
                .Default("tiva", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lm) || SelectedArmMcuSelection.Is(ArmMcuSelection.Tiva) || SelectedArmMcuSelection.Is(ArmMcuSelection.Simplelink))
                .Default("lpc17xx_40xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc17xx40xx))
                .Default("lpc214x", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc214x))
                .Default("lpc2378", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc2378))
                .Default("lpc31xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc31xx))
                .Default("lpc43xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc43xx))
                .Default("lpc54xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc54xx))
                .Default("max326xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Max326xx))
                .Default("moxart", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Moxart))
                .Default("nrf52", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf52))
                .Default("nrf53", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf53))
                .Default("nrf91", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf91))
                .Default("nuc1xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Nuc1xx))
                .Default("ra4", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Ra4))
                .Default("rp2040", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Rp2040))
                .Default("rp23xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Rp23xx))
                .Default("s32k1xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.S32k1xx))
                .Default("s32k3xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.S32k3xx))
                .Default("sama5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Sama5))
                .Default("samd2l2", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Samd2x) || SelectedArmMcuSelection.Is(ArmMcuSelection.Saml2x))
                .Default("samd5e5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Samd5x) || SelectedArmMcuSelection.Is(ArmMcuSelection.Same5x))
                .Default("sam34", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Sam34))
                .Default("samv7", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Samv7))
                .Default("stm32", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f1) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f2) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f3) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f4) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32g4) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l1))
                .Default("stm32f0l0g0", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32g0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32c0))
                .Default("stm32f7", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f7))
                .Default("stm32l4", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l4))
                .Default("stm32h5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32h5))
                .Default("stm32n6", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32n6))
                .Default("stm32l5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l5))
                .Default("stm32u5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32u5))
                .Default("stm32wb", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32wb))
                .Default("stm32wl5", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32wl5))
                .Default("str71x", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Str71x))
                .Default("tms570", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Tms570))
                .Default("xmc4", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Xmc4))
                .Default("mx8mp", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Mx8mp))
                .Default("cxd56xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Cxd56xx))
                .Default("phy62xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Phy62xx))
                .Default("tlsr82", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Tlsr82))
                .Default("qemu", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.QemuArm))
                .Default("mps", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Mps))
                .Default("goldfish", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.GoldfishArm))
                .Default("at32", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.At32))
                .Default("cxd32xx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Cxd32xx))
                .Default("ht32f491x3", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Ht32f491x3))
                .Default("csk6", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.Csk6))
                .Default("mcx-nxxx", when: () => SelectedArmMcuSelection.Is(ArmMcuSelection.McxNxxx));

            ArmThumb = this.Config<bool>("ARM_THUMB")
                .Prompt("Thumb Mode")
                .Default(false);

            ArmHavePsci = this.Config<bool>("ARM_HAVE_PSCI")
                .Prompt("ARM PSCI (Power State Coordination Interface) Support")
                .Default(false)
                .Help("This Power State Coordination Interface (PSCI) defines\na standard interface for power management. the PCSI need\nto implement handling firmware at EL2 or EL3. The option\nmaybe not applicable for arm core without PCSI firmware\ninterface implement");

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

            if (ArmHavePsci.Value)
            {
                ArmPsci = this.Config<bool>("ARM_PSCI")
                    .Prompt("Enabled PSCI")
                    .Default(false)
                    .Help("See ARM_HAVE_PSCI for details");
            }

            if (Symbols.ArchHaveFpu.Value)
            {
                ArmFpuAbiSoft = this.Config<bool>("ARM_FPU_ABI_SOFT")
                    .Prompt("Soft Float ABI")
                    .Default(false)
                    .Help("Pass float value via integer register (-mfloat-abi=softfp)");
            }

            if (Symbols.ArchHaveMulticpu.Value)
            {
                ArmBusyWait = this.Config<bool>("ARM_BUSY_WAIT")
                    .Prompt("Busy wait when boot")
                    .Default(false)
                    .Help("On a system with multiple CPU cores, when the system is powered on,\nmultiple cores may start running simultaneously. In this case, software\nis required to handle the startup logic for multi-core synchronization.\nOne approach is to use global variables.\nhowever, the global variable region may not have been initialized yet.\nIn such scenarios, we can use a busywait flag to\nimplement the synchronization strategy.");
            }

            if (ArmBusyWait.Value)
            {
                ArmBusyWaitFlagAddr = this.Config<Hex>("ARM_BUSY_WAIT_FLAG_ADDR")
                    .Prompt("Busy wait flag address")
                    .Help("The busywait address is typically a region that is initialized to 0\nduring the boot phase.");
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

            ArmSemihostingPoweroff = this.Config<bool>("ARM_SEMIHOSTING_POWEROFF")
                .Prompt("Semihosting POWEROFF support")
                .Default(false)
                .Help("Enable use of semihosting function to poweroff target.");

            ArmSemihostingSyslog = this.Config<bool>("ARM_SEMIHOSTING_SYSLOG")
                .Prompt("Semihosting SYSLOG support")
                .Help("Enable hooks to support semihosting syslog output.");
            if (Symbols.ArmSemihostingSyslog.Value)
            {
                Symbols.SyslogRegister.Value = true;
            }

            if (Symbols.FsHostfs.Value)
            {
                ArmSemihostingHostfs = this.Config<bool>("ARM_SEMIHOSTING_HOSTFS")
                    .Prompt("Semihosting HostFS")
                    .Help("Mount HostFS through semihosting.\n\nThis doesn't support some directory operations like readdir because\nof the limitations of semihosting mechanism.");
            }

            if (ArmSemihostingHostfs.Value)
            {
                if (Symbols.ArchDcache.Value)
                {
                    ArmSemihostingHostfsCacheCoherence = this.Config<bool>("ARM_SEMIHOSTING_HOSTFS_CACHE_COHERENCE")
                        .Prompt("Cache coherence in semihosting hostfs")
                        .Help("Flush & Invalidate cache before & after bkpt instruction.");
                }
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

            if (ArchArmv6m.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv6M.Armv6MMenu>();
            }

            if (ArchArmv7a.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7A.Armv7AMenu>();
            }

            if (ArchArmv7m.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7M.Armv7MMenu>();
            }

            if (ArchArmv7r.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv7R.Armv7RMenu>();
            }

            if (ArchArmv8m.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv8M.Armv8MMenu>();
            }

            if (ArchArmv8r.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Armv8R.Armv8RMenu>();
            }

            if (ArchArm7tdmi.Value || ArchArm920t.Value || ArchArm926ejs.Value || ArchArm1136j.Value || ArchArm1156t2.Value || ArchArm1176jz.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Arm.ArmMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.A1x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.A1x.A1xMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Am335x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Am335x.Am335xMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Am67))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Am67.Am67Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.FvpArmv8rAarch32))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.FvpV8rAarch32.FvpV8rAarch32Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.C5471))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.C5471.C5471Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Dm320))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Dm320.Dm320Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Efm32))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Efm32.Efm32Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Eoss3))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Eoss3.Eoss3Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Gd32f4))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Gd32f4.Gd32f4Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Imx1))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx1.Imx1Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Imx6))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx6.Imx6Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Imx9CortexM))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx9.Imx9Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Imxrt))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imxrt.ImxrtMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Kinetis))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Kinetis.KinetisMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Kl))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Kl.KlMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lc823450))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lc823450.Lc823450Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lm) || SelectedArmMcuSelection.Is(ArmMcuSelection.Tiva) || SelectedArmMcuSelection.Is(ArmMcuSelection.Simplelink))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tiva.TivaMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc17xx40xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc17xx40xx.Lpc17xx40xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc214x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc214x.Lpc214xMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc2378))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc2378.Lpc2378Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc31xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc31xx.Lpc31xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc43xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc43xx.Lpc43xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Lpc54xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc54xx.Lpc54xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.S32k1xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.S32k1xx.S32k1xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.S32k3xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.S32k3xx.S32k3xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Max326xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Max326xx.Max326xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Moxart))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Moxart.MoxartMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf52))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf52.Nrf52Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf53))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf53.Nrf53Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Nrf91))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf91.Nrf91Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Nuc1xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nuc1xx.Nuc1xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Ra4))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Ra4.Ra4Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Rp2040))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Rp2040.Rp2040Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Rp23xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Rp23xx.Rp23xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Sama5))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Sama5.Sama5Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Samd2x) || SelectedArmMcuSelection.Is(ArmMcuSelection.Saml2x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samd2l2.Samd2l2Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Samd5x) || SelectedArmMcuSelection.Is(ArmMcuSelection.Same5x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samd5e5.Samd5e5Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Sam34))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Sam34.Sam34Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Samv7))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samv7.Samv7Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f1) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f2) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f3) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f4) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32g4) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l1))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32.Stm32Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32g0) || SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32c0))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32f0l0g0.Stm32f0l0g0Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32f7))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32f7.Stm32f7Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l4))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32l4.Stm32l4Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32h5))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32h5.Stm32h5Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32n6))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32n6.Stm32n6Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32l5))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32l5.Stm32l5Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32u5))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32u5.Stm32u5Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32wb))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32wb.Stm32wbMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Stm32wl5))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32wl5.Stm32wl5Menu>();
            }

            if (ArchChipStm32.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Str71x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Str71x.Str71xMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Tms570))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tms570.Tms570Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Xmc4))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Xmc4.Xmc4Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Mx8mp))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Mx8mp.Mx8mpMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Phy62xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Phy62xx.Phy62xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Cxd56xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Cxd56xx.Cxd56xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Tlsr82))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tlsr82.Tlsr82Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.QemuArm))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Qemu.QemuMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Mps))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Mps.MpsMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.GoldfishArm))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Goldfish.GoldfishMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.At32))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.At32.At32Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Cxd32xx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Cxd32xx.Cxd32xxMenu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.Ht32f491x3))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Ht32f491x3.Ht32f491x3Menu>();
            }

            if (SelectedArmMcuSelection.Is(ArmMcuSelection.McxNxxx))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.McxNxxx.McxNxxxMenu>();
            }
        }
    }
}
