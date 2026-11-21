using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Syslog;

internal sealed class SyslogMenu : Menu
{
    public SyslogSystemLoggingMenu SystemLogging { get; private set; } = null!;

    internal SyslogMenu()
    {
        SystemLogging = this.Add(new SyslogSystemLoggingMenu());
    }
}

internal sealed class SyslogSystemLoggingMenu : Menu
{
    public enum SystemLogging { Syslog, ArchSyslog, SyslogToSchedNote, SyslogNone }
    public Choice<SystemLogging> SelectedSystemLogging { get; private set; } = null!;
    public Config<bool> SyslogChardev { get; private set; } = null!;
    public Config<Hex> SyslogDefaultMask { get; private set; } = null!;
    public Config<bool> SyslogCrlf { get; private set; } = null!;
    public Config<int> SyslogMaxChannels { get; private set; } = null!;
    public Config<bool> Ramlog { get; private set; } = null!;
    public Config<bool> RamlogNonblocking { get; private set; } = null!;
    public Config<int> RamlogPollthreshold { get; private set; } = null!;
    public Config<bool> SyslogBuffer { get; private set; } = null!;
    public Config<int> SyslogBufsize { get; private set; } = null!;
    public Config<bool> SyslogIntbuffer { get; private set; } = null!;
    public Config<int> SyslogIntbufsize { get; private set; } = null!;
    public Config<bool> SyslogRfc5424 { get; private set; } = null!;
    public Config<bool> SyslogRfc5424Hostname { get; private set; } = null!;
    public Config<bool> SyslogRfc5424Timequality { get; private set; } = null!;
    public Config<bool> SyslogTimestampMs { get; private set; } = null!;
    public Config<bool> SyslogTimestampRealtime { get; private set; } = null!;
    public Config<bool> SyslogTimestampFormatted { get; private set; } = null!;
    public Config<bool> SyslogTimestampLocaltime { get; private set; } = null!;
    public Config<string> SyslogTimestampFormat { get; private set; } = null!;
    public Config<bool> SyslogTimestampFormatMicrosecond { get; private set; } = null!;
    public Config<int> SyslogTimestampBuffer { get; private set; } = null!;
    public Config<bool> SyslogPriority { get; private set; } = null!;
    public Config<bool> SyslogPrefix { get; private set; } = null!;
    public Config<string> SyslogPrefixString { get; private set; } = null!;
    public Config<bool> SyslogColorOutput { get; private set; } = null!;
    public Config<bool> SyslogTimestamp { get; private set; } = null!;
    public Config<bool> SyslogProcessName { get; private set; } = null!;
    public Config<bool> SyslogProcessid { get; private set; } = null!;
    public Config<string> SyslogDevpath { get; private set; } = null!;
    public Config<bool> SyslogChar { get; private set; } = null!;
    public Config<bool> RamlogSyslog { get; private set; } = null!;
    public Config<bool> SyslogRpmsg { get; private set; } = null!;
    public Config<bool> SyslogCdcacm { get; private set; } = null!;
    public Config<int> SyslogCdcacmMinor { get; private set; } = null!;
    public Config<bool> SyslogStream { get; private set; } = null!;
    public Config<bool> SyslogConsole { get; private set; } = null!;
    public Config<bool> SyslogDefault { get; private set; } = null!;
    public Config<string> RamlogBufferSection { get; private set; } = null!;
    public Config<int> RamlogBufsize { get; private set; } = null!;
    public Config<string> SyslogRpmsgServerName { get; private set; } = null!;
    public Config<int> SyslogRpmsgWorkDelay { get; private set; } = null!;
    public Config<bool> SyslogRpmsgChardev { get; private set; } = null!;
    public Config<bool> SyslogRpmsgServer { get; private set; } = null!;
    public Config<bool> SyslogRpmsgServerChardev { get; private set; } = null!;
    public Config<bool> SyslogFile { get; private set; } = null!;
    public Config<bool> SyslogFileSeparate { get; private set; } = null!;
    public Config<int> SyslogFileRotations { get; private set; } = null!;
    public Config<int> SyslogFileSizeLimit { get; private set; } = null!;
    public Config<bool> ConsoleSyslog { get; private set; } = null!;
    public Config<bool> SyslogIoctl { get; private set; } = null!;
    public Config<bool> SyslogRegister { get; private set; } = null!;

    internal SyslogSystemLoggingMenu() : base("System Logging")
    {
        SelectedSystemLogging = this.Choice<SystemLogging>(choice =>
        {
            choice.Prompt("System logging");
            choice.Default(SystemLogging.Syslog);

            choice.Option(SystemLogging.Syslog, "SYSLOG", "Enable system logging")
                .Help("Enables the SYSLOG interface.");

            choice.Option(SystemLogging.ArchSyslog, "ARCH_SYSLOG", "Architecture-specific SYSLOG support")
                .Help("Architecture-specific SYSLOG support");

            if (Symbols.SchedInstrumentationDump.Value)
            {
                choice.Option(SystemLogging.SyslogToSchedNote, "SYSLOG_TO_SCHED_NOTE", "SYSLOG redirected to sched_note")
                    .Help("If this option is enabled, syslog will be redirected to sched_note,\nIt uses the sched_note_printf macro to replace syslog");
            }

            choice.Option(SystemLogging.SyslogNone, "SYSLOG_NONE", "Disable system logging")
                .Help("System logging is disabled and all calls to syslog() are replaced with\nan empty function. This option can be useful for small systems when we don't\nhave any logging support, so we can get rid of unused logic.\nThis way the final image also won't contain the strings that are present\nin syslog().");
        });

        SyslogChardev = this.Config<bool>("SYSLOG_CHARDEV")
            .Prompt("SYSLOG character device")
            .Default(false)
            .Help("Enables support for a simple character driver at /dev/log whose\nwrite() method will transfer data to the SYSLOG device.  This can be\nuseful if, for example, you want to redirect the output of a program\nto the SYSLOG.\n\nNOTE that unlike other syslog output, this data is unformatted raw\nbyte output with no time-stamping or any other SYSLOG features\nsupported.");

        SyslogDefaultMask = this.Config<Hex>("SYSLOG_DEFAULT_MASK")
            .Prompt("syslog mask default value")
            .Default(static () => RuleValue.From("0xff"));

        if (SelectedSystemLogging.Is(SystemLogging.Syslog))
        {
            this.Comment("SYSLOG options");

            SyslogCrlf = this.Config<bool>("SYSLOG_CRLF")
                .Prompt("Syslog convert LF to CRLF")
                .Default(true)
                .Help("Prepend a carriage return before every linefeed that goes into the\nsyslog.");

            SyslogMaxChannels = this.Config<int>("SYSLOG_MAX_CHANNELS")
                .Prompt("Maximum SYSLOG channels")
                .Default(1)
                .Help("Maximum number of supported SYSLOG channels.");

            Ramlog = this.Config<bool>("RAMLOG")
                .Prompt("RAM log device support")
                .Default(false)
                .Help("This is a driver that was intended to support debugging output,\naka syslogging, when the normal serial output is not available.\nFor example, if you are using a telnet or USB serial console,\nthe debug output will get lost.  However, the RAMLOG device should\nbe usable even if system logging is disabled.\n\nThis driver is similar to a pipe in that it saves the debugging\noutput in a FIFO in RAM.  It differs from a pipe in numerous\ndetails as needed to support logging.");

            if (Ramlog.Value)
            {
                RamlogNonblocking = this.Config<bool>("RAMLOG_NONBLOCKING")
                    .Prompt("RAMLOG non-block reads")
                    .Default(true)
                    .Help("Reading from the RAMLOG will never block if the RAMLOG is empty.  If the RAMLOG\nis empty, then zero is returned (usually interpreted as end-of-file).");

                RamlogPollthreshold = this.Config<int>("RAMLOG_POLLTHRESHOLD")
                    .Prompt("The threshold value of circular buffer to notify poll waiters")
                    .Default(1)
                    .Help("When the length of circular buffer exceeds the threshold value, the poll() will\nreturn POLLIN to all poll waiters.");
            }

            SyslogBuffer = this.Config<bool>("SYSLOG_BUFFER")
                .Prompt("Use buffered output")
                .Default(false)
                .Help("Enables an buffering logic that will be used to serialize debug\noutput from concurrent tasks. This enables allocation of one buffer\nper thread, each of size CONFIG_IOB_BUFSIZE.\n\nThe use of SYSLOG buffering is optional.  If not enabled, however,\nthen the output from multiple tasks that attempt to generate SYSLOG\noutput may be interleaved and difficult to read.");

            if (SyslogBuffer.Value)
            {
                SyslogBufsize = this.Config<int>("SYSLOG_BUFSIZE")
                    .Prompt("Syslog buffer size")
                    .Default(64)
                    .Help("The size of the syslog buffer in bytes.");
            }

            SyslogIntbuffer = this.Config<bool>("SYSLOG_INTBUFFER")
                .Prompt("Use interrupt buffer")
                .Default(false)
                .Help("Enables an interrupt buffer that will be used to serialize debug\noutput from interrupt handlers.");

            if (SyslogIntbuffer.Value)
            {
                SyslogIntbufsize = this.Config<int>("SYSLOG_INTBUFSIZE")
                    .Prompt("Interrupt buffer size")
                    .Default(512)
                    .Help("The size of the interrupt buffer in bytes.");
            }

            this.Comment("Formatting options");

            SyslogRfc5424 = this.Config<bool>("SYSLOG_RFC5424")
                .Prompt("Standard syslog format (RFC 5424)")
                .Default(false)
                .Help("Forces syslog logs to follow the RFC 5424 (syslog protocol) standard.\nThis allows for structured data elements, standard severity levels,\nstandard facilities, standard timestamps and other features that allow\nsyslogs to be compatible with other open source programs (such as\nlogging servers).");

            if (SyslogRfc5424.Value)
            {
                this.Comment("RFC5424 options");

                SyslogRfc5424Hostname = this.Config<bool>("SYSLOG_RFC5424_HOSTNAME")
                    .Prompt("Enable hostname field")
                    .Default(false)
                    .Help("Adds the HOSTNAME field to the RFC 5424 compatible syslog output.");

                if (Symbols.SyslogTimestamp.Value)
                {
                    SyslogRfc5424Timequality = this.Config<bool>("SYSLOG_RFC5424_TIMEQUALITY")
                        .Prompt("timeQuality structured data")
                        .Default(false)
                        .Help("Enables the RFC 5424 'timeQuality' structured data element, which describes the\nquality of the timestamp sent.");
                }
            }

            if (!SyslogRfc5424.Value)
            {
                this.Comment("Regular syslog formatting options");

                if (Symbols.SyslogTimestamp.Value)
                {
                    SyslogTimestampMs = this.Config<bool>("SYSLOG_TIMESTAMP_MS")
                        .Prompt("Use milliseconds for syslog timestamp")
                        .Default(false)
                        .Help("Use milliseconds for timestamp.  By default,\nmicrosecond will be used.");
                }

                if (Symbols.SyslogTimestamp.Value)
                {
                    SyslogTimestampRealtime = this.Config<bool>("SYSLOG_TIMESTAMP_REALTIME")
                        .Prompt("Use wall-clock for syslog timestamp")
                        .Default(false)
                        .Help("Use wall-clock (CLOCK_REALTIME) for timestamp.  By default,\nCLOCK_MONOTONIC will be used.");
                }

                if (SyslogTimestampRealtime.Value)
                {
                    SyslogTimestampFormatted = this.Config<bool>("SYSLOG_TIMESTAMP_FORMATTED")
                        .Prompt("Formatted syslog time")
                        .Default(false)
                        .Help("Syslog timestamp will be formatted according to the\nSYSLOG_TIMESTAMP_FORMAT format string.");
                }

                if (SyslogTimestampFormatted.Value)
                {
                    SyslogTimestampLocaltime = this.Config<bool>("SYSLOG_TIMESTAMP_LOCALTIME")
                        .Prompt("Use local-time timestamp")
                        .Default(false)
                        .Help("If selected local time will be used for the timestamps.\nElse, timestamps will be in UTC.");
                }

                if (SyslogTimestampFormatted.Value)
                {
                    SyslogTimestampFormat = this.Config<string>("SYSLOG_TIMESTAMP_FORMAT")
                        .Prompt("Time format")
                        .Default("%d/%m/%y %H:%M:%S")
                        .Help("Formatter string for syslog timestamp printing.\nUses the standard \"strftime\" format specifiers.");
                }

                SyslogTimestampFormatMicrosecond = this.Config<bool>("SYSLOG_TIMESTAMP_FORMAT_MICROSECOND")
                    .Prompt("Append microseconds after seconds")
                    .Default(true, when: static () => Symbols.SyslogTimestampFormat.Raw == RuleValue.From("%d/%m/%y %H:%M:%S"))
                    .Help("Append microseconds after seconds in syslog timestamp.\nSuggest SYSLOG_TIMESTAMP_FORMAT end with %S.");

                if (SyslogTimestampFormatted.Value)
                {
                    SyslogTimestampBuffer = this.Config<int>("SYSLOG_TIMESTAMP_BUFFER")
                        .Prompt("Formatted timestamp buffer size")
                        .Default(64)
                        .Help("Buffer size to store syslog formatted timestamps.");
                }

                SyslogPriority = this.Config<bool>("SYSLOG_PRIORITY")
                    .Prompt("Prepend priority to syslog message")
                    .Default(false)
                    .Help("Prepend log priority (severity) to syslog message.");

                SyslogPrefix = this.Config<bool>("SYSLOG_PREFIX")
                    .Prompt("Prepend prefix to syslog message")
                    .Default(false)
                    .Help("Prepend prefix to syslog message.");

                if (SyslogPrefix.Value)
                {
                    SyslogPrefixString = this.Config<string>("SYSLOG_PREFIX_STRING")
                        .Prompt("Prefix string")
                        .Help("The prefix string to be prepend.");
                }

                SyslogColorOutput = this.Config<bool>("SYSLOG_COLOR_OUTPUT")
                    .Prompt("Colored syslog output")
                    .Default(false)
                    .Help("Enables colored output in syslog, according to message priority.");
            }

            SyslogTimestamp = this.Config<bool>("SYSLOG_TIMESTAMP")
                .Prompt("Timestamp in syslog message")
                .Default(false)
                .Help("Prepend timestamp to syslog message, or include the TIMESTAMP field for\nRFC 5424.");

            if (Symbols.TaskNameSize.Raw > RuleValue.From("0"))
            {
                SyslogProcessName = this.Config<bool>("SYSLOG_PROCESS_NAME")
                    .Prompt("Prepend process name to syslog message")
                    .Default(false)
                    .Help("Prepend Process name to syslog message.");
            }

            SyslogProcessid = this.Config<bool>("SYSLOG_PROCESSID")
                .Prompt("Prepend process ID to syslog message")
                .Default(false)
                .Help("Prepend Process ID to syslog message.");

            this.Comment("SYSLOG channels");

            SyslogDevpath = this.Config<string>("SYSLOG_DEVPATH")
                .Prompt("System log device")
                .Default("/dev/kmsg", when: static () => Symbols.RamlogSyslog.Value)
                .Default("/dev/ttyS1", when: static () => !Symbols.RamlogSyslog.Value)
                .Help("The full path to the system logging device.  For the RAMLOG SYSLOG device,\nthis is normally \"/dev/kmsg\".  For character SYSLOG devices, it should be\nsome other existing character device (or file) supported by the configuration\n(such as \"/dev/ttyS1\")/");

            if (!SelectedSystemLogging.Is(SystemLogging.ArchSyslog))
            {
                SyslogChar = this.Config<bool>("SYSLOG_CHAR")
                    .Prompt("Log to a character device")
                    .Default(false)
                    .Help("Enable the generic character device for the SYSLOG. The full path to the\nSYSLOG device is provided by SYSLOG_DEVPATH. A valid character device (or\nfile) must exist at this path.  It will by opened by syslog_initialize.");
                if (Symbols.SyslogChar.Value)
                {
                    Symbols.SyslogRegister.Value = true;
                }

                if (Ramlog.Value)
                {
                    RamlogSyslog = this.Config<bool>("RAMLOG_SYSLOG")
                        .Prompt("Use RAMLOG for SYSLOG")
                        .Default(false)
                        .Help("Use the RAM logging device for the syslogging interface.  If this\nfeature is enabled (along with SYSLOG), then all debug output (only)\nwill be re-directed to the circular buffer in RAM.  This RAM log can\nbe viewed from NSH using the 'dmesg' command.");
                }

                if (Symbols.Rpmsg.Value)
                {
                    if (Symbols.SchedWorkqueue.Value)
                    {
                        SyslogRpmsg = this.Config<bool>("SYSLOG_RPMSG")
                            .Prompt("Log to RPMSG")
                            .Default(false)
                            .Help("Use the RPMSG as a SYSLOG output device, send message to remote proc.");
                    }
                }

                if (Symbols.Cdcacm.Value)
                {
                    SyslogCdcacm = this.Config<bool>("SYSLOG_CDCACM")
                        .Prompt("Log to CDCACM")
                        .Default(false)
                        .Help("Use the CDCACM as a SYSLOG output device, send message to remote proc.");
                }

                if (SyslogCdcacm.Value)
                {
                    SyslogCdcacmMinor = this.Config<int>("SYSLOG_CDCACM_MINOR")
                        .Prompt("The syslog CDCACM minor number")
                        .Default(0)
                        .Help("If there are more than one CDCACM devices, then a device minor number\nmay also need to be provided. Default: 0");
                }

                SyslogStream = this.Config<bool>("SYSLOG_STREAM")
                    .Prompt("Log to stream")
                    .Default(false)
                    .Help("Enables support to use stream as syslog backend, such as block out stream.\nIt is recommended to implement the backend stream in a way that syslog\nworks in interrupt context.");

                if (Symbols.DevConsole.Value)
                {
                    SyslogConsole = this.Config<bool>("SYSLOG_CONSOLE")
                        .Prompt("Log to /dev/console")
                        .Default(() => !Symbols.ArchLowputc.Value && !SyslogChar.Value && !RamlogSyslog.Value && !SyslogRpmsg.Value && !Symbols.SyslogRtt.Value && !SyslogCdcacm.Value)
                        .Help("Use the system console as a SYSLOG output device.");
                    if (Symbols.SyslogConsole.Value)
                    {
                        Symbols.SyslogRegister.Value = true;
                    }
                }

                SyslogDefault = this.Config<bool>("SYSLOG_DEFAULT")
                    .Prompt("Default SYSLOG device")
                    .Default(() => Symbols.ArchLowputc.Value && !SyslogChar.Value && !RamlogSyslog.Value && !SyslogRpmsg.Value && !Symbols.SyslogRtt.Value && !SyslogCdcacm.Value && !SyslogConsole.Value)
                    .Help("syslog() interfaces will be present, but all output will go to the\nup_putc(ARCH_LOWPUTC == y) or bit-bucket(ARCH_LOWPUTC == n).");
            }

            if (RamlogSyslog.Value)
            {
                RamlogBufferSection = this.Config<string>("RAMLOG_BUFFER_SECTION")
                    .Prompt("The section where ramlog buffer is located")
                    .Help("The section where ramlog buffer is located.\nThe section shall not be initialized on system boot.");

                RamlogBufsize = this.Config<int>("RAMLOG_BUFSIZE")
                    .Prompt("RAMLOG buffer size")
                    .Default(1024)
                    .Help("Size of the console RAM log.  Default: 1024");
            }

            if (SyslogRpmsg.Value)
            {
                SyslogRpmsgServerName = this.Config<string>("SYSLOG_RPMSG_SERVER_NAME")
                    .Prompt("The name of Syslog RPMSG Server")
                    .Help("The proc name of RPMSG server. Client sends message to\nspecified name of remote proc.");

                SyslogRpmsgWorkDelay = this.Config<int>("SYSLOG_RPMSG_WORK_DELAY")
                    .Prompt("SYSLOG RPMSG work delay(ms)")
                    .Default(100);

                SyslogRpmsgChardev = this.Config<bool>("SYSLOG_RPMSG_CHARDEV")
                    .Prompt("SYSLOG RPMSG character device")
                    .Default(static () => Symbols.SyslogRpmsgWorkDelay.Raw != RuleValue.From("0"));
            }

            if (Symbols.Rpmsg.Value)
            {
                SyslogRpmsgServer = this.Config<bool>("SYSLOG_RPMSG_SERVER")
                    .Prompt("Enable RPMSG server for SYSLOG")
                    .Default(false)
                    .Help("Use RPMSG to receive message from remote proc.");
            }

            SyslogRpmsgServerChardev = this.Config<bool>("SYSLOG_RPMSG_SERVER_CHARDEV")
                .Prompt("SYSLOG RPMSG server character device")
                .Default(false);

            SyslogFile = this.Config<bool>("SYSLOG_FILE", isMenu: true)
                .Prompt("Syslog file output")
                .Default(false)
                .Help("Build in support to use a file to collect SYSLOG output.  File SYSLOG\nchannels differ from other SYSLOG channels in that they cannot be\nestablished until after fully booting and mounting the target file\nsystem.  The function syslog_file_channel() would need to be called\nfrom board-specific bring-up logic AFTER mounting the file system\ncontaining 'devpath'.\n\nNOTE interrupt level SYSLOG output will be lost in this case unless\nthe interrupt buffer is used.");
            if (Symbols.SyslogFile.Value)
            {
                Symbols.SyslogRegister.Value = true;
            }

            if (SyslogFile.Value)
            {
                SyslogFileSeparate = this.Config<bool>("SYSLOG_FILE_SEPARATE")
                    .Prompt("Log file separation")
                    .Default(false)
                    .Help("If enabled, every time the file logger is re-attached, a separator\nwill be printed in the file.\n\nThis can be useful to easily distinguish between log entries that\nbelong to different log sessions (e.g. system reboot), and to\nindicate that between the separated lines there may be more logs\nthat were lost.");

                SyslogFileRotations = this.Config<int>("SYSLOG_FILE_ROTATIONS")
                    .Prompt("Log file rotations")
                    .Default(0)
                    .Help("If enabled (set to a non-zero number), the log file size will be\nchecked before opening. If it is larger than the specified limit\nit will be \"rotated\", i.e. the old file will be kept as a backup,\nand a new empty file will be created.\n\nThe number of rotations specifies the number of old log files to\nkeep.\n\nThis option is useful to ensure that log files do not get\nhuge after prolonged periods of system operation.");

                if (Symbols.SyslogFileRotations.Raw > RuleValue.From("0"))
                {
                    SyslogFileSizeLimit = this.Config<int>("SYSLOG_FILE_SIZE_LIMIT")
                        .Prompt("Log file size limit")
                        .Default(524288)
                        .Help("File size limit when the log is rotated automatically.\nIf a log file is found larger than this limit, it will\nbe rotated.");
                }
            }

            if (Symbols.DevConsole.Value && !SyslogConsole.Value)
            {
                ConsoleSyslog = this.Config<bool>("CONSOLE_SYSLOG")
                    .Prompt("Use SYSLOG for /dev/console")
                    .Default(false)
                    .Help("Use the syslog logging device as a system console. If this feature is\nenabled (along with DEV_CONSOLE), then all console output will be\nre-directed to syslog output (syslog_write). This is useful, for\nexample, if the only console is a Telnet console.  Then in that case,\nconsole output from non-Telnet threads will go to the syslog output.");
            }

            SyslogIoctl = this.Config<bool>("SYSLOG_IOCTL")
                .Prompt("SYSLOG IOCTL support")
                .Default(false)
                .Help("Enables support for the SYSLOG IOCTL command.  This command is used\nto control the behavior of the SYSLOG device. Currently, the supported\ncommands are SYSLOGIOC_SETFILTER/SYSLOGIOC_GETCHANNELS, which can be\nused to set the enable status of different channels");

            SyslogRegister = this.Config<bool>("SYSLOG_REGISTER")
                .Prompt("Register syslog channel support")
                .Help("This option will support register the syslog channel dynamically.");
        }
    }
}
