using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Elf;

internal sealed class ElfMenu : Menu
{
    public Config<bool> LibcElf { get; private set; } = null!;
    public ElfModuleLibraryConfigurationMenu ModuleLibraryConfiguration { get; private set; } = null!;

    internal ElfMenu()
    {
        LibcElf = this.Config<bool>("LIBC_ELF")
            .Prompt("Enable module library")
            .Default(false);
        if (Symbols.LibcElf.Value)
        {
            Symbols.LibcArchElf.Value = true;
            if (Symbols.ArchHaveTextHeap.Value)
            {
                Symbols.ArchUseTextHeap.Value = true;
            }
        }

        if (LibcElf.Value)
        {
            ModuleLibraryConfiguration = this.Add(new ElfModuleLibraryConfigurationMenu());
        }
    }
}

internal sealed class ElfModuleLibraryConfigurationMenu : Menu
{
    public Config<int> LibcElfMaxdepend { get; private set; } = null!;
    public Config<int> LibcElfAlignLog2 { get; private set; } = null!;
    public Config<int> LibcElfBuffersize { get; private set; } = null!;
    public Config<int> LibcElfBufferincr { get; private set; } = null!;
    public Config<bool> LibcElfDumpbuffer { get; private set; } = null!;
    public Config<bool> LibcElfHaveSymtab { get; private set; } = null!;
    public Config<int> LibcElfRelocationBuffercount { get; private set; } = null!;
    public Config<int> LibcElfSymbolCachecount { get; private set; } = null!;
    public Config<string> LibcElfSymtabArray { get; private set; } = null!;
    public Config<string> LibcElfNsymbolsVar { get; private set; } = null!;
    public Config<bool> LibcElfSystemSymtab { get; private set; } = null!;
    public Config<bool> LibcElfLoadtoLma { get; private set; } = null!;
    public Config<string> LibcElfExidxSectname { get; private set; } = null!;

    internal ElfModuleLibraryConfigurationMenu() : base("Module library configuration")
    {
        LibcElfMaxdepend = this.Config<int>("LIBC_ELF_MAXDEPEND")
            .Prompt("Max dependencies")
            .Default(2)
            .Help("This setting controls the number of other modules that a new module\nmay depend on.  That is, when a new module in inserted via 'insmod'\nit may depend on symbols exported by other, already installed\nmodules.  This is the maximum number of modules that export symbols\nto the new module.  This maximum is artificial; it is used in the\ncurrent design because it uses some very simple, pre-allocated data\nstructures.\n\nAll dependencies logic my be eliminated by set CONFIG_LIBC_ELF_MAXDEPEND\nto zero.");

        LibcElfAlignLog2 = this.Config<int>("LIBC_ELF_ALIGN_LOG2")
            .Prompt("Log2 Section Alignment")
            .Default(2)
            .Help("Align all sections to this Log2 value:  0->1, 1->2, 2->4, etc.");

        LibcElfBuffersize = this.Config<int>("LIBC_ELF_BUFFERSIZE")
            .Prompt("Module I/O Buffer Size")
            .Default(32)
            .Help("This is an I/O buffer that is used to access the module file.\nVariable length items will need to be read (such as symbol names).\nThis is really just this initial size of the buffer; it will be\nreallocated as necessary to hold large symbol names).  Default: 32");

        LibcElfBufferincr = this.Config<int>("LIBC_ELF_BUFFERINCR")
            .Prompt("Module I/O Buffer Realloc Increment")
            .Default(32)
            .Help("This is an I/O buffer that is used to access the module file.\nVariable length items will need to be read (such as symbol names).\nThis value specifies the size increment to use each time the\nbuffer is reallocated.  Default: 32");

        if (Symbols.DebugInfo.Value)
        {
            LibcElfDumpbuffer = this.Config<bool>("LIBC_ELF_DUMPBUFFER")
                .Prompt("Dump module buffers")
                .Default(false)
                .Help("Dump various module buffers for debug purposes");
        }

        LibcElfHaveSymtab = this.Config<bool>("LIBC_ELF_HAVE_SYMTAB")
            .Prompt("Have symbol table")
            .Default(false)
            .Help("If you have a module library symbol table, then you may select this\noption in order to use it.  Symbol tables are required in most\ncases in order to link executable programs to the base code.");

        LibcElfRelocationBuffercount = this.Config<int>("LIBC_ELF_RELOCATION_BUFFERCOUNT")
            .Prompt("LIBELF Relocation Table Buffer Count")
            .Default(256)
            .Help("This is an cache buffer that is used to store elf relocation table to\nreduce access fs. Default: 256");

        LibcElfSymbolCachecount = this.Config<int>("LIBC_ELF_SYMBOL_CACHECOUNT")
            .Prompt("LIBELF SYMBOL Table Cache Count")
            .Default(256)
            .Help("This is an cache that is used to store elf symbol table to\nreduce access fs. Default: 256");

        if (LibcElfHaveSymtab.Value)
        {
            LibcElfSymtabArray = this.Config<string>("LIBC_ELF_SYMTAB_ARRAY")
                .Prompt("Symbol table name used by dlsym")
                .Default("g_mod_symtab", when: static () => !Symbols.ExecfuncsHaveSymtab.Value)
                .Default(static () => Symbols.ExecfuncsSymtabArray.Raw, when: static () => Symbols.ExecfuncsHaveSymtab.Value);

            LibcElfNsymbolsVar = this.Config<string>("LIBC_ELF_NSYMBOLS_VAR")
                .Prompt("Name of variable holding the number of symbols")
                .Default("g_mod_nsymbols", when: static () => !Symbols.ExecfuncsHaveSymtab.Value)
                .Default(static () => Symbols.ExecfuncsNsymbolsVar.Raw, when: static () => Symbols.ExecfuncsHaveSymtab.Value);

            LibcElfSystemSymtab = this.Config<bool>("LIBC_ELF_SYSTEM_SYMTAB")
                .Prompt("Generate the system symbol table")
                .Default(false);
        }

        LibcElfLoadtoLma = this.Config<bool>("LIBC_ELF_LOADTO_LMA")
            .Prompt("elf load sections to LMA")
            .Default(false)
            .Help("Load all section to LMA not VMA, so the startup code(e.g. start.S) need\nrelocate .data section to the final address(VMA) and zero .bss section\nby self.");

        if (Symbols.CxxException.Value && Symbols.ArchArm.Value)
        {
            LibcElfExidxSectname = this.Config<string>("LIBC_ELF_EXIDX_SECTNAME")
                .Prompt("ELF Section Name for Exception Index")
                .Default(".ARM.exidx")
                .Help("Set the name string for the exception index section on the ELF modules to\nbe loaded by the ELF binary loader.\n\nThis is needed to support exception handling on loadable ELF modules.");
        }
    }
}
