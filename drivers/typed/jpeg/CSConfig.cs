using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Jpeg;

internal sealed class JpegMenu : Menu
{
    public Config<bool> OsJpeg { get; private set; } = null!;

    internal JpegMenu()
    {
        if (Symbols.OsDma.Value)
        {
            OsJpeg = this.Config<bool>("OS_JPEG")
                .Default(false);
        }
    }
}
