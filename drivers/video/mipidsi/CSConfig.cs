using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Video.Mipidsi;

internal sealed class MipidsiMenu : Menu
{
    public Config<bool> MipiDsi { get; private set; } = null!;
    public Config<bool> MipiDsiDriver { get; private set; } = null!;

    internal MipidsiMenu()
    {
        MipiDsi = this.Config<bool>("MIPI_DSI", isMenu: true)
            .Prompt("Dsi Driver Support")
            .Default(false)
            .Help("Enables building of a dsi generic driver.");

        if (MipiDsi.Value)
        {
            MipiDsiDriver = this.Config<bool>("MIPI_DSI_DRIVER")
                .Prompt("MIPI DSI Character Driver")
                .Default(false);
        }
    }
}
