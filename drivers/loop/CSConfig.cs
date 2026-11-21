using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Loop;

internal sealed class LoopMenu : Menu
{
    public Config<bool> DevLoop { get; private set; } = null!;

    internal LoopMenu()
    {
        DevLoop = this.Config<bool>("DEV_LOOP")
            .Prompt("Enable loop device")
            .Default(false)
            .Help("Supports the standard loop device that can be used to export a\nfile (or character device) as a block device.");
    }
}
