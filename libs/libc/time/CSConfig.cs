using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Libs.Libc.Time;

internal sealed class TimeMenu : Menu
{
    public TimeTimeZoneSupportMenu TimeZoneSupport { get; private set; } = null!;

    internal TimeMenu()
    {
        TimeZoneSupport = this.Add(new TimeTimeZoneSupportMenu());
    }
}

internal sealed class TimeTimeZoneSupportMenu : Menu
{
    public Config<bool> LibcStrftimeCStandardFormats { get; private set; } = null!;
    public Config<bool> LibcStrftimePosixFormats { get; private set; } = null!;
    public Config<bool> LibcStrftimeNonstandardFormats { get; private set; } = null!;
    public Config<bool> LibcLocaltime { get; private set; } = null!;
    public Config<int> LibcTzMaxTimes { get; private set; } = null!;
    public Config<int> LibcTzMaxTypes { get; private set; } = null!;
    public Config<string> LibcTzdir { get; private set; } = null!;
    public Config<bool> LibcZoneinfo { get; private set; } = null!;
    public Config<bool> LibcZoneinfoRomfs { get; private set; } = null!;

    internal TimeTimeZoneSupportMenu() : base("Time/Time Zone Support")
    {
        LibcStrftimeCStandardFormats = this.Config<bool>("LIBC_STRFTIME_C_STANDARD_FORMATS")
            .Prompt("strftime ISO C conversion specifiers")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Enable ISO C strftime conversion specifiers that are not part of\nthe small always-enabled subset.  Disabling this option\nremoves support for %A, %B, %I, %j, %p, %U, %w, %W, %x, %X, and\n%y.  The always-enabled subset is %a, %b/%h, %d, %H, %m, %M,\n%S, %Y, and %%.\n\nDisabling this option makes strftime smaller, but the implementation\nno longer supports all conversion specifiers required by ISO C.");

        if (LibcStrftimeCStandardFormats.Value)
        {
            LibcStrftimePosixFormats = this.Config<bool>("LIBC_STRFTIME_POSIX_FORMATS")
                .Prompt("strftime POSIX conversion specifiers")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("Enable POSIX strftime conversion specifiers beyond ISO C that are\nimplemented by NuttX.  Disabling this option removes support for\n%C, %e, %F, %g, %G, %n, %r, %R, %t, %T, %u, %V, and %z.\nEnabling this option also enables the ISO C conversion specifiers.\n\nNote that %h is kept in the always-enabled subset as an alias for\n%b because it shares the same implementation.  Some POSIX\nspecifiers may be controlled by other options.");
        }

        LibcStrftimeNonstandardFormats = this.Config<bool>("LIBC_STRFTIME_NONSTANDARD_FORMATS")
            .Prompt("strftime non-standard conversion specifiers")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Enable NuttX/GNU-style strftime conversion specifiers that are not\nrequired by ISO C or POSIX.  Disabling this option removes support\nfor %k, %l, %P, and %s.");

        if (!Symbols.DisableEnviron.Value)
        {
            LibcLocaltime = this.Config<bool>("LIBC_LOCALTIME")
                .Prompt("localtime API call support")
                .Default(static () => RuleValue.From("n"))
                .Help("localtime API call support\n\nLogic currently depends on file system support with, at a minimum, these\nfiles in the zoneinfo directory:  GMT and posixrules.  An additional\ntimezone file is required for any additional, local time zone(s) and the\nenvironment variable TZ must be set to the name of that timezone file\nwhen tzset() is called.\n\nSee https://www.iana.org/time-zones .  See also libs/libc/zoneinfo\nwhich provides a framework for incorporating the TZ database into a\nNuttX build.");
        }

        if (LibcLocaltime.Value)
        {
            LibcTzMaxTimes = this.Config<int>("LIBC_TZ_MAX_TIMES")
                .Prompt("Maximum number of times in timezone")
                .Default(370)
                .Help("Timezone files with more than this number of times will not be used\n(timecnt).\n\nWarning: Some files in IANA TZ database include many times.  The current\nposixrules file, for example, has timecnt = 236.  The value of\nTX_MAX_ITMES in the tzfile.h header file on my Linux system is 370, the\ndefault used here.  You may want to reduce this value for a smaller\nfootprint.");

            LibcTzMaxTypes = this.Config<int>("LIBC_TZ_MAX_TYPES")
                .Prompt("Maximum number of TZ types")
                .Default(20)
                .Help("Maximum number of local time types.  You may want to reduce this value\nfor a smaller footprint.");

            LibcTzdir = this.Config<string>("LIBC_TZDIR")
                .Prompt("zoneinfo directory path")
                .Default("/etc/zoneinfo")
                .Help("This is the full path to the location where the TZ database is expected\nto be found.");

            LibcZoneinfo = this.Config<bool>("LIBC_ZONEINFO")
                .Prompt("TZ database")
                .Default(false)
                .Help("Download and build the TZ/Olson database.");

            if (LibcZoneinfo.Value)
            {
                if (Symbols.FsRomfs.Value)
                {
                    LibcZoneinfoRomfs = this.Config<bool>("LIBC_ZONEINFO_ROMFS")
                        .Prompt("Build ROMFS filesystem")
                        .Default(false)
                        .Help("Build a mountable ROMFS filesystem containing the TZ/Olson database");
                }
            }
        }
    }
}
