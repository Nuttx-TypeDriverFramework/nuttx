using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Or1k;

internal sealed class Or1kMenu : Menu
{
    public enum OpenRISCChipSelection { Mor1kx, Or1kCustom }
    public Choice<OpenRISCChipSelection> SelectedOpenRISCChipSelection { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal Or1kMenu()
    {
        if (Symbols.ArchOr1k.Value)
        {
            this.Comment("OpenRISC Options");

            SelectedOpenRISCChipSelection = this.Choice<OpenRISCChipSelection>(choice =>
            {
                choice.Prompt("OpenRISC chip selection");
                choice.Default(OpenRISCChipSelection.Mor1kx);

                choice.Option(OpenRISCChipSelection.Mor1kx, "ARCH_CHIP_MOR1KX", "mor1kx");

                choice.Option(OpenRISCChipSelection.Or1kCustom, "ARCH_CHIP_OR1K_CUSTOM", "Custom OpenRISC chip")
                    .Help("Select this option if there is no directory for the chip under arch/or1k/src/.");
                if (choice.Is(OpenRISCChipSelection.Or1kCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("mor1kx", when: () => SelectedOpenRISCChipSelection.Is(OpenRISCChipSelection.Mor1kx));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Or1k.Src.Mor1kx.Mor1kxMenu>();
        }
    }
}
