using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Coresight;

internal sealed class CoresightMenu : Menu
{
    public Config<bool> Coresight { get; private set; } = null!;
    public Config<int> CoresightMaxOutportNum { get; private set; } = null!;
    public Config<int> CoresightTimeout { get; private set; } = null!;
    public Config<bool> CoresightEtb { get; private set; } = null!;
    public Config<bool> CoresightEtm { get; private set; } = null!;
    public Config<string> CoresightEtmVersion { get; private set; } = null!;
    public Config<bool> CoresightEtmUseCoprocessor { get; private set; } = null!;
    public Config<bool> CoresightFunnel { get; private set; } = null!;
    public Config<bool> CoresightReplicator { get; private set; } = null!;
    public Config<bool> CoresightStm { get; private set; } = null!;
    public Config<bool> CoresightTmc { get; private set; } = null!;
    public Config<bool> CoresightTpiu { get; private set; } = null!;

    internal CoresightMenu()
    {
        Coresight = this.Config<bool>("CORESIGHT", isMenu: true)
            .Prompt("Coresight Driver Support")
            .Default(false)
            .Help("Coresight drivers support.");

        if (Coresight.Value)
        {
            CoresightMaxOutportNum = this.Config<int>("CORESIGHT_MAX_OUTPORT_NUM")
                .Prompt("Max outport number of coresight device")
                .Default(2);

            CoresightTimeout = this.Config<int>("CORESIGHT_TIMEOUT")
                .Prompt("Timeout us for waiting register state change")
                .Default(100);

            CoresightEtb = this.Config<bool>("CORESIGHT_ETB")
                .Prompt("ETB coresight device support")
                .Default(false);

            CoresightEtm = this.Config<bool>("CORESIGHT_ETM")
                .Prompt("ETM coresight device support")
                .Default(false);

            if (CoresightEtm.Value)
            {
                CoresightEtmVersion = this.Config<string>("CORESIGHT_ETM_VERSION")
                    .Prompt("Coresight ETM version")
                    .Default("v3");

                CoresightEtmUseCoprocessor = this.Config<bool>("CORESIGHT_ETM_USE_COPROCESSOR")
                    .Prompt("Whether use coprocessor to access ETM registers")
                    .Default(false);
            }

            CoresightFunnel = this.Config<bool>("CORESIGHT_FUNNEL")
                .Prompt("Funnel coresight device support")
                .Default(false);

            CoresightReplicator = this.Config<bool>("CORESIGHT_REPLICATOR")
                .Prompt("Replicator coresight device support")
                .Default(false);

            CoresightStm = this.Config<bool>("CORESIGHT_STM")
                .Prompt("STM coresight device support")
                .Default(false);

            CoresightTmc = this.Config<bool>("CORESIGHT_TMC")
                .Prompt("TMC coresight device support")
                .Default(false);

            CoresightTpiu = this.Config<bool>("CORESIGHT_TPIU")
                .Prompt("TPIU coresight device support")
                .Default(false);
        }
    }
}
