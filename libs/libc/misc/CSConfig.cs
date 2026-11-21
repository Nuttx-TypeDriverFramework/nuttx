using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Misc;

internal sealed class MiscMenu : Menu
{
    public enum SelectMemfdImplementation { Shmfs, Tmpfs, Error }
    public Config<bool> LibcCrc64Fast { get; private set; } = null!;
    public Config<bool> LibcCrc32Slow { get; private set; } = null!;
    public Config<bool> LibcKbdcodec { get; private set; } = null!;
    public Config<bool> LibcSlcdcodec { get; private set; } = null!;
    public Config<bool> LibcEnvpath { get; private set; } = null!;
    public Config<bool> Fdsan { get; private set; } = null!;
    public Config<bool> Fdcheck { get; private set; } = null!;
    public Config<string> LibcFtokVfsPath { get; private set; } = null!;
    public Config<bool> LibcUnameDisableTimestamp { get; private set; } = null!;
    public Choice<SelectMemfdImplementation> SelectedSelectMemfdImplementation { get; private set; } = null!;
    public Config<string> LibcMemFdVfsPath { get; private set; } = null!;
    public Config<bool> LibcTempbuffer { get; private set; } = null!;
    public Config<int> LibcMaxTempbuffer { get; private set; } = null!;
    public Config<bool> LibcTempbufferMalloc { get; private set; } = null!;
    public Config<int> LibcBacktraceBuffsize { get; private set; } = null!;
    public Config<int> LibcBacktraceDepth { get; private set; } = null!;
    public Config<int> LibcMutexBacktrace { get; private set; } = null!;
    public Config<int> LibcMutexBacktraceSkip { get; private set; } = null!;

    internal MiscMenu()
    {
        this.Comment("Non-standard Library Support");

        LibcCrc64Fast = this.Config<bool>("LIBC_CRC64_FAST")
            .Prompt("Fast CRC64")
            .Default(false)
            .Help("Enable the CRC64 lookup table to compute the CRC64 faster.");

        LibcCrc32Slow = this.Config<bool>("LIBC_CRC32_SLOW")
            .Prompt("CRC32 not use table to decrease rodata size")
            .Default(false)
            .Help("Optional disable the CRC32 lookup table to decrease rodata usage.");

        LibcKbdcodec = this.Config<bool>("LIBC_KBDCODEC")
            .Prompt("Keyboard CODEC")
            .Default(false)
            .Help("In NuttX, a keyboard/keypad driver is simply a character driver that\nmay have an (optional) encoding/decoding layer on the data returned\nby the character driver. A keyboard may return simple text data\n(alphabetic, numeric, and punctuation) or control characters\n(enter, control-C, etc.).  However, in addition, most keyboards\nsupport actions that cannot be represented as text data. Such\nactions include things like cursor controls (home, up arrow,\npage down, etc.), editing functions (insert, delete, etc.), volume\ncontrols, (mute, volume up, etc.) and other special functions.\nSome special encoding may be required to multiplex these two classes\nof data.\n\nThis option enables the functions that implement the encoding and\ndecoding of keyboard data.  These are the interfaces prototyped in\ninclude/nuttx/input/kbd_codec.h.  While not correctly a part of\nthe C library, it is included here because the decoding side of this\ninterface must be accessible by end user programs.");

        LibcSlcdcodec = this.Config<bool>("LIBC_SLCDCODEC")
            .Prompt("Segment LCD CODEC")
            .Default(false)
            .Help("In NuttX, a character-oriented, segment LCD (SLCD) driver is simply\na character device that may have an (optional) encoding/decoding\nlayer on the data provided to the SLCD driver.  The application may\nprovide simple text data (alphabetic, numeric, and punctuation) or\ncontrol characters (enter, control-C, etc.).  However, in addition,\nmost SLCDs support actions that cannot be represented as text data.\nSuch actions include things like cursor controls (home, up arrow,\npage down, etc.) and other special functions (e.g., blinking).  Some\nspecial encoding may be required to multiplex these two classes of\ndata.\n\nThis option enables the functions that implement the encoding and\ndecoding of SLCD data.  These are the interfaces prototyped in\ninclude/nuttx/lcd/slcd_codec.h.  While not correctly a part of the C\nlibrary, it is included here because the encoding side of this\ninterface must be accessible by end user programs.");

        if (!Symbols.DisableEnviron.Value)
        {
            LibcEnvpath = this.Config<bool>("LIBC_ENVPATH")
                .Prompt("Support PATH Environment Variable")
                .Default(false)
                .Help("Use the contents of the common environment variable to locate executable\nor library files.  Default: n");
        }

        Fdsan = this.Config<bool>("FDSAN")
            .Prompt("Enable Fdsan")
            .Default(false)
            .Help("Enable the fdsan support");

        if (Symbols.LibcOpenMax.Raw <= RuleValue.From("256"))
        {
            Fdcheck = this.Config<bool>("FDCHECK")
                .Prompt("Enable fdcheck")
                .Default(false)
                .Help("Enable the fdcheck support");
        }

        LibcFtokVfsPath = this.Config<string>("LIBC_FTOK_VFS_PATH")
            .Prompt("Relative path to ftok storage")
            .Default("/var/ftok")
            .Help("The relative path to where ftok will exist in the root namespace.");

        LibcUnameDisableTimestamp = this.Config<bool>("LIBC_UNAME_DISABLE_TIMESTAMP")
            .Prompt("Disable uname timestamp support")
            .Default(false)
            .Help("Currently uname command will print the timestamp\nwhen the binary was built, and it generates an issue\nbecause two identical built binaries will have different\nhashes/CRC.");

        SelectedSelectMemfdImplementation = this.Choice<SelectMemfdImplementation>(choice =>
        {
            choice.Prompt("Select memfd implementation");

            if (Symbols.FsShmfs.Value)
            {
                choice.Option(SelectMemfdImplementation.Shmfs, "LIBC_MEMFD_SHMFS", "memfd base on shmfs");
            }

            if (Symbols.FsTmpfs.Value)
            {
                choice.Option(SelectMemfdImplementation.Tmpfs, "LIBC_MEMFD_TMPFS", "memfd base on tmpfs");
            }

            choice.Option(SelectMemfdImplementation.Error, "LIBC_MEMFD_ERROR", "memfd return error");
        });

        if (!SelectedSelectMemfdImplementation.Is(SelectMemfdImplementation.Error))
        {
            LibcMemFdVfsPath = this.Config<string>("LIBC_MEM_FD_VFS_PATH")
                .Prompt("Relative path to memfd storage")
                .Default("memfd")
                .Help("The relative path to where memfd will exist in the tmpfs namespace.");
        }

        LibcTempbuffer = this.Config<bool>("LIBC_TEMPBUFFER")
            .Prompt("Enable global temp buffer")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Enable this option to enable the global temp buffer, otherwise use stack variables via alloca().\nIf the current platform does not require a large TEMP_MAX_SIZE size support and toolchain supports alloca(),\nwe could turn off this option to improve performance.");

        if (LibcTempbuffer.Value)
        {
            LibcMaxTempbuffer = this.Config<int>("LIBC_MAX_TEMPBUFFER")
                .Prompt("Maximum size of a temporary file temp buffer array")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Default(2)
                .Help("This value is the maximum size of the buffer that will hold the full line.");

            LibcTempbufferMalloc = this.Config<bool>("LIBC_TEMPBUFFER_MALLOC")
                .Prompt("Enable malloc tempbuffer")
                .Default(true)
                .Help("Enable malloc temp buffer from the heap when tempbuffer is insufficient.");
        }

        if (Symbols.SchedBacktrace.Value)
        {
            LibcBacktraceBuffsize = this.Config<int>("LIBC_BACKTRACE_BUFFSIZE")
                .Prompt("The size of backtrace record buffer")
                .Default(0)
                .Help("The size of the backtrace buffer.");
        }

        if (Symbols.LibcBacktraceBuffsize.Raw > RuleValue.From("0"))
        {
            LibcBacktraceDepth = this.Config<int>("LIBC_BACKTRACE_DEPTH")
                .Prompt("The depth of backtrace")
                .Default(8)
                .Help("The depth of the backtrace buffer.");
        }

        LibcMutexBacktrace = this.Config<int>("LIBC_MUTEX_BACKTRACE")
            .Prompt("The depth of mutex backtrace")
            .Default(0)
            .Help("Config the depth of backtrace, dumping the backtrace of thread which\nlast acquired the mutex. Disable mutex backtrace by 0.");

        if (Symbols.LibcMutexBacktrace.Raw > RuleValue.From("0"))
        {
            LibcMutexBacktraceSkip = this.Config<int>("LIBC_MUTEX_BACKTRACE_SKIP")
                .Prompt("Number of initial addresses to skip in mutex backtrace")
                .Default(2)
                .Help("Configure how many initial addresses to skip when dumping mutex backtraces.\nWhen generating a backtrace, the first skip addresses will be skipped.");
        }
    }
}
