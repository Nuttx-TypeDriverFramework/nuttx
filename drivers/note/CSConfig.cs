using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Note;

internal sealed class NoteMenu : Menu
{
    public Config<bool> DriversNote { get; private set; } = null!;
    public Config<int> DriversNoteMax { get; private set; } = null!;
    public Config<int> DriversNoteTasknameBufsize { get; private set; } = null!;
    public Config<bool> DriversNotectl { get; private set; } = null!;
    public Config<bool> DriversNoteram { get; private set; } = null!;
    public Config<int> DriversNoteramBufsize { get; private set; } = null!;
    public Config<string> DriversNoteramSection { get; private set; } = null!;
    public Config<bool> DriversNoteramDefaultNooverwrite { get; private set; } = null!;
    public Config<bool> DriversNoteramCrashDump { get; private set; } = null!;
    public Config<bool> DriversNoteStripFormat { get; private set; } = null!;
    public Config<bool> DriversNotelowerout { get; private set; } = null!;
    public Config<bool> DriversNotefile { get; private set; } = null!;
    public Config<string> DriversNotefilePath { get; private set; } = null!;
    public Config<bool> DriversNotelog { get; private set; } = null!;
    public Config<bool> DriversNotesnap { get; private set; } = null!;
    public Config<int> DriversNotesnapNbuffers { get; private set; } = null!;
    public Config<bool> DriversNoterpmsgServer { get; private set; } = null!;
    public Config<bool> DriversNoterpmsg { get; private set; } = null!;
    public Config<int> DriversNoterpmsgBufsize { get; private set; } = null!;
    public Config<string> DriversNoterpmsgServerName { get; private set; } = null!;
    public Config<int> DriversNoterpmsgWorkDelay { get; private set; } = null!;

    internal NoteMenu()
    {
        if (Symbols.SchedInstrumentation.Value)
        {
            DriversNote = this.Config<bool>("DRIVERS_NOTE")
                .Prompt("Note Driver Support")
                .Default(false);
        }

        if (DriversNote.Value)
        {
            DriversNoteMax = this.Config<int>("DRIVERS_NOTE_MAX")
                .Prompt("Maximum number of sched_note drivers")
                .Default(1)
                .Help("sched_note supports the maximum number of drivers");

            DriversNoteTasknameBufsize = this.Config<int>("DRIVERS_NOTE_TASKNAME_BUFSIZE")
                .Prompt("Note task name buffer size")
                .Default(256, when: static () => Symbols.TaskNameSize.Raw > RuleValue.From("0"))
                .Default(0, when: static () => Symbols.TaskNameSize.Raw == RuleValue.From("0"))
                .Help("The size of the in-memory task name buffer (in bytes).\nThe buffer is used to hold the name of the task during instrumentation.\nTrace dump can find and show a task name corresponding to given pid in\nthe instrumentation data by using this buffer.\nIf 0 is specified, this feature is disabled and trace dump shows only\nthe name of the newly created task.");

            if (Symbols.SchedInstrumentationFilter.Value)
            {
                DriversNotectl = this.Config<bool>("DRIVERS_NOTECTL")
                    .Prompt("Scheduler instrumentation filter control driver")
                    .Default(false)
                    .Help("If this option is selected, the instrumentation filter control device\n/dev/notectl is provided.");
            }

            DriversNoteram = this.Config<bool>("DRIVERS_NOTERAM")
                .Prompt("Note RAM driver")
                .Default(true)
                .Help("If this option is selected, then in-memory buffering logic is\nenabled to capture scheduler instrumentation data.  This has\nthe advantage that (1) the platform logic does not have to provide\nthe sched_note_* interfaces described for the previous settings.\nInstead, the buffering logic catches all of these.  It encodes\ntimestamps the scheduler note and adds the note to an in-memory,\ncircular buffer.  And (2) buffering the scheduler instrumentation\ndata (versus performing some output operation) minimizes the impact\nof the instrumentation on the behavior of the system. If the in-memory\nbuffer becomes full, then older notes are overwritten by newer notes.\n\nA character driver is provided which can be used by an application\nto read data from the in-memory, scheduler instrumentation \"note\"\nbuffer.\n\nNOTE: This option is not available if critical sections are being\nmonitored (nor if spinlocks are being monitored in SMP configuration)\nbecause there would be a logical error in the design in those cases.\nThat error is that these interfaces call enter_ and leave_critical_section\n(which use spinlocks in SMP mode).  That means that each call to\nsched_note_get() causes several additional entries to be added from\nthe note buffer in order to remove one entry.");

            if (DriversNoteram.Value)
            {
                DriversNoteramBufsize = this.Config<int>("DRIVERS_NOTERAM_BUFSIZE")
                    .Prompt("Note RAM buffer size")
                    .Default(2048)
                    .Help("The size of the in-memory, circular instrumentation buffer (in bytes).");

                DriversNoteramSection = this.Config<string>("DRIVERS_NOTERAM_SECTION")
                    .Prompt("Note RAM section")
                    .Help("Enable section information.");

                DriversNoteramDefaultNooverwrite = this.Config<bool>("DRIVERS_NOTERAM_DEFAULT_NOOVERWRITE")
                    .Prompt("Disable overwrite by default")
                    .Default(false)
                    .Help("Disables overwriting old notes in the circular buffer when the buffer\nis full by default. This is useful to keep instrumentation data of the\nbeginning of a system boot.");

                DriversNoteramCrashDump = this.Config<bool>("DRIVERS_NOTERAM_CRASH_DUMP")
                    .Prompt("Dump noteram buffer on panic")
                    .Default(false)
                    .Help("If this option is enabled, dump all contents when a crash occurs.");
            }

            DriversNoteStripFormat = this.Config<bool>("DRIVERS_NOTE_STRIP_FORMAT")
                .Prompt("Strip sched_note_printf format string")
                .Help("Strip sched_note_printf format string.");

            DriversNotelowerout = this.Config<bool>("DRIVERS_NOTELOWEROUT")
                .Prompt("Note lower output")
                .Default(false)
                .Help("Note uses lower output.");

            DriversNotefile = this.Config<bool>("DRIVERS_NOTEFILE")
                .Prompt("Note file driver")
                .Help("The Note driver output to file.");

            if (DriversNotefile.Value)
            {
                DriversNotefilePath = this.Config<string>("DRIVERS_NOTEFILE_PATH")
                    .Prompt("Note file path")
                    .Default("/dev/ttyS1")
                    .Help("The Note driver output to file path.");
            }

            DriversNotelog = this.Config<bool>("DRIVERS_NOTELOG")
                .Prompt("Note syslog driver")
                .Help("The Note driver output to syslog.");

            DriversNotesnap = this.Config<bool>("DRIVERS_NOTESNAP")
                .Prompt("Last scheduling information")
                .Default(false)
                .Help("Record the last scheduling information.");

            if (DriversNotesnap.Value)
            {
                DriversNotesnapNbuffers = this.Config<int>("DRIVERS_NOTESNAP_NBUFFERS")
                    .Prompt("Number of last scheduling information buffers")
                    .Default(128)
                    .Help("Number of last scheduling information buffers.");
            }

            if (Symbols.Rptun.Value)
            {
                DriversNoterpmsgServer = this.Config<bool>("DRIVERS_NOTERPMSG_SERVER")
                    .Prompt("Enable RPMSG server for NOTE")
                    .Default(false)
                    .Help("Use rpmsg to receive message from remote proc.");
            }

            if (Symbols.Rptun.Value)
            {
                if (Symbols.SchedWorkqueue.Value)
                {
                    DriversNoterpmsg = this.Config<bool>("DRIVERS_NOTERPMSG")
                        .Prompt("Note to RPMSG")
                        .Default(false)
                        .Help("Use the rpmsg as a Note output device, send message to remote proc.");
                }
            }

            if (DriversNoterpmsg.Value)
            {
                DriversNoterpmsgBufsize = this.Config<int>("DRIVERS_NOTERPMSG_BUFSIZE")
                    .Prompt("Note RPMSG client buffer size")
                    .Default(1024)
                    .Help("The size of the client buffer (in bytes)");

                DriversNoterpmsgServerName = this.Config<string>("DRIVERS_NOTERPMSG_SERVER_NAME")
                    .Prompt("The name of Note Rpmsg Server")
                    .Default("ap")
                    .Help("The proc name of rpmsg server. Client sends message to\nspecified name of remote proc.");

                DriversNoterpmsgWorkDelay = this.Config<int>("DRIVERS_NOTERPMSG_WORK_DELAY")
                    .Prompt("NOTE RPMSG work delay(ms)")
                    .Default(100);
            }
        }
    }
}
