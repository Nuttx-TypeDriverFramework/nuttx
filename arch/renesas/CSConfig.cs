using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas;

internal sealed class RenesasMenu : Menu
{
    public enum RenesasChipSelection { Sh7032, M30262f8, R5f565neddfc, R5f565nehdfc, R5f565nehdfp, RenesasCustom }
    public Choice<RenesasChipSelection> SelectedRenesasChipSelection { get; private set; } = null!;
    public Config<bool> ArchSh1 { get; private set; } = null!;
    public Config<bool> ArchRenesasRx { get; private set; } = null!;
    public Config<bool> ArchRx65n { get; private set; } = null!;
    public Config<bool> ArchRx65nRsk1mb { get; private set; } = null!;
    public Config<bool> ArchRx65nRsk2mb { get; private set; } = null!;
    public Config<bool> ArchRx65nGrrose { get; private set; } = null!;
    public Config<bool> ArchM16c { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal RenesasMenu()
    {
        if (Symbols.ArchRenesas.Value)
        {
            SelectedRenesasChipSelection = this.Choice<RenesasChipSelection>(choice =>
            {
                choice.Prompt("Renesas chip selection");
                choice.Default(RenesasChipSelection.Sh7032);

                choice.Option(RenesasChipSelection.Sh7032, "ARCH_CHIP_SH7032", "SH7032")
                    .Help("Hitachi/Renesas SH7032 (SH1)");
                if (choice.Is(RenesasChipSelection.Sh7032))
                {
                    Symbols.ArchSh1.Value = true;
                }

                choice.Option(RenesasChipSelection.M30262f8, "ARCH_CHIP_M30262F8", "M30262F8")
                    .Help("Renesas M30262F8 (M16C)");
                if (choice.Is(RenesasChipSelection.M30262f8))
                {
                    Symbols.ArchM16c.Value = true;
                    Symbols.MmSmall.Value = true;
                }

                choice.Option(RenesasChipSelection.R5f565neddfc, "ARCH_CHIP_R5F565NEDDFC", "R5F565NEDDFC")
                    .Help("Renesas RX65N on RSKRX65N-1MB");
                if (choice.Is(RenesasChipSelection.R5f565neddfc))
                {
                    Symbols.ArchRx65nRsk1mb.Value = true;
                    Symbols.ArchRx65n.Value = true;
                }

                choice.Option(RenesasChipSelection.R5f565nehdfc, "ARCH_CHIP_R5F565NEHDFC", "R5F565NEHDFC")
                    .Help("Renesas RX65N on RSKRX65N-2MB");
                if (choice.Is(RenesasChipSelection.R5f565nehdfc))
                {
                    Symbols.ArchRx65nRsk2mb.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                }

                choice.Option(RenesasChipSelection.R5f565nehdfp, "ARCH_CHIP_R5F565NEHDFP", "R5F565NEHDFP")
                    .Help("Renesas RX65N on GR-ROSE");
                if (choice.Is(RenesasChipSelection.R5f565nehdfp))
                {
                    Symbols.ArchRx65nGrrose.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                    Symbols.ArchHaveSpiBitorder.Value = true;
                }

                choice.Option(RenesasChipSelection.RenesasCustom, "ARCH_CHIP_RENESAS_CUSTOM", "Custom Renesas chip")
                    .Help("Select this option if there is no directory for the chip under arch/renesas/src/.");
                if (choice.Is(RenesasChipSelection.RenesasCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchSh1 = this.Config<bool>("ARCH_SH1")
                .Default(false);

            ArchRenesasRx = this.Config<bool>("ARCH_RENESAS_RX")
                .Default(false);
            if (Symbols.ArchRenesasRx.Value)
            {
                Symbols.ArchHaveSetjmp.Value = true;
                if (Symbols.WindowsCygwin.Value)
                {
                    Symbols.CygwinWintool.Value = true;
                }
            }

            ArchRx65n = this.Config<bool>("ARCH_RX65N")
                .Default(false);
            if (Symbols.ArchRx65n.Value)
            {
                Symbols.ArchRenesasRx.Value = true;
            }

            ArchRx65nRsk1mb = this.Config<bool>("ARCH_RX65N_RSK1MB")
                .Default(false);
            if (Symbols.ArchRx65nRsk1mb.Value)
            {
                Symbols.ArchRenesasRx.Value = true;
            }

            ArchRx65nRsk2mb = this.Config<bool>("ARCH_RX65N_RSK2MB")
                .Default(false);
            if (Symbols.ArchRx65nRsk2mb.Value)
            {
                Symbols.ArchRenesasRx.Value = true;
            }

            ArchRx65nGrrose = this.Config<bool>("ARCH_RX65N_GRROSE")
                .Default(false);
            if (Symbols.ArchRx65nGrrose.Value)
            {
                Symbols.ArchRenesasRx.Value = true;
            }

            ArchM16c = this.Config<bool>("ARCH_M16C")
                .Default(false);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("sh1", when: () => ArchSh1.Value)
                .Default("m16c", when: () => ArchM16c.Value)
                .Default("rx65n", when: () => ArchRenesasRx.Value);

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.Common.CommonMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.M16c.M16cMenu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.Sh1.Sh1Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Renesas.Src.Rx65n.Rx65nMenu>();
        }
    }
}
