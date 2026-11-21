using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Newlib;

internal sealed class NewlibMenu : Menu
{
    public Config<bool> LibmNewlibHwFp { get; private set; } = null!;

    internal NewlibMenu()
    {
        LibmNewlibHwFp = this.Config<bool>("LIBM_NEWLIB_HW_FP")
            .Prompt("Newlib hardware floating-point routines")
            .Default(false)
            .Help("The option is being disabled because the mathfp library is\nnot up to standard due to inaccuracies caused by some of the\nfloating-point algorithms used.");
    }
}
