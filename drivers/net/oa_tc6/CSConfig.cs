using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Net.OaTc6;

internal sealed class OaTc6Menu : Menu
{
    public Config<bool> NetOaTc6 { get; private set; } = null!;
    public Config<bool> NetOaTc6Ncv7410 { get; private set; } = null!;
    public Config<bool> NetOaTc6Ncv7410Leds { get; private set; } = null!;
    public Config<bool> NetOaTc6Lan865x { get; private set; } = null!;
    public Config<int> NetOaTc6Lan865xMac { get; private set; } = null!;

    internal OaTc6Menu()
    {
        if (Symbols.Netdevices.Value)
        {
            NetOaTc6 = this.Config<bool>("NET_OA_TC6", isMenu: true)
                .Prompt("OPEN Alliance 10BASE-T1x MAC-PHYs")
                .Default(false)
                .Help("Enable support for OPEN Alliance protocol SPI MAC-PHYs.");
        }

        if (NetOaTc6.Value)
        {
            NetOaTc6Ncv7410 = this.Config<bool>("NET_OA_TC6_NCV7410")
                .Prompt("Onsemi NCV7410 (NCN26010) 10BASE-T1S SPI MAC-PHY Support")
                .Default(false);

            if (NetOaTc6Ncv7410.Value)
            {
                NetOaTc6Ncv7410Leds = this.Config<bool>("NET_OA_TC6_NCV7410_LEDS")
                    .Prompt("Setup NCV7410 DIO outputs as status LEDs")
                    .Default(false)
                    .Help("Setup DIO0 to blink on TX/RX and DIO1 to reflect the LCTL bit in the PHY CONTROL register (Up/Down).");
            }

            NetOaTc6Lan865x = this.Config<bool>("NET_OA_TC6_LAN865X")
                .Prompt("Microchip LAN865x 10BASE-T1S SPI MAC-PHY Support")
                .Default(false);

            if (NetOaTc6Lan865x.Value)
            {
                NetOaTc6Lan865xMac = this.Config<int>("NET_OA_TC6_LAN865X_MAC")
                    .Prompt("LAN865x lower 3 bytes of MAC address")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("16777215"))
                    .Help("LAN865x does not have a factory-assigned MAC address, it has to be provided externally");
            }
        }
    }
}
