using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Qemu;

internal sealed class QemuMenu : Menu
{
    public QemuVirtChipSelectionMenu VirtChipSelection { get; private set; } = null!;

    internal QemuMenu()
    {
        if (Symbols.ArchChipQemu.Value)
        {
            VirtChipSelection = this.Add(new QemuVirtChipSelectionMenu());
        }
    }
}

internal sealed class QemuVirtChipSelectionMenu : Menu
{
    public enum QemuCoreConfiguration { A53, A57, A72, Unknown }
    public Choice<QemuCoreConfiguration> SelectedQemuCoreConfiguration { get; private set; } = null!;
    public Config<bool> ArchChipQemuWithHv { get; private set; } = null!;

    internal QemuVirtChipSelectionMenu() : base("Qemu Virt Chip Selection")
    {
        SelectedQemuCoreConfiguration = this.Choice<QemuCoreConfiguration>(choice =>
        {
            choice.Prompt("Qemu Core Configuration");
            choice.Default(QemuCoreConfiguration.A53);

            choice.Option(QemuCoreConfiguration.A53, "ARCH_CHIP_QEMU_A53", "Qemu virtual Processor (cortex-a53)");
            if (choice.Is(QemuCoreConfiguration.A53))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.Arm64HavePsci.Value = true;
                Symbols.ArchCortexA53.Value = true;
            }

            choice.Option(QemuCoreConfiguration.A57, "ARCH_CHIP_QEMU_A57", "Qemu virtual Processor (cortex-a57)");
            if (choice.Is(QemuCoreConfiguration.A57))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.Arm64HavePsci.Value = true;
                Symbols.ArchCortexA57.Value = true;
            }

            choice.Option(QemuCoreConfiguration.A72, "ARCH_CHIP_QEMU_A72", "Qemu virtual Processor (cortex-a72)");
            if (choice.Is(QemuCoreConfiguration.A72))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.Arm64HavePsci.Value = true;
                Symbols.ArchCortexA72.Value = true;
            }

            choice.Option(QemuCoreConfiguration.Unknown, "ARCH_CHIP_QEMU_UNKNOWN", "Qemu virtual Processor (unknown CPU)");
            if (choice.Is(QemuCoreConfiguration.Unknown))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.Arm64HavePsci.Value = true;
                Symbols.ArchCpuUnknown.Value = true;
            }
        });

        ArchChipQemuWithHv = this.Config<bool>("ARCH_CHIP_QEMU_WITH_HV")
            .Prompt("Qemu with hypervisor (e.g. kvm, hvf)")
            .Default(false);
    }
}
