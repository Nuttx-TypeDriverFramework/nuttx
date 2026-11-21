using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.K230;

internal sealed class K230Menu : Menu
{
    public Config<bool> K230RptunMaster { get; private set; } = null!;
    public Config<Hex> K230RptunShmAddr { get; private set; } = null!;
    public Config<int> K230RptunShmSize { get; private set; } = null!;
    public Config<int> K230RptunIpiDev { get; private set; } = null!;
    public Config<bool> K230Ipi { get; private set; } = null!;
    public Config<bool> K230IpiResetUponInit { get; private set; } = null!;

    internal K230Menu()
    {
        if (Symbols.Rptun.Value)
        {
            K230RptunMaster = this.Config<bool>("K230_RPTUN_MASTER")
                .Prompt("RPTUN master node")
                .Default(true, when: static () => Symbols.RptunLoader.Value)
                .Default(false);

            K230RptunShmAddr = this.Config<Hex>("K230_RPTUN_SHM_ADDR")
                .Prompt("RPTUN share memory address")
                .Default(static () => RuleValue.From("0x80200000"))
                .Help("RPTUN shared memory start address.");

            K230RptunShmSize = this.Config<int>("K230_RPTUN_SHM_SIZE")
                .Prompt("RPTUN share memory size")
                .Default(32768)
                .Help("RPTUN shared memory size in bytes.");

            K230RptunIpiDev = this.Config<int>("K230_RPTUN_IPI_DEV")
                .Prompt("IPI device num for RPTUN purpose")
                .Default(0)
                .Help("Choose the IPI device for RPTUN purpose, should be within 0..3");
        }

        K230Ipi = this.Config<bool>("K230_IPI")
            .Prompt("Enable K230 IPI driver")
            .Default(true, when: static () => Symbols.Rptun.Value)
            .Default(false);

        if (K230Ipi.Value)
        {
            K230IpiResetUponInit = this.Config<bool>("K230_IPI_RESET_UPON_INIT")
                .Prompt("Reset K230 mailbox device upon initialization")
                .Default(false)
                .Help("Reset whole K230 mailbox device upon k230_ipi_init.");
        }
    }
}
