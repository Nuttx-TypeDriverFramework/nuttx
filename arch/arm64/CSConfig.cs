using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64;

internal sealed class Arm64Menu : Menu
{
    public enum Arm64ToolchainSelection { GnuEabi, Clang }
    public enum Arm64ChipSelection { Am62x, A64, Rk3399, Qemu, Goldfish, FvpArmv8r, Imx8, Imx9, ZynqMpsoc, Bcm2711, Sunxi, Arm64Custom }
    public enum AllwinnerSunxi64BitSoCSelection { A527 }
    public Choice<Arm64ToolchainSelection> SelectedArm64ToolchainSelection { get; private set; } = null!;
    public Choice<Arm64ChipSelection> SelectedArm64ChipSelection { get; private set; } = null!;
    public Choice<AllwinnerSunxi64BitSoCSelection> SelectedAllwinnerSunxi64BitSoCSelection { get; private set; } = null!;
    public Config<bool> ArchArmv8a { get; private set; } = null!;
    public Config<bool> ArchArmv8r { get; private set; } = null!;
    public Config<bool> ArchAsHasArmv85 { get; private set; } = null!;
    public Arm64ARMv85ArchitecturalFeaturesMenu ARMv85ArchitecturalFeatures { get; private set; } = null!;
    public Config<bool> ArchSingleSecurityState { get; private set; } = null!;
    public Config<bool> Arm64Tbi { get; private set; } = null!;
    public Config<bool> ArchHaveEl3 { get; private set; } = null!;
    public Config<bool> ArchHaveClusterPmu { get; private set; } = null!;
    public Config<bool> ArchClusterPmu { get; private set; } = null!;
    public Config<int> ArchArm64ExceptionLevel { get; private set; } = null!;
    public Config<bool> ArchSetVmpidrEl2 { get; private set; } = null!;
    public Config<bool> ArchEarlyPrint { get; private set; } = null!;
    public Config<bool> ArchCortexA53 { get; private set; } = null!;
    public Config<bool> ArchCortexA55 { get; private set; } = null!;
    public Config<bool> ArchCortexA57 { get; private set; } = null!;
    public Config<bool> ArchCortexA72 { get; private set; } = null!;
    public Config<bool> ArchCortexR82 { get; private set; } = null!;
    public Config<bool> ArchCpuUnknown { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<bool> Arm64HavePsci { get; private set; } = null!;
    public Config<bool> Arm64Psci { get; private set; } = null!;
    public Config<bool> Arm64HaveNeon { get; private set; } = null!;
    public Config<bool> Arm64Neon { get; private set; } = null!;
    public Config<bool> Arm64Decodefiq { get; private set; } = null!;
    public Config<int> Arm64GicVersion { get; private set; } = null!;
    public Config<bool> Arm64GicEoimode { get; private set; } = null!;
    public Config<bool> Arm64Gicv2m { get; private set; } = null!;
    public Config<int> Arm64Gicv2LegacyIrq0 { get; private set; } = null!;
    public Config<bool> Arm64Gicv3SpiEdge { get; private set; } = null!;
    public Config<bool> Arm64Gicv3SpiRoutingCpu0 { get; private set; } = null!;
    public Config<bool> Arm64SemihostingHostfs { get; private set; } = null!;
    public Config<bool> Arm64SemihostingHostfsCacheCoherence { get; private set; } = null!;
    public Config<bool> Arm64DcacheDisable { get; private set; } = null!;
    public Config<bool> Arm64IcacheDisable { get; private set; } = null!;
    public Config<int> Arm64VaBits { get; private set; } = null!;
    public Config<int> Arm64PaBits { get; private set; } = null!;

    internal Arm64Menu()
    {
        if (Symbols.ArchArm64.Value)
        {
            this.Comment("ARM64 Options");

            SelectedArm64ToolchainSelection = this.Choice<Arm64ToolchainSelection>(choice =>
            {
                choice.Prompt("ARM64 Toolchain Selection");
                choice.Default(Arm64ToolchainSelection.GnuEabi);

                choice.Option(Arm64ToolchainSelection.GnuEabi, "ARM64_TOOLCHAIN_GNU_EABI", "Generic GNU EABI toolchain")
                    .Help("This option should work for any modern GNU toolchain (GCC 4.5 or newer)");
                if (choice.Is(Arm64ToolchainSelection.GnuEabi))
                {
                    Symbols.ArchToolchainGcc.Value = true;
                }

                choice.Option(Arm64ToolchainSelection.Clang, "ARM64_TOOLCHAIN_CLANG", "LLVM Clang toolchain");
                if (choice.Is(Arm64ToolchainSelection.Clang))
                {
                    Symbols.ArchToolchainClang.Value = true;
                }
            });

            SelectedArm64ChipSelection = this.Choice<Arm64ChipSelection>(choice =>
            {
                choice.Prompt("ARM64 chip selection");
                choice.Default(Arm64ChipSelection.Qemu);

                choice.Option(Arm64ChipSelection.Am62x, "ARCH_CHIP_AM62X", "TI AM62x")
                    .Help("Texas Instruments AM62x family (AM6232, AM6252, AM6254).\nQuad Cortex-A53 @ up to 1.4 GHz.  Supported boards:\nPocketBeagle 2, BeaglePlay.");
                if (choice.Is(Arm64ChipSelection.Am62x))
                {
                    Symbols.ArchCortexA53.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchUseMmu.Value = true;
                    Symbols.Armv8aHaveGicv3.Raw = "y";
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchHaveLowputc.Raw = "y";
                }

                choice.Option(Arm64ChipSelection.A64, "ARCH_CHIP_A64", "Allwinner A64")
                    .Help("Allwinner A64 SoC");
                if (choice.Is(Arm64ChipSelection.A64))
                {
                    Symbols.ArchCortexA53.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Rk3399, "ARCH_CHIP_RK3399", "Rockchip RK3399")
                    .Help("Rockchip RK3399 SoC");
                if (choice.Is(Arm64ChipSelection.Rk3399))
                {
                    Symbols.ArchCortexA53.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Qemu, "ARCH_CHIP_QEMU", "QEMU virt platform (ARMv8a)")
                    .Help("QEMU virt platform (ARMv8a)");
                if (choice.Is(Arm64ChipSelection.Qemu))
                {
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHavePoweroff.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveTextHeap.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Goldfish, "ARCH_CHIP_GOLDFISH", "goldfish platform (ARMv8a)")
                    .Help("Android GoldFish platform for NuttX (ARMv8a),\nbased on ARM virt board");
                if (choice.Is(Arm64ChipSelection.Goldfish))
                {
                    Symbols.ArchCortexA53.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.Armv8aHaveGicv2.Raw = "y";
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchHavePoweroff.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.FvpArmv8r, "ARCH_CHIP_FVP_ARMV8R", "ARM FVP virt platform (ARMv8r)")
                    .Help("ARM FVP virt platform (ARMv8r)");
                if (choice.Is(Arm64ChipSelection.FvpArmv8r))
                {
                    Symbols.ArchCortexR82.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                }

                choice.Option(Arm64ChipSelection.Imx8, "ARCH_CHIP_IMX8", "NXP i.MX8 Platform (ARMv8a)")
                    .Help("NXP i.MX8 (ARMv8a) applications processors");
                if (choice.Is(Arm64ChipSelection.Imx8))
                {
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Imx9, "ARCH_CHIP_IMX9", "NXP i.MX9 Platform (ARMv8.2a)")
                    .Help("NXP i.MX9 (ARMv8.2a) applications processors");
                if (choice.Is(Arm64ChipSelection.Imx9))
                {
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveElfExecutable.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.ZynqMpsoc, "ARCH_CHIP_ZYNQ_MPSOC", "XilinX Zynq UltraScale+ MPSoC")
                    .Help("XilinX ZYNQ MPSOC");
                if (choice.Is(Arm64ChipSelection.ZynqMpsoc))
                {
                    Symbols.ArchCortexA53.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Bcm2711, "ARCH_CHIP_BCM2711", "Broadcom BCM2711")
                    .Help("Broadcom BCM2711 quad-core ARM Cortex A72");
                if (choice.Is(Arm64ChipSelection.Bcm2711))
                {
                    Symbols.ArchCortexA72.Value = true;
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchUseMmu.Value = true;
                    Symbols.Armv8aHaveGicv2.Raw = "y";
                    Symbols.ArchHaveSdio.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(Arm64ChipSelection.Sunxi, "ARCH_CHIP_SUNXI", "Allwinner sunxi 64-bit SoC Family")
                    .Help("Allwinner sunxi 64-bit SoC Family");
                if (choice.Is(Arm64ChipSelection.Sunxi))
                {
                    Symbols.ArchHaveAddrenv.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqtrigger.Value = true;
                    Symbols.ArchNeedAddrenvMapping.Value = true;
                    Symbols.Arm64HavePsci.Value = true;
                }

                choice.Option(Arm64ChipSelection.Arm64Custom, "ARCH_CHIP_ARM64_CUSTOM", "Custom ARM64 chip")
                    .Help("Select this option if there is no directory for the chip under arch/arm64/src/.");
                if (choice.Is(Arm64ChipSelection.Arm64Custom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Sunxi))
            {
                SelectedAllwinnerSunxi64BitSoCSelection = this.Choice<AllwinnerSunxi64BitSoCSelection>(choice =>
                {
                    choice.Prompt("Allwinner sunxi 64-bit SoC selection");
                    choice.Default(AllwinnerSunxi64BitSoCSelection.A527);

                    choice.Option(AllwinnerSunxi64BitSoCSelection.A527, "ARCH_CHIP_SUNXI_A527", "Allwinner A527")
                        .Help("Allwinner A527 SoC");
                    if (choice.Is(AllwinnerSunxi64BitSoCSelection.A527))
                    {
                        Symbols.ArchCortexA55.Value = true;
                        Symbols.ArchHaveMulticpu.Value = true;
                        Symbols.Armv8aHaveGicv3.Raw = "y";
                        Symbols.ArchHaveElfExecutable.Value = true;
                        Symbols.ArchHavePoweroff.Value = true;
                        Symbols.ArchHaveTextHeap.Value = true;
                        Symbols.Arm64HavePsci.Value = true;
                    }
                });
            }

            ArchArmv8a = this.Config<bool>("ARCH_ARMV8A")
                .Default(false);
            if (Symbols.ArchArmv8a.Value)
            {
                Symbols.ArchHaveEl3.Value = true;
            }

            ArchArmv8r = this.Config<bool>("ARCH_ARMV8R")
                .Default(false);
            if (Symbols.ArchArmv8r.Value)
            {
                Symbols.ArchSingleSecurityState.Value = true;
            }

            if (ArchArmv8a.Value)
            {
                ArchAsHasArmv85 = this.Config<bool>("ARCH_AS_HAS_ARMV8_5")
                    .Prompt("Support ARMv8.5 assembly")
                    .Help("Support ARMv8.5 assembly instruction set");
            }

            if (ArchAsHasArmv85.Value)
            {
                ARMv85ArchitecturalFeatures = this.Add(new Arm64ARMv85ArchitecturalFeaturesMenu());
            }

            ArchSingleSecurityState = this.Config<bool>("ARCH_SINGLE_SECURITY_STATE")
                .Prompt("ARM Single Security State Support")
                .Default(false)
                .Help("Some ARM aarch64 Cortex-family processors only supports single\nsecurity state(eg. Cortex-R82). For these Processors,\nGIC or other ARM architecture feature will with different\nconfigure");

            Arm64Tbi = this.Config<bool>("ARM64_TBI")
                .Prompt("Top Byte Ignore support")
                .Default(false);

            ArchHaveEl3 = this.Config<bool>("ARCH_HAVE_EL3")
                .Default(false)
                .Help("Some ARM aarch64 Cortex-family processors only supports\nEL0~El2(eg. Cortex-R82). For these Processors, the code\nrunning at EL3 is not necessary and system register for EL3\nis not accessible");

            ArchHaveClusterPmu = this.Config<bool>("ARCH_HAVE_CLUSTER_PMU")
                .Default(false)
                .Help("Some processors implement cluster PMUs, such as Cortex-R82");

            if (ArchHaveClusterPmu.Value)
            {
                ArchClusterPmu = this.Config<bool>("ARCH_CLUSTER_PMU")
                    .Prompt("Enable the cluster PMUs")
                    .Default(false)
                    .Help("If the processor supports cluster PMU, can configure cluster PMU");
            }

            ArchArm64ExceptionLevel = this.Config<int>("ARCH_ARM64_EXCEPTION_LEVEL")
                .Prompt("Exception level to operate")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("Default exception level is EL1 for the NuttX OS. However,\nif NuttX works as the primary bootloader, this may be set\nto EL3. Other levels are not supported at the moment.");

            ArchSetVmpidrEl2 = this.Config<bool>("ARCH_SET_VMPIDR_EL2")
                .Prompt("Set VMPIDR_EL2 at EL2 stage")
                .Help("VMPIDR_EL2 holds the value of the Virtualization Multiprocessor ID.\nFrom architecture manual of AArch64, the behave is:\n  -reading register MPIDR_EL1 in EL2, it's return real MPIDR_EL1\n  -reading register MPIDR_EL1 in EL1, it's return VMPIDR_EL2\nSo since NuttX for SMP is running at EL1 to read MPIDR_EL1 for\nidentify CPU id, it's need to set VMPIDR_EL2 to MPIDR_EL1 for\nevery CPU at boot EL2 stage.\nFor some platform, the bootloader or hypervisor will do that at\nthe EL2 stage, but not all.\nARM FVP and VDK should set it since these platform will boot\nwithout BootLoader.");

            ArchEarlyPrint = this.Config<bool>("ARCH_EARLY_PRINT")
                .Prompt("arch early print support")
                .Default(false)
                .Help("The aarch64 have EL0~El3 execute level and NS/S (security state),\nthe NuttX should be execute at EL1 in NS(ARmv8-A) or S(ARmv8-R)\nstate. but booting NuttX have different ELs and state while with\ndifferent platform, if NuttX running at wrong ELs or state it will\nnot normal anymore. So we need to print something in arm64_head.S\nto debug this situation.\nEnabling this option will need to implement arm64_earlyprintinit and\narm64_lowputc functions just you see in qemu_lowputc.S.\nby default, UART dev will be used. You can also logging the booting\nmessage through rewriting fake arm64_lowputc with other debug\nmethod (eg semihosting , ARM debug channel etc)\nif you not sure, keeping the option disable.");

            ArchCortexA53 = this.Config<bool>("ARCH_CORTEX_A53")
                .Default(false);
            if (Symbols.ArchCortexA53.Value)
            {
                Symbols.ArchArmv8a.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
            }

            ArchCortexA55 = this.Config<bool>("ARCH_CORTEX_A55")
                .Default(false);
            if (Symbols.ArchCortexA55.Value)
            {
                Symbols.ArchArmv8a.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
            }

            ArchCortexA57 = this.Config<bool>("ARCH_CORTEX_A57")
                .Default(false);
            if (Symbols.ArchCortexA57.Value)
            {
                Symbols.ArchArmv8a.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
            }

            ArchCortexA72 = this.Config<bool>("ARCH_CORTEX_A72")
                .Default(false);
            if (Symbols.ArchCortexA72.Value)
            {
                Symbols.ArchArmv8a.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
            }

            ArchCortexR82 = this.Config<bool>("ARCH_CORTEX_R82")
                .Default(false);
            if (Symbols.ArchCortexR82.Value)
            {
                Symbols.ArchArmv8r.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMpu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveClusterPmu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
                if (!ArchClusterPmu.Value)
                {
                    Symbols.ArchHavePerfEventsUserAccess.Value = true;
                }
            }

            ArchCpuUnknown = this.Config<bool>("ARCH_CPU_UNKNOWN")
                .Default(false);
            if (Symbols.ArchCpuUnknown.Value)
            {
                Symbols.ArchArmv8a.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.ArchHaveDebug.Value = true;
                Symbols.ArchDcache.Value = true;
                Symbols.ArchIcache.Value = true;
                Symbols.ArchHaveMmu.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveTestset.Value = true;
                Symbols.Arm64HaveNeon.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("armv8-a", when: () => ArchArmv8a.Value)
                .Default("armv8-r", when: () => ArchArmv8r.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("am62x", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Am62x))
                .Default("a64", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.A64))
                .Default("a527", when: () => SelectedAllwinnerSunxi64BitSoCSelection.Is(AllwinnerSunxi64BitSoCSelection.A527))
                .Default("rk3399", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Rk3399))
                .Default("zynq-mpsoc", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.ZynqMpsoc))
                .Default("qemu", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Qemu))
                .Default("goldfish", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Goldfish))
                .Default("fvp-v8r", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.FvpArmv8r))
                .Default("imx8", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Imx8))
                .Default("imx9", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Imx9))
                .Default("bcm2711", when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.Bcm2711));

            Arm64HavePsci = this.Config<bool>("ARM64_HAVE_PSCI")
                .Prompt("ARM PCSI (Power State Coordination Interface) Support")
                .Default(false)
                .Help("This Power State Coordination Interface (PSCI) defines\na standard interface for power management. the PCSI need\nto implement handling firmware at EL2 or EL3. The option\nmaybe not applicable for arm core without PCSI firmware\ninterface implement");

            if (Arm64HavePsci.Value)
            {
                Arm64Psci = this.Config<bool>("ARM64_PSCI")
                    .Prompt("Enabled PSCI")
                    .Default(true)
                    .Help("See ARM64_HAVE_PSCI for details");
            }

            Arm64HaveNeon = this.Config<bool>("ARM64_HAVE_NEON")
                .Default(false)
                .Help("Decide whether support NEON instruction");

            if (Arm64HaveNeon.Value)
            {
                Arm64Neon = this.Config<bool>("ARM64_NEON")
                    .Prompt("Advanced SIMD (NEON) Extension")
                    .Default(true);
            }

            Arm64Decodefiq = this.Config<bool>("ARM64_DECODEFIQ")
                .Prompt("FIQ Handler")
                .Default(false)
                .Help("Select this option if your platform supports the function\narm_decodefiq().  This is used primarily to support secure TrustZone\ninterrupts received on the FIQ vector.");

            Arm64GicVersion = this.Config<int>("ARM64_GIC_VERSION")
                .Prompt("GIC version")
                .Default(2, when: () => SelectedArm64ChipSelection.Is(Arm64ChipSelection.A64) || SelectedArm64ChipSelection.Is(Arm64ChipSelection.Bcm2711))
                .Default(3)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("4"))
                .Help("Version of Generic Interrupt Controller (GIC) supported by the\narchitecture");

            if (Symbols.Arm64GicVersion.Raw == RuleValue.From("2"))
            {
                Arm64GicEoimode = this.Config<bool>("ARM64_GIC_EOIMODE")
                    .Default(false)
                    .Help("Enable GICC_CTLR.EOImode, this will separates the priority drop and interrupt\ndeactivation operations.");

                if (Symbols.PciMsix.Value)
                {
                    Arm64Gicv2m = this.Config<bool>("ARM64_GICV2M")
                        .Prompt("gicv2m support message irq")
                        .Default(false);
                }

                Arm64Gicv2LegacyIrq0 = this.Config<int>("ARM64_GICV2_LEGACY_IRQ0")
                    .Prompt("pci legacy irq0 default val")
                    .Default(35)
                    .Help("qemu pci legacy irq0 val, not support if val < 0");
            }

            if (Symbols.Arm64GicVersion.Raw == RuleValue.From("3"))
            {
                Arm64Gicv3SpiEdge = this.Config<bool>("ARM64_GICV3_SPI_EDGE")
                    .Prompt("Configure all SPIs(Shared Peripheral Interrupts) as edge-triggered by default")
                    .Default(false)
                    .Help("Configure all SPIs(Shared Peripheral Interrupts) as edge-triggered by default.");

                Arm64Gicv3SpiRoutingCpu0 = this.Config<bool>("ARM64_GICV3_SPI_ROUTING_CPU0")
                    .Prompt("Configure SPI interrupt affinity routing to CPU0 by default")
                    .Default(true, when: static () => Symbols.Smp.Value)
                    .Default(false)
                    .Help("Configure SPI interrupt affinity routing to CPU0 by default.");
            }

            if (Symbols.FsHostfs.Value)
            {
                Arm64SemihostingHostfs = this.Config<bool>("ARM64_SEMIHOSTING_HOSTFS")
                    .Prompt("Semihosting HostFS")
                    .Help("Mount HostFS through semihosting.\n\nThis doesn't support some directory operations like readdir because\nof the limitations of semihosting mechanism.");
            }

            if (Arm64SemihostingHostfs.Value)
            {
                if (Symbols.ArchDcache.Value)
                {
                    Arm64SemihostingHostfsCacheCoherence = this.Config<bool>("ARM64_SEMIHOSTING_HOSTFS_CACHE_COHERENCE")
                        .Prompt("Cache coherence in semihosting hostfs")
                        .Help("Flush & Invalidate cache before & after bkpt instruction.");
                }
            }

            Arm64DcacheDisable = this.Config<bool>("ARM64_DCACHE_DISABLE")
                .Prompt("Disable DCACHE at __start")
                .Default(false);

            Arm64IcacheDisable = this.Config<bool>("ARM64_ICACHE_DISABLE")
                .Prompt("Disable ICACHE at __start")
                .Default(false);

            Arm64VaBits = this.Config<int>("ARM64_VA_BITS")
                .Prompt("Virtual address space size")
                .Default(48)
                .Help("Allows choosing one of multiple possible virtual address\nspace sizes. The level of translation table is determined by\na combination of page size and virtual address space size.\n\nThe choice could be: 32, 36, 42, 48");

            Arm64PaBits = this.Config<int>("ARM64_PA_BITS")
                .Prompt("Physical address space size")
                .Default(48)
                .Help("Choose the maximum physical address range that the kernel will support.\n\nThe choice could be: 32, 36, 42, 48");

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Am62x))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Am62x.Am62xMenu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.A64))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.A64.A64Menu>();
            }

            if (SelectedAllwinnerSunxi64BitSoCSelection.Is(AllwinnerSunxi64BitSoCSelection.A527))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.A527.A527Menu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Rk3399))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Rk3399.Rk3399Menu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Qemu))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Qemu.QemuMenu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.FvpArmv8r))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.FvpV8r.FvpV8rMenu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Imx8))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Imx8.Imx8Menu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Imx9))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Imx9.Imx9Menu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Goldfish))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Goldfish.GoldfishMenu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.ZynqMpsoc))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.ZynqMpsoc.ZynqMpsocMenu>();
            }

            if (SelectedArm64ChipSelection.Is(Arm64ChipSelection.Bcm2711))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Bcm2711.Bcm2711Menu>();
            }
        }
    }
}

internal sealed class Arm64ARMv85ArchitecturalFeaturesMenu : Menu
{
    public Config<bool> Arm64Mte { get; private set; } = null!;

    internal Arm64ARMv85ArchitecturalFeaturesMenu() : base("ARMv8.5 architectural features")
    {
        Arm64Mte = this.Config<bool>("ARM64_MTE")
            .Prompt("Memory Tagging Extension support")
            .Default(true);
        if (Symbols.Arm64Mte.Value)
        {
            Symbols.ArchHaveMemtag.Value = true;
            Symbols.Arm64Tbi.Value = true;
        }
    }
}
