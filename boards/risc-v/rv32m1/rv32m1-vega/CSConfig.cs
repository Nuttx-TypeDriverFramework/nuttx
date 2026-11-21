using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Rv32m1.Rv32m1Vega;

internal sealed class Rv32m1VegaMenu : Menu
{
    public Config<bool> Rv32m1OpenisaToolchain { get; private set; } = null!;

    internal Rv32m1VegaMenu()
    {
        if (Symbols.ArchBoardRv32m1Vega.Value)
        {
            Rv32m1OpenisaToolchain = this.Config<bool>("RV32M1_OPENISA_TOOLCHAIN")
                .Prompt("Utilize OPEN ISA Toolchain")
                .Default(false)
                .Help("With OPEN ISA Toolchain, RV32M1 RISC-V Core Capability can be exploited.");
            if (Symbols.Rv32m1OpenisaToolchain.Value)
            {
                Symbols.ArchRiscvIntxcptExtensions.Value = true;
            }
        }
    }
}
