using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.Arm.Armv8M;

internal sealed class Armv8MMenu : Menu
{
    public Config<bool> Armv8mLibm { get; private set; } = null!;

    internal Armv8MMenu()
    {
        if (Symbols.ArchArmv8m.Value)
        {
            if (Symbols.Libm.Value)
            {
                Armv8mLibm = this.Config<bool>("ARMV8M_LIBM")
                    .Prompt("Architecture specific optimizations")
                    .Default(false)
                    .Help("Enable ARMv8 specific floating point optimizations.");
                if (Symbols.Armv8mLibm.Value)
                {
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchCeil.Value = true;
                    }
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchFloor.Value = true;
                    }
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchNearbyint.Value = true;
                    }
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchRint.Value = true;
                    }
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchRound.Value = true;
                    }
                    if (Symbols.ArchDpfpu.Value)
                    {
                        Symbols.LibmArchTrunc.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchCeilf.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchFloorf.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchNearbyintf.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchRintf.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchRoundf.Value = true;
                    }
                    if (Symbols.ArchFpu.Value)
                    {
                        Symbols.LibmArchTruncf.Value = true;
                    }
                }
            }
        }
    }
}
