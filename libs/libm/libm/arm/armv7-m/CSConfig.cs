using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.Arm.Armv7M;

internal sealed class Armv7MMenu : Menu
{
    public Config<bool> Armv7mLibm { get; private set; } = null!;

    internal Armv7MMenu()
    {
        if (Symbols.ArchArmv7m.Value)
        {
            if (Symbols.ArchFpu.Value)
            {
                if (Symbols.Libm.Value)
                {
                    Armv7mLibm = this.Config<bool>("ARMV7M_LIBM")
                        .Prompt("Architecture specific FPU optimizations")
                        .Default(false)
                        .Help("Enable ARMv7E-M specific floating point optimizations\nfor fabsf() and fsqrtf()");
                    if (Symbols.Armv7mLibm.Value)
                    {
                        Symbols.LibmArchFabsf.Value = true;
                        Symbols.LibmArchSqrtf.Value = true;
                    }
                }
            }
        }
    }
}
