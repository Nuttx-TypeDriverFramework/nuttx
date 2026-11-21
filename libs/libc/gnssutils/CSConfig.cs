using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Gnssutils;

internal sealed class GnssutilsMenu : Menu
{
    public Config<bool> GnssutilsMinmeaLib { get; private set; } = null!;

    internal GnssutilsMenu()
    {
        GnssutilsMinmeaLib = this.Config<bool>("GNSSUTILS_MINMEA_LIB")
            .Prompt("MINMEA NMEA Library")
            .Default(false)
            .Help("Enable support for the MINMEA NMEA library.\n\nNOTE: This library depends on having some version of math.h\nat include/nuttx.  There are some different ways to accomplish\nthis.  See the discussion in the Documentation/legacy_README.md file.");
    }
}
