using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stdlib;

internal sealed class StdlibMenu : Menu
{
    public StdlibOptionsMenu Options { get; private set; } = null!;

    internal StdlibMenu()
    {
        Options = this.Add(new StdlibOptionsMenu());
    }
}

internal sealed class StdlibOptionsMenu : Menu
{
    public Config<int> LibcRandOrder { get; private set; } = null!;
    public Config<string> LibcHomedir { get; private set; } = null!;
    public Config<string> LibcTmpdir { get; private set; } = null!;
    public Config<int> LibcMaxTmpfile { get; private set; } = null!;
    public Config<int> LibcMaxExitfuns { get; private set; } = null!;
    public Config<bool> LibcDisableHexstrToFloat { get; private set; } = null!;

    internal StdlibOptionsMenu() : base("stdlib Options")
    {
        LibcRandOrder = this.Config<int>("LIBC_RAND_ORDER")
            .Prompt("Order of the random number generate")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
            .Help("The order of the random number generator. 0=fast but very bad random\nnumbers, 3=slow but very good random numbers.\n0 just use integer generation, 1-3 use floating point generation");

        LibcHomedir = this.Config<string>("LIBC_HOMEDIR")
            .Prompt("Home directory")
            .Default("/")
            .Help("The home directory to use with operations like such as 'cd ~'");

        LibcTmpdir = this.Config<string>("LIBC_TMPDIR")
            .Prompt("Temporary file directory")
            .Default("/tmp")
            .Help("If a write-able file system is selected, this string will be\nprovided to specify the full path to a directory where temporary\nfiles can be created.  This would be a good application of RAM disk:\nTo provide temporary storage for application data.");

        LibcMaxTmpfile = this.Config<int>("LIBC_MAX_TMPFILE")
            .Prompt("Maximum size of a temporary file path")
            .Default(32)
            .Help("If a write-able file system is selected, then temporary file may be\nsupported at the path provided by LIBC_TMPDIR.  The tmpnam() interface\nkeeps a static copy of this last filename produced; this value is the\nmaximum size of that last filename.  This size is the size of the full\nfile path.");

        LibcMaxExitfuns = this.Config<int>("LIBC_MAX_EXITFUNS")
            .Prompt("Maximum amount of exit functions")
            .Default(0)
            .Help("Configure the amount of exit functions for atexit/on_exit. The ANSI\ndefault is 32, but most likely we don't need as many.");

        LibcDisableHexstrToFloat = this.Config<bool>("LIBC_DISABLE_HEXSTR_TO_FLOAT")
            .Prompt("Disable hex-string to float/double conversions")
            .Default(static () => Symbols.DefaultSmall.Value)
            .Help("Disables parsing of hexadecimal floating-point constants (C99 %a),\ne.g., \"0x1.fp3\", in strtod(), strtof(), strtold(), and sscanf(\"%a\").\nThis saves flash space since hex-float parsing adds significant code\nand is rarely needed in embedded systems. Decimal float parsing remains\navailable.");
    }
}
