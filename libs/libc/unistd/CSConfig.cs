using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Unistd;

internal sealed class UnistdMenu : Menu
{
    public UnistdProgramExecutionOptionsMenu ProgramExecutionOptions { get; private set; } = null!;
    public Config<string> LibcHostname { get; private set; } = null!;
    public Config<int> LibcOpenMax { get; private set; } = null!;
    public Config<int> NameMax { get; private set; } = null!;
    public Config<int> PathMax { get; private set; } = null!;
    public Config<int> LineMax { get; private set; } = null!;

    internal UnistdMenu()
    {
        ProgramExecutionOptions = this.Add(new UnistdProgramExecutionOptionsMenu());

        LibcHostname = this.Config<string>("LIBC_HOSTNAME")
            .Prompt("Host name for this device")
            .Default("")
            .Help("A unique name to identify device on the network");

        LibcOpenMax = this.Config<int>("LIBC_OPEN_MAX")
            .Prompt("OPEN_MAX for this device")
            .Default(256)
            .Help("The maximum number of files that a process can have open\nat any time.  Must not be less than _POSIX_OPEN_MAX.");

        NameMax = this.Config<int>("NAME_MAX")
            .Prompt("Maximum size of a file name")
            .Default(32)
            .Help("The maximum size of a file name.");

        PathMax = this.Config<int>("PATH_MAX")
            .Prompt("Maximum size of path name")
            .Default(256)
            .Help("The maximum size of path name.");

        LineMax = this.Config<int>("LINE_MAX")
            .Prompt("Maximum size of line")
            .Default(64, when: static () => Symbols.DefaultSmall.Value)
            .Default(80, when: static () => !Symbols.DefaultSmall.Value)
            .Help("The maximum size of line. Unless otherwise noted, the maximum length, in bytes,\nof a utility's input line (either standard input or another file), when the\nutility is described as processing text files. The length includes room for\nthe trailing newline.");
    }
}

internal sealed class UnistdProgramExecutionOptionsMenu : Menu
{
    public Config<bool> LibcExecfuncs { get; private set; } = null!;
    public Config<bool> ExecfuncsHaveSymtab { get; private set; } = null!;
    public Config<string> ExecfuncsSymtabArray { get; private set; } = null!;
    public Config<string> ExecfuncsNsymbolsVar { get; private set; } = null!;
    public Config<bool> ExecfuncsSystemSymtab { get; private set; } = null!;
    public Config<int> PosixSpawnDefaultStacksize { get; private set; } = null!;

    internal UnistdProgramExecutionOptionsMenu() : base("Program Execution Options")
    {
        if (!Symbols.BinfmtDisable.Value)
        {
            LibcExecfuncs = this.Config<bool>("LIBC_EXECFUNCS")
                .Prompt("Enable exec[l|v] / posix_spawn() Support")
                .Default(false)
                .Help("Enable support for the exec[l|v] family of functions that can be\nused to start other programs, terminating the current program and\nthe posix_spawn() family of functions that can be used to start other\nprograms without terminating the current program.  The typical\nusage of the exec[l|v] functions is (1) first call vfork() to create\na new thread, then (2) call exec[l|v] to replace the new thread with\na program from the file system.\n\nNOTE 1: This two step process start is completely unnecessary in\nNuttX and is provided only for compatibility with Unix systems.  These\nfunctions are essentially just wrapper functions that (1) call the\nnon-standard binfmt function 'exec', and then (2) exit(0).  Since\nthe new thread will be terminated by the exec[l|v] call, it really\nserved no purpose other than to support Unix compatibility.\n\nThe posix_spawn() functions do not have this inefficiency.\n\nNOTE 2: Support for exec[l|v] and posix_spawn() is conditional\nbecause they require additional support for symbol tables that\nwill not be available in the typical system.");
        }

        if (LibcExecfuncs.Value)
        {
            if (!Symbols.BuildKernel.Value)
            {
                ExecfuncsHaveSymtab = this.Config<bool>("EXECFUNCS_HAVE_SYMTAB")
                    .Prompt("Have symbol table")
                    .Default(false)
                    .Help("If you have a system symbol table, then you may select this\noption in order to use it.  Symbol tables are required in most\ncases in order to link executable programs to the base code.\n\nNOTE: This option only pre-initializes the system symbol table as\ndefined by CONFIG_EXECFUNCS_SYMTAB_ARRAY and CONFIG_EXECFUNCS_NSYMBOLS_VAR.\nThis is simply an optional, automatic initialization of the\nsystem symbol table.  You would need to do this, for example, in\nin the kernel build were the first task must be run from a program\non the file system.  This option has no other effect.\n\nOptionally, you can always call binfmt_setsymtab() from your\nboard-specific logic or, equivalently, call boardctl(BOARDIOC_APP_SYMTAB)\nfrom your application initialization logic.");
            }

            if (ExecfuncsHaveSymtab.Value)
            {
                ExecfuncsSymtabArray = this.Config<string>("EXECFUNCS_SYMTAB_ARRAY")
                    .Prompt("Symbol table name used by exec[l|v]")
                    .Default("g_symtab")
                    .Help("The exec[l|v] and posix_spawn() functions are wrapper functions that\ncall the non-standard binfmt function 'exec').  The binfmt\nfunction 'exec' needs to have (1) a symbol table that provides the\nlist of symbols exported by the base code, and (2) the number of\nsymbols in that table.  This selection provides the name of that\nsymbol table.");

                ExecfuncsNsymbolsVar = this.Config<string>("EXECFUNCS_NSYMBOLS_VAR")
                    .Prompt("Name of variable holding the number of symbols")
                    .Default("g_nsymbols")
                    .Help("The exec[l|v] and posix_spawn() functions are wrapper functions that\ncall the non-standard binfmt function 'exec').  The binfmt\nfunction 'exec' needs to have (1) a symbol table that provides the\nlist of symbols exported by the base code, and (2) the number of\nsymbols in that table.  This selection provides the name of an 'int'\nvariable that contains the number of symbols in the symbol table.");

                ExecfuncsSystemSymtab = this.Config<bool>("EXECFUNCS_SYSTEM_SYMTAB")
                    .Prompt("Generate and include system symbol table")
                    .Default(false)
                    .Help("Generate symbol table which includes symbols for all available\nsyscalls, libc and libm functions. It makes system significantly\nlarger but actual applications can reuse maximum from the system\nimage.\n\nThe symbol table array is named g_symtab and variable holding\nnumber of exported symbols g_nsymbols. It matches expected defaults\nfrom entries above. But they can be changed and generated symbol table\ncan be used as template by application.");
            }
        }

        PosixSpawnDefaultStacksize = this.Config<int>("POSIX_SPAWN_DEFAULT_STACKSIZE")
            .Prompt("Default task_spawn Stack Size")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw)
            .Help("The actual size to use for the child task's stack can be set with\nposix_spawnattr_setstacksize().  This value specifies the default\nstack size to use if posix_spawnattr_setstacksize() is not used.\nDefault: 2048.");
    }
}
