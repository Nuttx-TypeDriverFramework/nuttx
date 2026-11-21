using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Symtab;

internal sealed class SymtabMenu : Menu
{
    public Config<bool> Allsyms { get; private set; } = null!;
    public Config<bool> SymtabOrderedbyname { get; private set; } = null!;
    public Config<bool> SymtabOrderedbyvalue { get; private set; } = null!;
    public Config<bool> SymtabDecorated { get; private set; } = null!;

    internal SymtabMenu()
    {
        Allsyms = this.Config<bool>("ALLSYMS")
            .Prompt("Load all symbols for debugging")
            .Default(false)
            .Help("Say Y here to let the nuttx print out symbolic crash information and\nsymbolic stack backtraces. This increases the size of the nuttx\nsomewhat, as all symbols have to be loaded into the nuttx image.");
        if (Symbols.Allsyms.Value)
        {
            Symbols.LibcPrintExtension.Value = true;
        }

        SymtabOrderedbyname = this.Config<bool>("SYMTAB_ORDEREDBYNAME")
            .Prompt("Symbol Tables Ordered by Name")
            .Default(false)
            .Help("Select if the symbol table is ordered by symbol name.  In this case,\nthe logic can perform faster lookups using a binary search.\nOtherwise, the symbol table is assumed to be un-ordered and only\nslow, linear searches are supported.");

        SymtabOrderedbyvalue = this.Config<bool>("SYMTAB_ORDEREDBYVALUE")
            .Prompt("Symbol Tables Ordered by Value")
            .Default(false)
            .Help("Select if the symbol table is ordered by symbol value.");

        SymtabDecorated = this.Config<bool>("SYMTAB_DECORATED")
            .Prompt("Symbols are decorated with leading underscores")
            .Default(false)
            .Help("Select if symbols in relocatable objects are decorated with a leading\nunderscore. This option will remove the underscore from symbol names\nwhen relocating a loadable object.");
    }
}
