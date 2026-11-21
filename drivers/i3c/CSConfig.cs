using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.I3c;

internal sealed class I3cMenu : Menu
{
    public Config<bool> I3c { get; private set; } = null!;
    public Config<bool> I3cDriver { get; private set; } = null!;

    internal I3cMenu()
    {
        I3c = this.Config<bool>("I3C", isMenu: true)
            .Prompt("I3C Driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" I3C driver.\nSee include/nuttx/i3c/master.h for further I3C driver information.");

        if (I3c.Value)
        {
            I3cDriver = this.Config<bool>("I3C_DRIVER")
                .Prompt("I3C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i3c[N] that may be\nused to perform I3C bus transfers from applications.  The intent of\nthis driver is to support I3C testing.  It is not suitable for use\nin any real driver application.");
        }
    }
}
