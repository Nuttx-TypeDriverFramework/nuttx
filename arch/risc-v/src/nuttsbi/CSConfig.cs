using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Nuttsbi;

internal sealed class NuttsbiMenu : Menu
{
    public Config<bool> Nuttsbi { get; private set; } = null!;
    public Config<int> NuttsbiHartCnt { get; private set; } = null!;
    public Config<Hex> NuttsbiIpiBase { get; private set; } = null!;
    public Config<Hex> NuttsbiMtimeBase { get; private set; } = null!;
    public Config<Hex> NuttsbiMtimecmpBase { get; private set; } = null!;
    public Config<bool> NuttsbiLateInit { get; private set; } = null!;

    internal NuttsbiMenu()
    {
        if (Symbols.ArchRiscv.Value && Symbols.ArchUseSMode.Value)
        {
            Nuttsbi = this.Config<bool>("NUTTSBI")
                .Prompt("Use NuttX native SBI")
                .Default(false)
                .Help("Use NuttX minimalistic SBI");
        }

        if (Nuttsbi.Value)
        {
            NuttsbiHartCnt = this.Config<int>("NUTTSBI_HART_CNT")
                .Prompt("Amount of harts in SoC")
                .Default(1);

            NuttsbiIpiBase = this.Config<Hex>("NUTTSBI_IPI_BASE")
                .Prompt("MSWI base address")
                .Default(static () => RuleValue.From("0"))
                .Help("Sets the address of mtimecmp memory mapped register");

            NuttsbiMtimeBase = this.Config<Hex>("NUTTSBI_MTIME_BASE")
                .Prompt("MTIME base address")
                .Default(static () => RuleValue.From("0"))
                .Help("Sets the address of mtime memory mapped register");

            NuttsbiMtimecmpBase = this.Config<Hex>("NUTTSBI_MTIMECMP_BASE")
                .Prompt("MTIMECMP base address")
                .Default(static () => RuleValue.From("0"))
                .Help("Sets the address of mtimecmp memory mapped register");

            NuttsbiLateInit = this.Config<bool>("NUTTSBI_LATE_INIT")
                .Prompt("Target has sbi_late_init() implementation")
                .Default(false);
        }
    }
}
