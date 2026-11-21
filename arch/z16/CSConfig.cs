using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Z16;

internal sealed class Z16Menu : Menu
{
    public enum ZneoChipSelection { Z16f2810, Z16f2811, Z16f3211, Z16f6411, Z16Custom }
    public Choice<ZneoChipSelection> SelectedZneoChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipZ16f { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal Z16Menu()
    {
        if (Symbols.ArchZ16.Value)
        {
            this.Comment("Z16 Configuration Options");

            SelectedZneoChipSelection = this.Choice<ZneoChipSelection>(choice =>
            {
                choice.Prompt("ZNEO chip selection");
                choice.Default(ZneoChipSelection.Z16f2811);

                choice.Option(ZneoChipSelection.Z16f2810, "ARCH_CHIP_Z16F2810", "Z16F2810")
                    .Help("ZiLOG Z16F2810");
                if (choice.Is(ZneoChipSelection.Z16f2810))
                {
                    Symbols.ArchChipZ16f.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(ZneoChipSelection.Z16f2811, "ARCH_CHIP_Z16F2811", "Z16F2811")
                    .Help("ZiLOG Z16F2811");
                if (choice.Is(ZneoChipSelection.Z16f2811))
                {
                    Symbols.ArchChipZ16f.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(ZneoChipSelection.Z16f3211, "ARCH_CHIP_Z16F3211", "Z16F3211")
                    .Help("ZiLOG Z16F321");
                if (choice.Is(ZneoChipSelection.Z16f3211))
                {
                    Symbols.ArchChipZ16f.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(ZneoChipSelection.Z16f6411, "ARCH_CHIP_Z16F6411", "Z16F6411")
                    .Help("ZiLOG Z16F6411");
                if (choice.Is(ZneoChipSelection.Z16f6411))
                {
                    Symbols.ArchChipZ16f.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                }

                choice.Option(ZneoChipSelection.Z16Custom, "ARCH_CHIP_Z16_CUSTOM", "Custom ZNEO chip")
                    .Help("Select this option if there is no directory for the chip under arch/z16/src/.");
                if (choice.Is(ZneoChipSelection.Z16Custom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchChipZ16f = this.Config<bool>("ARCH_CHIP_Z16F");
            if (Symbols.ArchChipZ16f.Value)
            {
                if (Symbols.WindowsCygwin.Value)
                {
                    Symbols.CygwinWintool.Value = true;
                }
            }

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("z16f", when: () => ArchChipZ16f.Value);

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z16.Src.Common.CommonMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Z16.Src.Z16f.Z16fMenu>();
        }
    }
}
