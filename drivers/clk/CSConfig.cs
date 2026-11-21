using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Clk;

internal sealed class ClkMenu : Menu
{
    public Config<bool> Clk { get; private set; } = null!;
    public Config<bool> ClkRpmsg { get; private set; } = null!;

    internal ClkMenu()
    {
        Clk = this.Config<bool>("CLK", isMenu: true)
            .Prompt("Clock management (CLK) driver interfaces")
            .Default(false)
            .Help("The base clock drivers and clock management sets. These interfaces are used\nto enable/disable clocks and set clock rate for drivers");

        if (Clk.Value)
        {
            if (Symbols.Rpmsg.Value)
            {
                ClkRpmsg = this.Config<bool>("CLK_RPMSG")
                    .Prompt("RPMSG clk driver")
                    .Default(false)
                    .Help("RPMSG clk are proxy/master pairs clock that operate clks between client and\nserver processor.");
            }
        }
    }
}
