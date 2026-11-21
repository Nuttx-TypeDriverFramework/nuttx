using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Hc;

internal sealed class HcMenu : Menu
{
    public enum HcChipSelection { Mcs92s12nec64, HcCustom }
    public Choice<HcChipSelection> SelectedHcChipSelection { get; private set; } = null!;
    public Config<bool> ArchHsc12 { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal HcMenu()
    {
        if (Symbols.ArchHc.Value)
        {
            SelectedHcChipSelection = this.Choice<HcChipSelection>(choice =>
            {
                choice.Prompt("HC chip selection");
                choice.Default(HcChipSelection.Mcs92s12nec64);

                choice.Option(HcChipSelection.Mcs92s12nec64, "ARCH_CHIP_MCS92S12NEC64", "MCS92S12NEC64")
                    .Help("Motorola/Freescale MCS92S12NEC64 (M9S12)");
                if (choice.Is(HcChipSelection.Mcs92s12nec64))
                {
                    Symbols.ArchHsc12.Value = true;
                    Symbols.MmSmall.Value = true;
                }

                choice.Option(HcChipSelection.HcCustom, "ARCH_CHIP_HC_CUSTOM", "Custom HC chip")
                    .Help("Select this option if there is no directory for the chip under arch/hc/src/.");
                if (choice.Is(HcChipSelection.HcCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchHsc12 = this.Config<bool>("ARCH_HSC12")
                .Default(false);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("m9s12", when: () => SelectedHcChipSelection.Is(HcChipSelection.Mcs92s12nec64));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Hc.Src.M9s12.M9s12Menu>();
        }
    }
}
