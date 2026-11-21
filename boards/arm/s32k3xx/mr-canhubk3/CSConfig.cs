using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.S32k3xx.MrCanhubk3;

internal sealed class MrCanhubk3Menu : Menu
{
    public Config<bool> S32k3xxTja1153 { get; private set; } = null!;
    public Config<bool> S32k3xxSelftest { get; private set; } = null!;

    internal MrCanhubk3Menu()
    {
        if (Symbols.ArchBoardMrCanhubk3.Value)
        {
            if (Symbols.S32k3xxFlexcan.Value)
            {
                S32k3xxTja1153 = this.Config<bool>("S32K3XX_TJA1153")
                    .Prompt("TJA1153 Initialization Sequence")
                    .Default(false)
                    .Help("Enables a basic NXP TJA1153 initialization routine to\nconfigure the CAN PHY to allow all incoming and outgoing traffic.");
            }

            S32k3xxSelftest = this.Config<bool>("S32K3XX_SELFTEST")
                .Prompt("MR-CANHUBK3 Board Self-Test")
                .Default(false)
                .Help("Run basic routines to verify that all board components are up and\nrunning.  Results are send to the syslog, it is recommended to\nenable all output levels (error, warning and info).");
        }
    }
}
