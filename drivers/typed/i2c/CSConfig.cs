using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.I2c;

internal sealed class I2cMenu : Menu
{
    public Config<bool> OsI2c { get; private set; } = null!;

    internal I2cMenu()
    {
        OsI2c = this.Config<bool>("OS_I2C")
            .Default(false);
    }
}
