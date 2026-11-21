using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Relay;

internal sealed class RelayMenu : Menu
{
    public RelaySupportMenu Support { get; private set; } = null!;

    internal RelayMenu()
    {
        Support = this.Add(new RelaySupportMenu());
    }
}

internal sealed class RelaySupportMenu : Menu
{
    public Config<bool> Relay { get; private set; } = null!;
    public Config<bool> RelayGpio { get; private set; } = null!;

    internal RelaySupportMenu() : base("Relay Support")
    {
        Relay = this.Config<bool>("RELAY")
            .Prompt("Relay driver support")
            .Default(false);

        if (Relay.Value)
        {
            if (Symbols.Ioexpander.Value)
            {
                RelayGpio = this.Config<bool>("RELAY_GPIO")
                    .Prompt("Relay gpio driver support")
                    .Default(false);
            }
        }
    }
}
