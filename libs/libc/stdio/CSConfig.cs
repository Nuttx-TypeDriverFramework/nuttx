using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Stdio;

internal sealed class StdioMenu : Menu
{
    public StdioStandardCIOMenu StandardCIO { get; private set; } = null!;

    internal StdioMenu()
    {
        StandardCIO = this.Add(new StdioStandardCIOMenu());
    }
}

internal sealed class StdioStandardCIOMenu : Menu
{
    public Config<bool> StdioDisableBuffering { get; private set; } = null!;
    public Config<int> StdioBufferSize { get; private set; } = null!;
    public Config<bool> StdioLinebuffer { get; private set; } = null!;
    public Config<int> NungetChars { get; private set; } = null!;
    public Config<bool> LibcFloatingpoint { get; private set; } = null!;
    public Config<bool> LibcNumberedArgs { get; private set; } = null!;
    public Config<int> LibcNlArgmax { get; private set; } = null!;
    public Config<bool> LibcScanset { get; private set; } = null!;
    public Config<bool> LibcPrintExtension { get; private set; } = null!;

    internal StdioStandardCIOMenu() : base("Standard C I/O")
    {
        if (Symbols.FileStream.Value)
        {
            StdioDisableBuffering = this.Config<bool>("STDIO_DISABLE_BUFFERING")
                .Prompt("Disable STDIO Buffering")
                .Default(false)
                .Help("Tiny systems may need to disable all support for I/O buffering in\norder to minimize the memory footprint.\n\nNOTE that even if STDIO buffering is enabled, you can still disable\nbuffering by setting CONFIG_STDIO_BUFFER_SIZE=0 or dynamically\nthrough the setvbuf() interface.  In this case, however,  memory\nused for buffering will be eliminated, of course, but there will be\nno reduction in static code size.  Only setting\nCONFIG_STDIO_DISABLE_BUFFERING will reduce static code size.\n\nThe setvbuf() interface is not available if\nCONFIG_STDIO_DISABLE_BUFFERING is selected.");
        }

        if (!StdioDisableBuffering.Value)
        {
            StdioBufferSize = this.Config<int>("STDIO_BUFFER_SIZE")
                .Prompt("STDIO buffer size")
                .Default(64)
                .Help("Size of buffers using within the C buffered I/O interfaces (printf,\nputchar, fwrite, etc.).  This function sets the initial I/O buffer\nsize.  Zero disables I/O buffering initially.  Any buffer size may\nbe subsequently modified using setvbuf().");

            StdioLinebuffer = this.Config<bool>("STDIO_LINEBUFFER")
                .Prompt("STDIO line buffering")
                .Default(true)
                .Help("Sets the default behavior to flush buffered I/O whenever a newline\ncharacter is found in the output data stream.  This setting just\nsets the initial default behavior of all streams.  The behavior of\nan individual stream can be changed via setvbuf().");
        }

        NungetChars = this.Config<int>("NUNGET_CHARS")
            .Prompt("Number unget() characters")
            .Default(2)
            .Help("Number of characters that can be buffered by ungetc() (Only if\nFILE_STREAM equals y)");

        if (!Symbols.LibmNone.Value)
        {
            LibcFloatingpoint = this.Config<bool>("LIBC_FLOATINGPOINT")
                .Prompt("Enable floating point in printf")
                .Default(static () => !Symbols.DefaultSmall.Value && Symbols.ArchFpu.Value)
                .Help("By default, floating point support in printf, sscanf, etc. is\ndisabled.  This option will enable floating point support.");
        }

        LibcNumberedArgs = this.Config<bool>("LIBC_NUMBERED_ARGS")
            .Prompt("Enable numbered arguments in printf")
            .Default(false)
            .Help("Enables support for numbered arguments in printf.\n\n  printf(\"%3$s %3$s %1$s %2$s\\n\", \"1\", \"2\", \"3\"); --> \"3 3 1 2\"\n  printf(\"%3$*2$.*1$f\\n\", 4, 8, 1.234567); --> \"  1.2346\"\n\nAttention: Mixing of numbered and sequential arguments in one\nformat string is not allowed according to POSIX.");

        if (LibcNumberedArgs.Value)
        {
            LibcNlArgmax = this.Config<int>("LIBC_NL_ARGMAX")
                .Prompt("Maximum number of numbered arguments for printf")
                .Default(9)
                .Range(static () => RuleValue.From("9"), static () => RuleValue.From("999999"))
                .Help("Applies only if there are numbered arguments in your format string.\nThe number of sequential arguments isn't affected.\nWill be copied into stdio POSIX macro NL_ARGMAX.\n\nAttention: Increasing this value will increase stack usage\nof printf.");
        }

        LibcScanset = this.Config<bool>("LIBC_SCANSET")
            .Prompt("Scanset support")
            .Default(false)
            .Help("Add scanset support to sscanf().");

        LibcPrintExtension = this.Config<bool>("LIBC_PRINT_EXTENSION")
            .Default(false)
            .Help("Enables non-standard \"%p*\" extensions for the printf family.\n\nCAVEAT: If your system is using any of the printf C family\nfunctions, it's probably unsafe to enable this option because\nthe extension is not compatible with the C standard. Namely,\nan ordinary character following a \"%p\" conversion is interpreted\nin a non-standard way, which might crash the code which expects\nthe standard semantics. For that reason, in the future versions\nof NuttX, this extension might be removed, or changed in an\nAPI-incompatible way to avoid conflicts with the standards.\n(Eg. use different characters for conversions specifiers,\nor switch to a completely separate API, say \"nuttx_printf\".)");
    }
}
