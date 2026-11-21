using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libm;

internal sealed class LibmMenu : Menu
{
    public enum SelectMathLibrary { Libm, LibmNewlib, LibmLibmcs, LibmOpenlibm, LibmToolchain, LibmNone }
    public Choice<SelectMathLibrary> SelectedSelectMathLibrary { get; private set; } = null!;

    internal LibmMenu()
    {
        SelectedSelectMathLibrary = this.Choice<SelectMathLibrary>(choice =>
        {
            choice.Prompt("Select math library");
            choice.Default(SelectMathLibrary.LibmNone, when: static () => Symbols.DefaultSmall.Value);
            choice.Default(SelectMathLibrary.LibmToolchain, when: static () => !Symbols.DefaultSmall.Value);

            if (!Symbols.ArchMathH.Value)
            {
                choice.Option(SelectMathLibrary.Libm, "LIBM", "Math library from NuttX")
                    .Help("By default, no math library will be provided by NuttX.  In this\ncase, it is assumed that (1) no math library is required, or (2) you\nwill be using the math.h and float.h headers file and the libm\nlibrary provided by your toolchain.\n\nThis is may be a very good choice is possible because your toolchain\nmay have have a highly optimized version of libm.\n\nAnother possibility is that you have a custom, architecture-specific\nmath library and that the corresponding math.h file resides at\narch/<architecture>/include/math.h.  The option is selected via\nCONFIG_ARCH_MATH_H.  If ARCH_MATH_H is selected,then the\ninclude/nuttx/lib/math.h header file will be copied to include/math.h\nwhere it can be used by your applications.\n\nIf ARCH_MATH_H is not defined, then this option can be selected to\nbuild a generic, math library built into NuttX.  This math library\ncomes from the Rhombus OS and was written by Nick Johnson.  The\nRhombus OS math library port was contributed by Darcy Gong.");
                if (choice.Is(SelectMathLibrary.Libm))
                {
                    Symbols.ArchFloatH.Value = true;
                }
            }

            if (!Symbols.ArchMathH.Value)
            {
                choice.Option(SelectMathLibrary.LibmNewlib, "LIBM_NEWLIB", "Math library from Newlib")
                    .Help("Math library from Newlib");
            }

            if (!Symbols.ArchMathH.Value)
            {
                if (Symbols.AllowBsdComponents.Value)
                {
                    choice.Option(SelectMathLibrary.LibmLibmcs, "LIBM_LIBMCS", "Math library from LibmCS")
                        .Help("Math library from libmcs");
                }
            }

            if (!Symbols.ArchMathH.Value)
            {
                choice.Option(SelectMathLibrary.LibmOpenlibm, "LIBM_OPENLIBM", "Math library from openlibm")
                    .Help("Math library from openlibm");
            }

            choice.Option(SelectMathLibrary.LibmToolchain, "LIBM_TOOLCHAIN", "Math library from toolchain");

            choice.Option(SelectMathLibrary.LibmNone, "LIBM_NONE", "No math library");
        });

        if (SelectedSelectMathLibrary.Is(SelectMathLibrary.Libm))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libm.LibmMenu>();
        }

        if (SelectedSelectMathLibrary.Is(SelectMathLibrary.LibmNewlib))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Newlib.NewlibMenu>();
        }

        if (SelectedSelectMathLibrary.Is(SelectMathLibrary.LibmLibmcs))
        {
            this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Libs.Libm.Libmcs.LibmcsMenu>();
        }
    }
}
