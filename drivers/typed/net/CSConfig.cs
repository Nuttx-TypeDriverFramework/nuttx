using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Net;

internal sealed class NetMenu : Menu
{
    public Config<bool> OsEth { get; private set; } = null!;
    public Config<int> OsNetdevBridgeMaxTxSlots { get; private set; } = null!;

    internal NetMenu()
    {
        if (Symbols.Net.Value && Symbols.NetEthernet.Value &&
            !Symbols.NetVlan.Value && Symbols.MmIob.Value)
        {
            if (Symbols.SchedHpwork.Value && Symbols.SchedLpwork.Value)
            {
                OsEth = this.Config<bool>("OS_ETH")
                    .Default(false);
            }

            if ((Symbols.SchedHpwork.Value || Symbols.SchedLpwork.Value) &&
                ((OsEth != null && OsEth.Value) || Symbols.OsUsbNet.Value))
            {
                OsNetdevBridgeMaxTxSlots = this.Config<int>("OS_NETDEV_BRIDGE_MAX_TX_SLOTS")
                    .Prompt("Maximum in-flight TX slots in typed netdev bridge")
                    .Default(16)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("128"))
                    .Help("Maximum number of in-flight TX packet slots tracked by the typed netdev lower-half bridge.");
            }
        }
    }
}
