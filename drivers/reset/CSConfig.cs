using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Reset;

internal sealed class ResetMenu : Menu
{
    public Config<bool> Reset { get; private set; } = null!;
    public Config<bool> ResetRpmsg { get; private set; } = null!;

    internal ResetMenu()
    {
        Reset = this.Config<bool>("RESET", isMenu: true)
            .Prompt("reset driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" reset driver.");

        if (Reset.Value && Symbols.Rptun.Value)
        {
            ResetRpmsg = this.Config<bool>("RESET_RPMSG")
                .Prompt("Reset rpmsg driver support")
                .Default(false)
                .Help("This selection enables rpmsg support for reset.");
        }
    }
}
