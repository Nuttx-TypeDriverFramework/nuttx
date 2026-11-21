using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Mips;

internal sealed class MipsMenu : Menu
{
    public enum MipsChipSelection { Pic32mx, Pic32mz, MipsCustom }
    public Choice<MipsChipSelection> SelectedMipsChipSelection { get; private set; } = null!;
    public Config<bool> ArchMips32 { get; private set; } = null!;
    public Config<bool> ArchMipsM4k { get; private set; } = null!;
    public Config<bool> ArchMipsMicroaptiv { get; private set; } = null!;
    public Config<bool> ArchMipsM5150 { get; private set; } = null!;
    public Config<bool> ArchHaveEic { get; private set; } = null!;
    public Config<bool> ArchHaveMicromips { get; private set; } = null!;
    public Config<bool> MipsMicromips { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal MipsMenu()
    {
        if (Symbols.ArchMips.Value)
        {
            SelectedMipsChipSelection = this.Choice<MipsChipSelection>(choice =>
            {
                choice.Prompt("MIPS chip selection");
                choice.Default(MipsChipSelection.Pic32mx);

                choice.Option(MipsChipSelection.Pic32mx, "ARCH_CHIP_PIC32MX", "PIC32MX")
                    .Help("Microchip PIC32MX (MIPS32)");
                if (choice.Is(MipsChipSelection.Pic32mx))
                {
                    Symbols.ArchMips32.Value = true;
                    Symbols.ArchHaveEic.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(MipsChipSelection.Pic32mz, "ARCH_CHIP_PIC32MZ", "PIC32MZ")
                    .Help("Microchip PIC32MZ (MIPS32)");
                if (choice.Is(MipsChipSelection.Pic32mz))
                {
                    Symbols.ArchMips32.Value = true;
                    Symbols.ArchHaveEic.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(MipsChipSelection.MipsCustom, "ARCH_CHIP_MIPS_CUSTOM", "Custom MIPS chip")
                    .Help("Select this option if there is no directory for the chip under arch/mips/src/.");
                if (choice.Is(MipsChipSelection.MipsCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchMips32 = this.Config<bool>("ARCH_MIPS32")
                .Default(false);
            if (Symbols.ArchMips32.Value)
            {
                Symbols.ArchHaveFork.Value = true;
            }

            ArchMipsM4k = this.Config<bool>("ARCH_MIPS_M4K")
                .Default(false);

            ArchMipsMicroaptiv = this.Config<bool>("ARCH_MIPS_MICROAPTIV")
                .Default(false);
            if (Symbols.ArchMipsMicroaptiv.Value)
            {
                Symbols.ArchHaveMicromips.Value = true;
            }

            ArchMipsM5150 = this.Config<bool>("ARCH_MIPS_M5150")
                .Default(false);
            if (Symbols.ArchMipsM5150.Value)
            {
                Symbols.ArchHaveMicromips.Value = true;
            }

            ArchHaveEic = this.Config<bool>("ARCH_HAVE_EIC")
                .Default(false);

            ArchHaveMicromips = this.Config<bool>("ARCH_HAVE_MICROMIPS")
                .Default(false);

            if (ArchHaveMicromips.Value)
            {
                MipsMicromips = this.Config<bool>("MIPS_MICROMIPS")
                    .Prompt("Use microMIPS ISA")
                    .Default(false)
                    .Help("The processor supports both the MIPS32 ISA and the microMIPS ISA.\nIf this option is selected, the microMIPS ISA will be used.\nOtherwise, the MIPS32 ISA will be used.");
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("mips32", when: () => ArchMips32.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("pic32mx", when: () => SelectedMipsChipSelection.Is(MipsChipSelection.Pic32mx))
                .Default("pic32mz", when: () => SelectedMipsChipSelection.Is(MipsChipSelection.Pic32mz));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Common.CommonMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Mips32.Mips32Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Pic32mx.Pic32mxMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Mips.Src.Pic32mz.Pic32mzMenu>();
        }
    }
}
