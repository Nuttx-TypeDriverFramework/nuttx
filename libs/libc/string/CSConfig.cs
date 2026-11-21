using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.String;

internal sealed class StringMenu : Menu
{
    public StringErrnoDecodeSupportMenu ErrnoDecodeSupport { get; private set; } = null!;
    public StringMemcpyMemsetOptionsMenu MemcpyMemsetOptions { get; private set; } = null!;
    public StringSignalDecodeSupportMenu SignalDecodeSupport { get; private set; } = null!;

    internal StringMenu()
    {
        ErrnoDecodeSupport = this.Add(new StringErrnoDecodeSupportMenu());

        MemcpyMemsetOptions = this.Add(new StringMemcpyMemsetOptionsMenu());

        SignalDecodeSupport = this.Add(new StringSignalDecodeSupportMenu());
    }
}

internal sealed class StringErrnoDecodeSupportMenu : Menu
{
    public Config<bool> LibcStrerror { get; private set; } = null!;
    public Config<bool> LibcStrerrorShort { get; private set; } = null!;
    public Config<bool> LibcStrerrorErrnum { get; private set; } = null!;
    public Config<bool> LibcPerrorStdout { get; private set; } = null!;

    internal StringErrnoDecodeSupportMenu() : base("errno Decode Support")
    {
        LibcStrerror = this.Config<bool>("LIBC_STRERROR")
            .Prompt("Enable strerror")
            .Default(false)
            .Help("strerror() is useful because it decodes 'errno' values into human readable\nstrings.  But it can also require a lot of memory.  If this option is not\nselected, strerror() will still exist in the build but it will not decode error\nvalues.  This option should be used by other logic to decide if it should use\nstrerror() or not.  For example, the NSH application will not use strerror()\nif this option is not selected; perror() will not use strerror() is this option\nis not selected (see also NSH_STRERROR).");

        if (LibcStrerror.Value)
        {
            LibcStrerrorShort = this.Config<bool>("LIBC_STRERROR_SHORT")
                .Prompt("Use short error descriptions in strerror()")
                .Default(false)
                .Help("If this option is selected, then strerror() will use shortened string when\nit decodes the error.  Specifically, strerror() is simply use the string that\nis the common name for the error.  For example, the 'errno' value of 2 will\nproduce the string \"No such file or directory\" if LIBC_STRERROR_SHORT\nis not defined but the string \"ENOENT\" if LIBC_STRERROR_SHORT is defined.");
        }

        LibcStrerrorErrnum = this.Config<bool>("LIBC_STRERROR_ERRNUM")
            .Prompt("Print unknown error code in strerror()")
            .Default(() => !LibcStrerror.Value && !Symbols.DefaultSmall.Value)
            .Help("If this option is selected, then strerror() will print error code\nfor unknown errors like \"Unknown error 101\". Default enabled when\nLIBC_STRERROR is not selected.");

        LibcPerrorStdout = this.Config<bool>("LIBC_PERROR_STDOUT")
            .Prompt("perror() to stdout")
            .Default(false)
            .Help("POSIX requires that perror() provide its output on stderr.  This option may\nbe defined, however, to provide perror() output that is serialized with\nother stdout messages.");
    }
}

internal sealed class StringMemcpyMemsetOptionsMenu : Menu
{
    public Config<bool> LibcNewlibOptspeed { get; private set; } = null!;
    public Config<bool> LibcMemcpyVik { get; private set; } = null!;
    public Config<bool> LibcMemcpyPreIncPtrs { get; private set; } = null!;
    public Config<bool> LibcMemcpyIndexedCopy { get; private set; } = null!;
    public Config<bool> LibcMemcpy64bit { get; private set; } = null!;
    public Config<bool> LibcMemsetOptspeed { get; private set; } = null!;
    public Config<bool> LibcMemset64bit { get; private set; } = null!;

    internal StringMemcpyMemsetOptionsMenu() : base("memcpy/memset Options")
    {
        if (Symbols.AllowBsdComponents.Value)
        {
            LibcNewlibOptspeed = this.Config<bool>("LIBC_NEWLIB_OPTSPEED")
                .Prompt("newlib optimized function")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("Use optimized string function implementation based on newlib.");
        }

        if (!LibcNewlibOptspeed.Value && !Symbols.LibcArchMemcpy.Value)
        {
            LibcMemcpyVik = this.Config<bool>("LIBC_MEMCPY_VIK")
                .Prompt("Vik memcpy()")
                .Default(false)
                .Help("Select this option to use the optimized memcpy() function by Daniel Vik.\nSelect this option for improved performance at the expense of increased\nsize. See licensing information in the top-level LICENSE file.");
        }

        if (LibcMemcpyVik.Value)
        {
            LibcMemcpyPreIncPtrs = this.Config<bool>("LIBC_MEMCPY_PRE_INC_PTRS")
                .Prompt("Pre-increment pointers")
                .Default(false)
                .Help("Use pre-increment of pointers. Default is post increment of pointers.");

            LibcMemcpyIndexedCopy = this.Config<bool>("LIBC_MEMCPY_INDEXED_COPY")
                .Prompt("Array indexing")
                .Default(true)
                .Help("Copying data using array indexing. Using this option, disables the\nLIBC_MEMCPY_PRE_INC_PTRS option.");

            LibcMemcpy64bit = this.Config<bool>("LIBC_MEMCPY_64BIT")
                .Prompt("64-bit memcpy()")
                .Default(false)
                .Help("Compiles memcpy() for architectures that support 64-bit operations\nefficiently.");
        }

        if (!LibcNewlibOptspeed.Value && !Symbols.LibcArchMemset.Value)
        {
            LibcMemsetOptspeed = this.Config<bool>("LIBC_MEMSET_OPTSPEED")
                .Prompt("Optimize memset() for speed")
                .Default(false)
                .Help("Select this option to use a version of memcpy() optimized for speed.\nDefault: memcpy() is optimized for size.");
        }

        if (LibcMemsetOptspeed.Value)
        {
            LibcMemset64bit = this.Config<bool>("LIBC_MEMSET_64BIT")
                .Prompt("64-bit memset()")
                .Default(false)
                .Help("Compiles memset() for architectures that support 64-bit operations\nefficiently.");
        }
    }
}

internal sealed class StringSignalDecodeSupportMenu : Menu
{
    public Config<bool> LibcStrsignal { get; private set; } = null!;
    public Config<bool> LibcStrsignalShort { get; private set; } = null!;

    internal StringSignalDecodeSupportMenu() : base("signal Decode Support")
    {
        LibcStrsignal = this.Config<bool>("LIBC_STRSIGNAL")
            .Prompt("Enable strsignal")
            .Default(true)
            .Help("strsignal() is useful because it decodes signal number values into\nhuman readable strings.  But it can also require additional memory.\nIf this option is not selected, strsignal() will still exist in the\nbuild but it will not decode signal number values to specific string\nequivalents, but a generic string 'Signal X' will be returned for the\nvalid signal number value and 'Real-time Signal X' will be returned\nfor the valid real-time signal number value.");

        if (LibcStrsignal.Value)
        {
            LibcStrsignalShort = this.Config<bool>("LIBC_STRSIGNAL_SHORT")
                .Prompt("Use short message string descriptions in strsignal()")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("If this option is selected, then strsignal() will use a symbolic value\nstring equivalent to the signal number when signal value is decoded.\nFor example, the signal value for SIGTRAP will produce the string\n\"Trace/breakpoint trap\" if LIBC_STRSIGNAL_SHORT is not defined but the\nstring \"SIGTRAP\" if LIBC_STRSIGNAL_SHORT is defined.");
        }
    }
}
