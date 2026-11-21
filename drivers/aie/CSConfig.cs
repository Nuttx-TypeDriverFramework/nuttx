using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Aie;

internal sealed class AieMenu : Menu
{
    public Config<bool> AiEngine { get; private set; } = null!;

    internal AieMenu()
    {
        AiEngine = this.Config<bool>("AI_ENGINE")
            .Prompt("AI Engine Acceleration Support")
            .Default(false)
            .Help("Drivers for various AI engine devices.");
    }
}
