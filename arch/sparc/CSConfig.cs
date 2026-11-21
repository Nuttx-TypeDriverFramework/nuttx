using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc;

internal sealed class SparcMenu : Menu
{
    public enum SparcChipSelection { Bm3803, Bm3823, S698pm }
    public Choice<SparcChipSelection> SelectedSparcChipSelection { get; private set; } = null!;
    public Config<bool> ArchSparcV8 { get; private set; } = null!;
    public Config<string> ArchFamily { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;

    internal SparcMenu()
    {
        if (Symbols.ArchSparc.Value)
        {
            SelectedSparcChipSelection = this.Choice<SparcChipSelection>(choice =>
            {
                choice.Prompt("SPARC chip selection");
                choice.Default(SparcChipSelection.Bm3803);

                choice.Option(SparcChipSelection.Bm3803, "ARCH_CHIP_BM3803", "BM3803")
                    .Help("Microchip BM3803 (ARCH_SPARC_V8)");
                if (choice.Is(SparcChipSelection.Bm3803))
                {
                    Symbols.ArchSparcV8.Value = true;
                    Symbols.ArchHaveMathH.Value = true;
                    Symbols.ArchHaveReset.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveTickless.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(SparcChipSelection.Bm3823, "ARCH_CHIP_BM3823", "BM3823")
                    .Help("Microchip BM3823 (ARCH_SPARC_V8)");
                if (choice.Is(SparcChipSelection.Bm3823))
                {
                    Symbols.ArchSparcV8.Value = true;
                    Symbols.ArchHaveMathH.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(SparcChipSelection.S698pm, "ARCH_CHIP_S698PM", "S698PM")
                    .Help("ORBITA Sailing S698PM (ARCH_SPARC_V8)");
                if (choice.Is(SparcChipSelection.S698pm))
                {
                    Symbols.ArchSparcV8.Value = true;
                    Symbols.ArchHaveMathH.Value = true;
                    Symbols.ArchHaveIrqprio.Value = true;
                    Symbols.ArchVecnotirq.Value = true;
                    Symbols.ArchHaveRamfuncs.Value = true;
                    Symbols.ArchHaveMulticpu.Value = true;
                    Symbols.ArchHaveTestset.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
            });

            ArchSparcV8 = this.Config<bool>("ARCH_SPARC_V8")
                .Default(false);
            if (Symbols.ArchSparcV8.Value)
            {
                Symbols.ArchHaveStackcheck.Value = true;
            }

            ArchFamily = this.Config<string>("ARCH_FAMILY")
                .Default("sparc_v8", when: () => ArchSparcV8.Value);

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("bm3803", when: () => SelectedSparcChipSelection.Is(SparcChipSelection.Bm3803))
                .Default("bm3823", when: () => SelectedSparcChipSelection.Is(SparcChipSelection.Bm3823))
                .Default("s698pm", when: () => SelectedSparcChipSelection.Is(SparcChipSelection.S698pm));

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.SparcV8.SparcV8Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.Bm3803.Bm3803Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.Bm3823.Bm3823Menu>();

            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Sparc.Src.S698pm.S698pmMenu>();
        }
    }
}
