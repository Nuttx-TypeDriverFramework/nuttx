using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Xmc4.Xmc4800Relax;

internal sealed class Xmc4800RelaxMenu : Menu
{
    public Config<bool> Ecat { get; private set; } = null!;

    internal Xmc4800RelaxMenu()
    {
        if (Symbols.ArchBoardXmc4800relax.Value)
        {
            Ecat = this.Config<bool>("ECAT")
                .Prompt("Enable EtherCAT interface")
                .Default(true)
                .Help("Enable start up of the EtherCAT interface and configure ports.");
        }
    }
}
