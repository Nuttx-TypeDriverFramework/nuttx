using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Qemu;

internal sealed class QemuMenu : Menu
{
    public QemuVirtChipSelectionMenu VirtChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipQemuTrustzone { get; private set; } = null!;

    internal QemuMenu()
    {
        if (Symbols.ArchChipQemuArm.Value)
        {
            VirtChipSelection = this.Add(new QemuVirtChipSelectionMenu());

            ArchChipQemuTrustzone = this.Config<bool>("ARCH_CHIP_QEMU_TRUSTZONE")
                .Prompt("Enable Arm Security Extensions (TrustZone)")
                .Default(false)
                .Help("Doc: https://qemu-project.gitlab.io/qemu/system/arm/virt.html\nshows that set secure=on/of can emulating a guest CPU which\nimplements the Arm Security Extensions (TrustZone).\nThe default is off. And this config can enable/disable\nTrustZone in qemu chip.");
            if (Symbols.ArchChipQemuTrustzone.Value)
            {
                Symbols.ArchHaveTrustzone.Value = true;
            }
        }
    }
}

internal sealed class QemuVirtChipSelectionMenu : Menu
{
    public enum QemuCoreConfiguration { Cortexa7, Cortexr5 }
    public Choice<QemuCoreConfiguration> SelectedQemuCoreConfiguration { get; private set; } = null!;

    internal QemuVirtChipSelectionMenu() : base("Qemu Virt Chip Selection")
    {
        SelectedQemuCoreConfiguration = this.Choice<QemuCoreConfiguration>(choice =>
        {
            choice.Prompt("Qemu Core Configuration");
            choice.Default(QemuCoreConfiguration.Cortexa7);

            choice.Option(QemuCoreConfiguration.Cortexa7, "ARCH_CHIP_QEMU_CORTEXA7", "Qemu virtual Processor (cortex-a7)");
            if (choice.Is(QemuCoreConfiguration.Cortexa7))
            {
                Symbols.ArchCortexa7.Value = true;
                Symbols.ArchHaveAddrenv.Value = true;
                Symbols.ArchHaveElfExecutable.Value = true;
                Symbols.ArchHaveLowvectors.Value = true;
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.ArchNeedAddrenvMapping.Value = true;
                Symbols.ArmHaveNeon.Value = true;
                Symbols.ArmHavePsci.Value = true;
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }

            choice.Option(QemuCoreConfiguration.Cortexr5, "ARCH_CHIP_QEMU_CORTEXR5", "Qemu virtual Processor (cortex-r5)");
            if (choice.Is(QemuCoreConfiguration.Cortexr5))
            {
                Symbols.ArchCortexr5.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveLowvectors.Value = true;
                Symbols.ArmSemihostingPoweroff.Value = true;
                Symbols.Armv7rHaveGicv2.Value = true;
                Symbols.Armv7rHavePtm.Value = true;
            }
        });
    }
}
