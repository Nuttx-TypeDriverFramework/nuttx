using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.QemuRv;

internal sealed class QemuRvMenu : Menu
{
    public enum QemuChipSelection { Rv32, Rv64 }
    public Choice<QemuChipSelection> SelectedQemuChipSelection { get; private set; } = null!;
    public Config<bool> ArchChipQemuRvIsaM { get; private set; } = null!;
    public Config<bool> ArchChipQemuRvIsaA { get; private set; } = null!;
    public Config<bool> ArchChipQemuRvIsaC { get; private set; } = null!;
    public Config<bool> ArchChipQemuRvIsaV { get; private set; } = null!;
    public Config<bool> ArchChipQemuRvCluster { get; private set; } = null!;
    public Config<Hex> ArchChipQemuRvPlic { get; private set; } = null!;
    public Config<Hex> ArchChipQemuRvClint { get; private set; } = null!;
    public Config<Hex> ArchChipQemuRvAclint { get; private set; } = null!;
    public Config<bool> QemuRptunMaster { get; private set; } = null!;
    public Config<Hex> QemuRptunShmBase { get; private set; } = null!;
    public Config<int> QemuRptunShmSize { get; private set; } = null!;
    public Config<Hex> QemuRptunMasterIpi { get; private set; } = null!;
    public Config<int> QemuRptunRemoteNum { get; private set; } = null!;
    public Config<string> QemuRptunRemoteIpis { get; private set; } = null!;

    internal QemuRvMenu()
    {
        if (Symbols.ArchChipQemuRv.Value)
        {
            this.Comment("QEMU RISC-V Options");

            SelectedQemuChipSelection = this.Choice<QemuChipSelection>(choice =>
            {
                choice.Prompt("QEMU Chip Selection");
                choice.Default(QemuChipSelection.Rv32);

                choice.Option(QemuChipSelection.Rv32, "ARCH_CHIP_QEMU_RV32", "QEMU RV32");
                if (choice.Is(QemuChipSelection.Rv32))
                {
                    Symbols.ArchRv32.Value = true;
                }

                choice.Option(QemuChipSelection.Rv64, "ARCH_CHIP_QEMU_RV64", "QEMU RV64");
                if (choice.Is(QemuChipSelection.Rv64))
                {
                    Symbols.ArchRv64.Value = true;
                }
            });

            ArchChipQemuRvIsaM = this.Config<bool>("ARCH_CHIP_QEMU_RV_ISA_M")
                .Prompt("Standard Extension for Integer Multiplication and Division")
                .Default(false);
            if (Symbols.ArchChipQemuRvIsaM.Value)
            {
                Symbols.ArchRvIsaM.Value = true;
            }

            ArchChipQemuRvIsaA = this.Config<bool>("ARCH_CHIP_QEMU_RV_ISA_A")
                .Prompt("Standard Extension for Atomic Instructions")
                .Default(false);
            if (Symbols.ArchChipQemuRvIsaA.Value)
            {
                Symbols.ArchRvIsaA.Value = true;
            }

            ArchChipQemuRvIsaC = this.Config<bool>("ARCH_CHIP_QEMU_RV_ISA_C")
                .Prompt("Standard Extension for Compressed Instructions")
                .Default(false);
            if (Symbols.ArchChipQemuRvIsaC.Value)
            {
                Symbols.ArchRvIsaC.Value = true;
            }

            ArchChipQemuRvIsaV = this.Config<bool>("ARCH_CHIP_QEMU_RV_ISA_V")
                .Prompt("Standard Extension for Vector Instructions")
                .Default(false);
            if (Symbols.ArchChipQemuRvIsaV.Value)
            {
                Symbols.ArchRvIsaV.Value = true;
            }

            ArchChipQemuRvCluster = this.Config<bool>("ARCH_CHIP_QEMU_RV_CLUSTER")
                .Prompt("Enable cluster support")
                .Default(true, when: static () => Symbols.Rptun.Value)
                .Default(false);

            if (ArchChipQemuRvCluster.Value)
            {
                ArchChipQemuRvPlic = this.Config<Hex>("ARCH_CHIP_QEMU_RV_PLIC")
                    .Prompt("Base address of PLIC device")
                    .Default(static () => RuleValue.From("0xc000000"));

                ArchChipQemuRvClint = this.Config<Hex>("ARCH_CHIP_QEMU_RV_CLINT")
                    .Prompt("Base address of CLINT device")
                    .Default(static () => RuleValue.From("0x2000000"));

                ArchChipQemuRvAclint = this.Config<Hex>("ARCH_CHIP_QEMU_RV_ACLINT")
                    .Prompt("Base address of ACLINT device")
                    .Default(static () => RuleValue.From("0x2f00000"));
            }

            if (Symbols.Rptun.Value)
            {
                QemuRptunMaster = this.Config<bool>("QEMU_RPTUN_MASTER")
                    .Prompt("RPTUN master node")
                    .Default(false);

                QemuRptunShmBase = this.Config<Hex>("QEMU_RPTUN_SHM_BASE")
                    .Prompt("RPTUN share memory base")
                    .Default(static () => RuleValue.From("0x80ff8000"))
                    .Help("For master node, this is base of all RPTUN shared\nmemory blocks, one for each remote node. To avoid\noverlapping of RPTUN memory with NuttX memory,\nmemory configs of NuttX for master node shall be\ncarefully checked.\nFor remote node, this is base of its block.\nRPTUN memory preparation is done by master node.");

                QemuRptunShmSize = this.Config<int>("QEMU_RPTUN_SHM_SIZE")
                    .Prompt("RPTUN share memory block size")
                    .Default(32768)
                    .Help("The size of RPTUN shared memory block between two\npeers. There are multiple blocks at the master node.");

                if (!QemuRptunMaster.Value)
                {
                    QemuRptunMasterIpi = this.Config<Hex>("QEMU_RPTUN_MASTER_IPI")
                        .Prompt("RPTUN master's IPI address")
                        .Default(static () => RuleValue.From("0x2000000"))
                        .Help("The IPI address of master node, used by remote RPTUN\nnodes to notify master.");
                }

                if (QemuRptunMaster.Value)
                {
                    QemuRptunRemoteNum = this.Config<int>("QEMU_RPTUN_REMOTE_NUM")
                        .Prompt("Number of remote nodes")
                        .Default(1);
                }

                if (QemuRptunMaster.Value)
                {
                    QemuRptunRemoteIpis = this.Config<string>("QEMU_RPTUN_REMOTE_IPIS")
                        .Prompt("RPTUN remote IPI addresses")
                        .Default("0x2010000")
                        .Help("A comma separated list of IPI addresses for remote\nnodes, addresses shall be in hex with leading 0x and\nonly the first RPTUM_REMOTE_NUM entries be used.");
                }
            }
        }
    }
}
