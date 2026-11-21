using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Sim.Sim.Sim;

internal sealed class SimMenu : Menu
{
    public Config<Hex> ExamplesTouchscreenBgcolor { get; private set; } = null!;
    public Config<bool> SimRpmsgMaster { get; private set; } = null!;
    public Config<int> SimListenerStacksize { get; private set; } = null!;
    public Config<int> SimClientprio { get; private set; } = null!;
    public Config<int> SimServerprio { get; private set; } = null!;
    public Config<int> SimListenerprio { get; private set; } = null!;
    public Config<int> SimWtgahrs2Uartn { get; private set; } = null!;
    public Config<Hex> SimRndisMacaddr { get; private set; } = null!;
    public Config<int> SimCandevCharIdx { get; private set; } = null!;
    public Config<int> SimCandevSockIdx { get; private set; } = null!;

    internal SimMenu()
    {
        if (Symbols.ArchBoardSim.Value)
        {
            if (Symbols.ExamplesTouchscreen.Raw)
            {
                ExamplesTouchscreenBgcolor = this.Config<Hex>("EXAMPLES_TOUCHSCREEN_BGCOLOR")
                    .Prompt("Background color for apps/examples/touchscreen")
                    .Default(static () => RuleValue.From("0x007b68ee"));
            }

            if (Symbols.Rpmsg.Value)
            {
                SimRpmsgMaster = this.Config<bool>("SIM_RPMSG_MASTER")
                    .Prompt("Rpmsg Master")
                    .Default(false);
            }

            if (Symbols.SimTouchscreen.Value)
            {
                this.Comment("NX Server Options");

                SimListenerStacksize = this.Config<int>("SIM_LISTENER_STACKSIZE")
                    .Prompt("NX Server/Listener Stack Size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("The stacksize to use when creating the NX server.  Default 2048");

                SimClientprio = this.Config<int>("SIM_CLIENTPRIO")
                    .Prompt("Client Priority")
                    .Default(100)
                    .Help("The client priority.  Default: 100");

                SimServerprio = this.Config<int>("SIM_SERVERPRIO")
                    .Prompt("Server Priority")
                    .Default(120)
                    .Help("The server priority.  Default: 120");

                SimListenerprio = this.Config<int>("SIM_LISTENERPRIO")
                    .Prompt("Listener Priority")
                    .Default(80)
                    .Help("The priority of the event listener thread. Default 80.");
            }

            if (Symbols.SensorsWtgahrs2.Raw & Symbols.SimUartNumber.Raw > RuleValue.From("0"))
            {
                SimWtgahrs2Uartn = this.Config<int>("SIM_WTGAHRS2_UARTN")
                    .Prompt("Wtgahrs2 sensor serial interface number")
                    .Default(-1)
                    .Help("We can select the number according to which SIM_UARTX_NAME is used to sensor.\nThis range is 0-4.");
            }

            if (Symbols.Rndis.Value)
            {
                SimRndisMacaddr = this.Config<Hex>("SIM_RNDIS_MACADDR")
                    .Prompt("RNDIS MAC address")
                    .Default(static () => RuleValue.From("0xfadedeadbeef"))
                    .Help("If the hardware has no built-in MAC address then the fixed,\nsoftware-assigned MAC address MAC address must provided\nwith this selection.");
            }
        }

        if (Symbols.SimCandevChar.Value)
        {
            SimCandevCharIdx = this.Config<int>("SIM_CANDEV_CHAR_IDX")
                .Prompt("CAN chardev interface")
                .Default(0)
                .Help("Host SocketCAN network interface used by simulated CAN character driver");
        }

        if (Symbols.SimCandevSock.Value)
        {
            SimCandevSockIdx = this.Config<int>("SIM_CANDEV_SOCK_IDX")
                .Prompt("CAN SocketCAN interface")
                .Default(0)
                .Help("Host SocketCAN network interface used by simulated SocketCAN");
        }
    }
}
