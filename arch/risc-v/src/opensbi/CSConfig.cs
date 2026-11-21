using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Opensbi;

internal sealed class OpensbiMenu : Menu
{
    public Config<bool> Opensbi { get; private set; } = null!;
    public Config<bool> OpensbiDomains { get; private set; } = null!;

    internal OpensbiMenu()
    {
        if (Symbols.ArchRiscv.Value && Symbols.AllowBsdComponents.Value)
        {
            Opensbi = this.Config<bool>("OPENSBI")
                .Prompt("OpenSBI support")
                .Default(false)
                .Help("Enable or disable Open Source Supervisor Binary Interface (OpenSBI) features\nfor RISC-V.");
        }

        if (Opensbi.Value)
        {
            OpensbiDomains = this.Config<bool>("OPENSBI_DOMAINS")
                .Prompt("Support multiple OpenSBI boot domains")
                .Default(false);
        }
    }
}
