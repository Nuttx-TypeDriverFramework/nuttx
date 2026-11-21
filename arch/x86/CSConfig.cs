using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X86;

internal sealed class X86Menu : Menu
{
    public enum X86ChipSelection { QemuI486, X86Custom }
    public Choice<X86ChipSelection> SelectedX86ChipSelection { get; private set; } = null!;
    public Config<bool> ArchI486 { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public Config<bool> ArchX86Have32bit { get; private set; } = null!;
    public Config<bool> ArchX86M32 { get; private set; } = null!;

    internal X86Menu()
    {
        if (Symbols.ArchX86.Value)
        {
            this.Comment("x86 Configuration Options");

            SelectedX86ChipSelection = this.Choice<X86ChipSelection>(choice =>
            {
                choice.Prompt("x86 chip selection");
                choice.Default(X86ChipSelection.QemuI486);

                choice.Option(X86ChipSelection.QemuI486, "ARCH_CHIP_QEMU_I486", "Qemu x86 emulation")
                    .Help("Intel i486 architecture");
                if (choice.Is(X86ChipSelection.QemuI486))
                {
                    Symbols.ArchI486.Value = true;
                }

                choice.Option(X86ChipSelection.X86Custom, "ARCH_CHIP_X86_CUSTOM", "Custom x86 chip")
                    .Help("Select this option if there is no directory for the chip under arch/x86/src/.");
                if (choice.Is(X86ChipSelection.X86Custom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchI486 = this.Config<bool>("ARCH_I486")
                .Help("Intel i486 architecture");
            if (Symbols.ArchI486.Value)
            {
                Symbols.ArchX86Have32Bit.Value = true;
            }

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("qemu", when: () => SelectedX86ChipSelection.Is(X86ChipSelection.QemuI486));

            ArchX86Have32bit = this.Config<bool>("ARCH_X86_HAVE_32BIT")
                .Default(false);

            if (ArchX86Have32bit.Value)
            {
                ArchX86M32 = this.Config<bool>("ARCH_X86_M32")
                    .Prompt("Build 32-bit system with a 64-bit machine")
                    .Default(false)
                    .Help("If you are building for a 32-bit target using a native 64-bit\ntoolchain, then you need to add compilation options to select the\n32-bit target.  Selecting this option will add the -m32 option to\nthe compiler command line.");
            }

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.Common.CommonMenu>();

            if (ArchI486.Value)
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.I486.I486Menu>();
            }

            if (SelectedX86ChipSelection.Is(X86ChipSelection.QemuI486))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.X86.Src.Qemu.QemuMenu>();
            }
        }
    }
}
