using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libmcs;

internal sealed class LibmcsMenu : Menu
{
    public Config<bool> LibmLibmcsWantComplex { get; private set; } = null!;

    internal LibmcsMenu()
    {
        LibmLibmcsWantComplex = this.Config<bool>("LIBM_LIBMCS_WANT_COMPLEX")
            .Prompt("libmcs complex support")
            .Default(true)
            .Help("complex support, will use complex.h");
    }
}
