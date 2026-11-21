using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Machine.Xtensa;

internal sealed class XtensaMenu : Menu
{
    public Config<bool> XtensaStringFunction { get; private set; } = null!;
    public Config<bool> XtensaMemcpy { get; private set; } = null!;
    public Config<bool> XtensaMemmove { get; private set; } = null!;
    public Config<bool> XtensaMemset { get; private set; } = null!;
    public Config<bool> XtensaStrcmp { get; private set; } = null!;
    public Config<bool> XtensaStrcpy { get; private set; } = null!;
    public Config<bool> XtensaStrlen { get; private set; } = null!;
    public Config<bool> XtensaStrncpy { get; private set; } = null!;

    internal XtensaMenu()
    {
        XtensaStringFunction = this.Config<bool>("XTENSA_STRING_FUNCTION")
            .Prompt("Enable optimized XTENSA specific string function")
            .Default(false);
        if (Symbols.XtensaStringFunction.Value)
        {
            Symbols.XtensaMemcpy.Value = true;
            Symbols.XtensaMemmove.Value = true;
            Symbols.XtensaMemset.Value = true;
            Symbols.XtensaStrcmp.Value = true;
            Symbols.XtensaStrcpy.Value = true;
            Symbols.XtensaStrlen.Value = true;
            Symbols.XtensaStrncpy.Value = true;
        }

        XtensaMemcpy = this.Config<bool>("XTENSA_MEMCPY")
            .Prompt("Enable optimized memcpy() for XTENSA")
            .Help("Enable optimized XTENSA specific memcpy() library function");
        if (Symbols.XtensaMemcpy.Value)
        {
            Symbols.LibcArchMemcpy.Value = true;
        }

        XtensaMemmove = this.Config<bool>("XTENSA_MEMMOVE")
            .Prompt("Enable optimized memmove() for XTENSA")
            .Help("Enable optimized XTENSA specific memmove() library function");
        if (Symbols.XtensaMemmove.Value)
        {
            Symbols.LibcArchMemmove.Value = true;
        }

        XtensaMemset = this.Config<bool>("XTENSA_MEMSET")
            .Prompt("Enable optimized memset() for XTENSA")
            .Help("Enable optimized XTENSA specific memset() library function");
        if (Symbols.XtensaMemset.Value)
        {
            Symbols.LibcArchMemset.Value = true;
        }

        XtensaStrcmp = this.Config<bool>("XTENSA_STRCMP")
            .Prompt("Enable optimized strcmp() for XTENSA")
            .Help("Enable optimized XTENSA specific strcmp() library function");
        if (Symbols.XtensaStrcmp.Value)
        {
            Symbols.LibcArchStrcmp.Value = true;
        }

        XtensaStrcpy = this.Config<bool>("XTENSA_STRCPY")
            .Prompt("Enable optimized strcpy() for XTENSA")
            .Help("Enable optimized XTENSA specific strcpy() library function");
        if (Symbols.XtensaStrcpy.Value)
        {
            Symbols.LibcArchStrcpy.Value = true;
        }

        XtensaStrlen = this.Config<bool>("XTENSA_STRLEN")
            .Prompt("Enable optimized strlen() for XTENSA")
            .Help("Enable optimized XTENSA specific strlen() library function");
        if (Symbols.XtensaStrlen.Value)
        {
            Symbols.LibcArchStrlen.Value = true;
        }

        XtensaStrncpy = this.Config<bool>("XTENSA_STRNCPY")
            .Prompt("Enable optimized strncpy() for XTENSA")
            .Help("Enable optimized XTENSA specific strncpy() library function");
        if (Symbols.XtensaStrncpy.Value)
        {
            Symbols.LibcArchStrncpy.Value = true;
        }
    }
}
