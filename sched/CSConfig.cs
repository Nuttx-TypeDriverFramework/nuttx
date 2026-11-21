using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Sched;

internal sealed class SchedMenu : Menu
{
    public enum HRTimerManagementDataStructureType { List, Tree }
    public Config<bool> DisableOsApi { get; private set; } = null!;
    public Config<bool> DisablePosixTimers { get; private set; } = null!;
    public Config<bool> DisablePthread { get; private set; } = null!;
    public Config<bool> DisableMqueue { get; private set; } = null!;
    public Config<bool> DisableMqueueSysv { get; private set; } = null!;
    public Config<bool> DisableEnviron { get; private set; } = null!;
    public Config<bool> DisableIdleLoop { get; private set; } = null!;
    public SchedClocksAndTimersMenu ClocksAndTimers { get; private set; } = null!;
    public SchedTasksAndSchedulingMenu TasksAndScheduling { get; private set; } = null!;
    public SchedPthreadOptionsMenu PthreadOptions { get; private set; } = null!;
    public SchedPerformanceMonitoringMenu PerformanceMonitoring { get; private set; } = null!;
    public SchedSystemAutoInstrumentationMenu SystemAutoInstrumentation { get; private set; } = null!;
    public SchedFilesAndIOMenu FilesAndIO { get; private set; } = null!;
    public Config<bool> PriorityInheritance { get; private set; } = null!;
    public Config<int> SemPreallocholders { get; private set; } = null!;
    public Config<bool> PriorityProtect { get; private set; } = null!;
    public SchedRtosHooksMenu RtosHooks { get; private set; } = null!;
    public SchedSignalConfigurationMenu SignalConfiguration { get; private set; } = null!;
    public SchedMessageQueueOptionsMenu MessageQueueOptions { get; private set; } = null!;
    public Config<bool> Module { get; private set; } = null!;
    public SchedWorkQueueSupportMenu WorkQueueSupport { get; private set; } = null!;
    public SchedStackAndHeapInformationMenu StackAndHeapInformation { get; private set; } = null!;
    public Config<bool> SchedBacktrace { get; private set; } = null!;
    public Config<int> GroupKillChildrenTimeoutMs { get; private set; } = null!;
    public Config<int> PidInitialCount { get; private set; } = null!;
    public Config<bool> SchedEvents { get; private set; } = null!;
    public Config<int> AssertPauseCpuTimeout { get; private set; } = null!;
    public Config<bool> Coredump { get; private set; } = null!;
    public Config<bool> CustomSemaphoreMaxvalue { get; private set; } = null!;
    public Config<bool> Hrtimer { get; private set; } = null!;
    public Choice<HRTimerManagementDataStructureType> SelectedHRTimerManagementDataStructureType { get; private set; } = null!;

    internal SchedMenu()
    {
        DisableOsApi = this.Config<bool>("DISABLE_OS_API", isMenu: true)
            .Prompt("Disable NuttX interfaces")
            .Default(true)
            .Help("The following can be used to disable categories of\nAPIs supported by the OS.  If the compiler supports\nweak functions, then it should not be necessary to\ndisable functions unless you want to restrict usage\nof those APIs.");

        if (DisableOsApi.Value)
        {
            DisablePosixTimers = this.Config<bool>("DISABLE_POSIX_TIMERS")
                .Prompt("Disable POSIX timers")
                .Default(static () => Symbols.DefaultSmall.Value)
                .Help("Disable support for the entire POSIX timer family\nincluding timer_create(), timer_gettime(), timer_settime(),\netc.\n\nNOTE:  This option will also disable getitimer() and\nsetitimer() which are not, strictly speaking, POSIX timers.");

            DisablePthread = this.Config<bool>("DISABLE_PTHREAD")
                .Prompt("Disable pthread support")
                .Default(static () => Symbols.DefaultSmall.Value);

            DisableMqueue = this.Config<bool>("DISABLE_MQUEUE")
                .Prompt("Disable POSIX message queue support")
                .Default(static () => Symbols.DefaultSmall.Value);

            DisableMqueueSysv = this.Config<bool>("DISABLE_MQUEUE_SYSV")
                .Prompt("Disable System V message queue support")
                .Default(() => DisableMqueue.Value)
                .Help("Disable System V message queue support");

            DisableEnviron = this.Config<bool>("DISABLE_ENVIRON")
                .Prompt("Disable environment variable support")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        DisableIdleLoop = this.Config<bool>("DISABLE_IDLE_LOOP")
            .Prompt("Disable idle loop support")
            .Default(false)
            .Help("This option allows nx_start to return instead of\nentering the idle loop.");

        ClocksAndTimers = this.Add(new SchedClocksAndTimersMenu());

        TasksAndScheduling = this.Add(new SchedTasksAndSchedulingMenu());

        if (!DisablePthread.Value)
        {
            PthreadOptions = this.Add(new SchedPthreadOptionsMenu());
        }

        PerformanceMonitoring = this.Add(new SchedPerformanceMonitoringMenu());

        SystemAutoInstrumentation = this.Add(new SchedSystemAutoInstrumentationMenu());

        FilesAndIO = this.Add(new SchedFilesAndIOMenu());

        PriorityInheritance = this.Config<bool>("PRIORITY_INHERITANCE", isMenu: true)
            .Prompt("Enable priority inheritance")
            .Default(false)
            .Help("Set to enable support for priority inheritance on mutexes and semaphores.\nWhen this option is enabled, the initial configuration of all seamphores\nand mutexes will be with priority inheritance enabled.  That configuration\nmay not be appropriate in all cases (such as when the semaphore or mutex\nis used for signaling).  In such cases, priority inheritance can be\ndisabled for individual semaphores by calling:\n\n        int ret = sem_setprotocol(&sem, SEM_PRIO_NONE);\n\nFrom applications, the functionally equivalent OS internal interface,\nnxsem_set_protocol(), should be used within the OS\n\nAnd for individual pthread mutexes by setting the protocol attribute\nbefore initializing the mutex:\n\n        int ret = pthread_mutexattr_setprotocol(&attr, PTHREAD_PRIO_NONE);");

        if (PriorityInheritance.Value)
        {
            SemPreallocholders = this.Config<int>("SEM_PREALLOCHOLDERS")
                .Prompt("Number of pre-allocated holders")
                .Default(4, when: static () => Symbols.DefaultSmall.Value)
                .Default(8, when: static () => !Symbols.DefaultSmall.Value)
                .Help("This setting is only used if priority inheritance is enabled.\nIt defines the maximum number of different threads (minus one) that\ncan take counts on a semaphore with priority inheritance support.\nThis may be set to zero if priority inheritance is disabled OR if you\nare only using semaphores as mutexes (only one holder) OR if no more\nthan two threads participate using a counting semaphore.");
        }

        PriorityProtect = this.Config<bool>("PRIORITY_PROTECT")
            .Prompt("Enable priority protect")
            .Default(false)
            .Help("When a thread locks a mutex it inherits the priority ceiling of the\nmutex, which is defined by the application as a mutex attribute.");

        RtosHooks = this.Add(new SchedRtosHooksMenu());

        SignalConfiguration = this.Add(new SchedSignalConfigurationMenu());

        if (!DisableMqueue.Value || !DisableMqueueSysv.Value)
        {
            MessageQueueOptions = this.Add(new SchedMessageQueueOptionsMenu());
        }

        Module = this.Config<bool>("MODULE")
            .Prompt("Enable loadable OS modules")
            .Default(false)
            .Help("Enable support for loadable OS modules.  Default: n");
        if (Symbols.Module.Value)
        {
            Symbols.LibcElf.Value = true;
        }

        WorkQueueSupport = this.Add(new SchedWorkQueueSupportMenu());

        StackAndHeapInformation = this.Add(new SchedStackAndHeapInformationMenu());

        SchedBacktrace = this.Config<bool>("SCHED_BACKTRACE")
            .Prompt("Stack BackTrace")
            .Default(static () => RuleValue.From("n"))
            .Help("This option enables stack backtrace support in the NuttX\nusing the information automatically generated by the\ncompiler or architecture specific approach when ARCH_HAVE_BACKTRACE\nis selected");

        if (!DisablePthread.Value && Symbols.SigSigkillAction.Value)
        {
            GroupKillChildrenTimeoutMs = this.Config<int>("GROUP_KILL_CHILDREN_TIMEOUT_MS")
                .Prompt("Group kill children timeout")
                .Default(-1)
                .Help("Kill children a SIGQUIT signal before cancel them,\n< 0 means wait until all the child thread exit\n> 0 means wait timeout\n= 0 means don't do kill signal");
        }

        PidInitialCount = this.Config<int>("PID_INITIAL_COUNT")
            .Prompt("Initial length of pid table")
            .Default(8, when: static () => Symbols.DefaultSmall.Value)
            .Default(16, when: static () => !Symbols.DefaultSmall.Value)
            .Help("This is the initial length of pid table, which the system\ncan still expand when needed. It is rounded up to power of\ntwo by current implementation. If the number of threads in\nyour system is known at design time, setting this to it.");

        SchedEvents = this.Config<bool>("SCHED_EVENTS")
            .Prompt("Schedule Event objects")
            .Default(false)
            .Help("This option enables event objects. Threads may wait on event\nobjects for specific events, but both threads and ISRs may deliver\nevents to event objects.");

        if (Symbols.Smp.Value)
        {
            AssertPauseCpuTimeout = this.Config<int>("ASSERT_PAUSE_CPU_TIMEOUT")
                .Prompt("Timeout in millisecond to pause another CPU when assert")
                .Default(2000)
                .Help("Timeout in millisecond to pause another CPU when assert. Only available\nwhen SMP is enabled.\nEnable to support perf events.");
        }

        if (Symbols.ArchHaveTcbinfo.Value)
        {
            Coredump = this.Config<bool>("COREDUMP")
                .Prompt("Coredump support")
                .Default(false)
                .Help("Generate ELF core dump to provide information about the CPU state and the\nmemory state of program.\nThe memory state embeds a snapshot of all segments mapped in the\nmemory space of the program. The CPU state contains register values\nwhen the core dump has been generated.");
            if (Symbols.Coredump.Value)
            {
                Symbols.LibcArchElf.Value = true;
            }
        }

        CustomSemaphoreMaxvalue = this.Config<bool>("CUSTOM_SEMAPHORE_MAXVALUE")
            .Prompt("Custom max value for semaphores")
            .Default(false)
            .Help("Enable to support custom max value for semaphores.\nWhen this option is enabled, the max value of a semaphore can be set");

        Hrtimer = this.Config<bool>("HRTIMER")
            .Prompt("High resolution timer support")
            .Default(false)
            .Help("Enable to support high resolution timer");

        if (Hrtimer.Value)
        {
            SelectedHRTimerManagementDataStructureType = this.Choice<HRTimerManagementDataStructureType>(choice =>
            {
                choice.Prompt("HRTimer management data structure type");
                choice.Default(HRTimerManagementDataStructureType.Tree);

                choice.Option(HRTimerManagementDataStructureType.List, "HRTIMER_LIST", "List-based timer management")
                    .Help("Use a simple list to manage timers. This method is\nsuitable for systems with a small number of timers.\nIt is more memory-efficient but may become slower\nas the number of timers increases.");

                choice.Option(HRTimerManagementDataStructureType.Tree, "HRTIMER_TREE", "RB-tree-based timer management")
                    .Help("Use a red-black tree to manage timers. This method\nprovides better performance for systems with many\ntimers, at the cost of slightly higher memory usage.");
            });
        }
    }
}

internal sealed class SchedClocksAndTimersMenu : Menu
{
    public Config<bool> ArchHaveTickless { get; private set; } = null!;
    public Config<bool> SchedTickless { get; private set; } = null!;
    public Config<bool> SchedTicklessAlarm { get; private set; } = null!;
    public Config<bool> SchedTicklessLimitMaxSleep { get; private set; } = null!;
    public Config<int> UsecPerTick { get; private set; } = null!;
    public Config<int> TimerAdjustUsec { get; private set; } = null!;
    public Config<bool> SystemtickExtclk { get; private set; } = null!;
    public Config<bool> SystemtickHook { get; private set; } = null!;
    public Config<bool> ArchHaveAdjtime { get; private set; } = null!;
    public Config<bool> ClockAdjtime { get; private set; } = null!;
    public Config<int> ClockAdjtimeSlewlimitPpm { get; private set; } = null!;
    public Config<int> ClockAdjtimePeriodMs { get; private set; } = null!;
    public Config<bool> ArchHaveTimekeeping { get; private set; } = null!;
    public Config<bool> ClockTimekeeping { get; private set; } = null!;
    public Config<bool> JulianTime { get; private set; } = null!;
    public Config<int> StartYear { get; private set; } = null!;
    public Config<int> StartMonth { get; private set; } = null!;
    public Config<int> StartDay { get; private set; } = null!;
    public Config<int> PreallocTimers { get; private set; } = null!;
    public Config<bool> PerfOverflowCorrection { get; private set; } = null!;

    internal SchedClocksAndTimersMenu() : base("Clocks and Timers")
    {
        ArchHaveTickless = this.Config<bool>("ARCH_HAVE_TICKLESS");

        if (ArchHaveTickless.Value)
        {
            SchedTickless = this.Config<bool>("SCHED_TICKLESS")
                .Prompt("Support tick-less OS")
                .Default(false)
                .Help("By default, system time is driven by a periodic timer interrupt.  An\nalternative configurations is a tick-less configuration in which\nthere is no periodic timer interrupt.  Instead an interval timer is\nused to schedule the next OS time event.  This option selects that\ntick-less OS option.  If the tick-less OS is selected, then there are\nadditional platform specific interfaces that must be provided as\ndefined in include/nuttx/arch.h");
        }

        if (SchedTickless.Value)
        {
            SchedTicklessAlarm = this.Config<bool>("SCHED_TICKLESS_ALARM")
                .Prompt("Tickless alarm")
                .Default(false)
                .Help("The tickless option can be supported either via a simple interval\ntimer (plus elapsed time) or via an alarm.  The interval timer allows\nprogramming events to occur after an interval.  With the alarm,\nyou can set a time in the future and get an event when that alarm\ngoes off.  This option selects the use of an alarm.\n\nThe advantage of an alarm is that it avoids some small timing\nerrors; the advantage of the use of the interval timer is that\nthe hardware requirement may be less.");

            SchedTicklessLimitMaxSleep = this.Config<bool>("SCHED_TICKLESS_LIMIT_MAX_SLEEP")
                .Prompt("Max sleep period (in microseconds)")
                .Default(false)
                .Help("Enables use of the g_oneshot_maxticks variable. This variable is\ninitialized by platform-specific logic at runtime to the maximum\ndelay that the timer can wait (in configured clock ticks).  The\nRTOS tickless logic will then limit all requested delays to this\nvalue.");
        }

        UsecPerTick = this.Config<int>("USEC_PER_TICK")
            .Prompt("System timer tick period (microseconds)")
            .Default(10000, when: () => !SchedTickless.Value)
            .Default(100, when: () => SchedTickless.Value)
            .Help("In the \"normal\" configuration where system time is provided by a\nperiodic timer interrupt, the default system timer is expected to\nrun at 100Hz or USEC_PER_TICK=10000.  This setting must be defined\nto inform of NuttX the interval that the processor hardware is\nproviding system timer interrupts to the OS.\n\nIf SCHED_TICKLESS is selected, then there are no system timer\ninterrupts.  In this case, USEC_PER_TICK does not control any timer\nrates.  Rather, it only determines the resolution of time reported\nby clock_systime_ticks() and the resolution of times that can be set for\ncertain delays including watchdog timers and delayed work.  In this\ncase there is a trade-off:  It is better to have the USEC_PER_TICK as\nlow as possible for higher timing resolution.  However, the time\nis currently held in 'unsigned int' on some systems, this may be\n16-bits but on most contemporary systems it will be 32-bits.  In\neither case, smaller values of USEC_PER_TICK will reduce the range\nof values that delays that can be represented.  So the trade-off is\nbetween range and resolution (you could also modify the code to use\na 64-bit value if you really want both).\n\nThe default, 100 microseconds, will provide for a range of delays\nup to 120 hours.\n\nThis value should never be less than the underlying resolution of\nthe timer.  Error may ensue.");

        TimerAdjustUsec = this.Config<int>("TIMER_ADJUST_USEC")
            .Prompt("System timer tick adjustment (microseconds)")
            .Default(0)
            .Help("This value is added to the absolute tick set to the system timer.\nThis is used to compensate for interrupt latency in real-time\nsystems where the event required to be triggered on exact time.\nThe default value of 0 means that no adjustment is made. E.g.\n5 means for each timer being set will be fired 5 microseconds earlier.");

        if (!SchedTickless.Value)
        {
            if (Symbols.ArchHaveExtclk.Value)
            {
                SystemtickExtclk = this.Config<bool>("SYSTEMTICK_EXTCLK")
                    .Prompt("Use external clock")
                    .Default(false)
                    .Help("Use external clock for system tick. When enabled, the platform-specific\nlogic must start its own timer interrupt to make periodic calls to the\nnxsched_process_timer() or the functions called within. The purpose is\nto move the scheduling off the processor clock to allow entering low\npower states that would disable that clock.");
            }

            SystemtickHook = this.Config<bool>("SYSTEMTICK_HOOK")
                .Prompt("System timer hook")
                .Default(false)
                .Help("Enable a call to a user-provided, board-level function on each timer\ntick.  This permits custom actions that may be performed on each\ntimer tick.  The form of the user-provided function is:\n\n        void board_timerhook(void);\n\n(prototyped in include/nuttx/board.h).");
        }

        ArchHaveAdjtime = this.Config<bool>("ARCH_HAVE_ADJTIME")
            .Default(false);

        if (ArchHaveAdjtime.Value || Symbols.RtcAdjtime.Value || Symbols.PtpClock.Value)
        {
            ClockAdjtime = this.Config<bool>("CLOCK_ADJTIME")
                .Prompt("Support adjtime function")
                .Default(false)
                .Help("Enables usage of adjtime() interface used to correct the system time\nclock. This requires specific architecture support.\n\nAdjustment can affect system timer period and/or high-resolution RTC.\nThese are implemented by interfaces up_adjtime() and up_rtc_adjtime().\n\nEnables usage of clock_adjtime() interface used to correct the system\nand other ptp time clock. This requires ptp clock support.\n\nThis is not a POSIX interface but derives from 4.3BSD, System V.\nIt is also supported for Linux compatibility.");
        }

        if (ClockAdjtime.Value)
        {
            ClockAdjtimeSlewlimitPpm = this.Config<int>("CLOCK_ADJTIME_SLEWLIMIT_PPM")
                .Prompt("Adjtime slew limit")
                .Default(20000)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1000000"))
                .Help("Set limit of adjtime() clock slewing as parts per million.\n\nIn real time systems we do not want the time to adjust too quickly.\nFor example CLOCK_ADJTIME_SLEWLIMIT=1000 will slow or speed the timer\ntick period by at most 0.1 percent of the nominal value.");

            ClockAdjtimePeriodMs = this.Config<int>("CLOCK_ADJTIME_PERIOD_MS")
                .Prompt("Adjtime period")
                .Default(970)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3600000"))
                .Help("Define system clock adjustment period in milliseconds.\nThe adjustment commanded by adjtime() call is applied over this time period.");
        }

        ArchHaveTimekeeping = this.Config<bool>("ARCH_HAVE_TIMEKEEPING")
            .Default(false);

        if (ArchHaveTimekeeping.Value)
        {
            ClockTimekeeping = this.Config<bool>("CLOCK_TIMEKEEPING")
                .Prompt("Support timekeeping algorithms")
                .Default(false)
                .Help("CLOCK_TIMEKEEPING enables experimental time management algorithms.");
        }

        JulianTime = this.Config<bool>("JULIAN_TIME")
            .Prompt("Enables Julian time conversions")
            .Default(false)
            .Help("Enables Julian time conversions");

        StartYear = this.Config<int>("START_YEAR")
            .Prompt("Start year")
            .Default(2018)
            .Range(static () => RuleValue.From("1970"), static () => RuleValue.From("2106"))
            .Help("NuttX uses an unsigned 32-bit integer for time_t which provides a\nrange from 1970 to 2106.");

        StartMonth = this.Config<int>("START_MONTH")
            .Prompt("Start month")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("12"));

        StartDay = this.Config<int>("START_DAY")
            .Prompt("Start day")
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("31"));

        if (!Symbols.DisablePosixTimers.Value)
        {
            PreallocTimers = this.Config<int>("PREALLOC_TIMERS")
                .Prompt("Number of pre-allocated POSIX timers")
                .Default(4, when: static () => Symbols.DefaultSmall.Value)
                .Default(8, when: static () => !Symbols.DefaultSmall.Value)
                .Help("The number of pre-allocated POSIX timer structures.  The system manages a\npool of preallocated timer structures to minimize dynamic allocations.  Set to\nzero for all dynamic allocations.");
        }

        if (Symbols.AlarmArch.Value || Symbols.TimerArch.Value || Symbols.ArchPerfEvents.Value)
        {
            PerfOverflowCorrection = this.Config<bool>("PERF_OVERFLOW_CORRECTION")
                .Prompt("Compensate perf count overflow")
                .Default(false)
                .Help("If this option is enabled, then the perf event will be enabled\nby default.\nWhen enabled, it will always return an increasing count value to\navoid overflow on 32-bit platforms.");
        }
    }
}

internal sealed class SchedTasksAndSchedulingMenu : Menu
{
    public enum InitializationTask { None, Entry, File }
    public Config<bool> Spinlock { get; private set; } = null!;
    public Config<bool> TicketSpinlock { get; private set; } = null!;
    public Config<bool> RwSpinlock { get; private set; } = null!;
    public Config<bool> Irqchain { get; private set; } = null!;
    public Config<int> PreallocIrqchain { get; private set; } = null!;
    public Config<int> IrqNworks { get; private set; } = null!;
    public Config<string> IrqWorkSection { get; private set; } = null!;
    public Config<int> IrqWorkStacksize { get; private set; } = null!;
    public Config<bool> Irqcount { get; private set; } = null!;
    public Config<bool> Smp { get; private set; } = null!;
    public Config<int> SmpNcpus { get; private set; } = null!;
    public Config<Hex> SmpDefaultCpuset { get; private set; } = null!;
    public Choice<InitializationTask> SelectedInitializationTask { get; private set; } = null!;
    public Config<string> InitArgs { get; private set; } = null!;
    public Config<int> InitStacksize { get; private set; } = null!;
    public Config<int> InitPriority { get; private set; } = null!;
    public Config<string> InitEntrypoint { get; private set; } = null!;
    public Config<string> InitEntryname { get; private set; } = null!;
    public Config<string> InitFilepath { get; private set; } = null!;
    public Config<string> InitSymtab { get; private set; } = null!;
    public Config<string> InitNexports { get; private set; } = null!;
    public Config<bool> InitMount { get; private set; } = null!;
    public Config<string> InitMountSource { get; private set; } = null!;
    public Config<string> InitMountTarget { get; private set; } = null!;
    public Config<string> InitMountFstype { get; private set; } = null!;
    public Config<Hex> InitMountFlags { get; private set; } = null!;
    public Config<string> InitMountData { get; private set; } = null!;
    public Config<bool> EtcRomfs { get; private set; } = null!;
    public Config<bool> EtcCromfs { get; private set; } = null!;
    public Config<string> EtcRomfsmountpt { get; private set; } = null!;
    public Config<int> EtcRomfsdevno { get; private set; } = null!;
    public Config<int> EtcRomfssectsize { get; private set; } = null!;
    public Config<int> EtcFatdevno { get; private set; } = null!;
    public Config<int> EtcFatsectsize { get; private set; } = null!;
    public Config<int> EtcFatnsectors { get; private set; } = null!;
    public Config<string> EtcFatmountpt { get; private set; } = null!;
    public Config<int> RrInterval { get; private set; } = null!;
    public Config<bool> SchedSporadic { get; private set; } = null!;
    public Config<int> SchedSporadicMaxrepl { get; private set; } = null!;
    public Config<bool> SporadicInstrumentation { get; private set; } = null!;
    public Config<int> TaskNameSize { get; private set; } = null!;
    public Config<bool> SchedHaveParent { get; private set; } = null!;
    public Config<bool> SchedChildStatus { get; private set; } = null!;
    public Config<int> PreallocChildstatus { get; private set; } = null!;
    public Config<bool> DebugChildstatus { get; private set; } = null!;
    public Config<bool> SchedWaitpid { get; private set; } = null!;
    public Config<bool> SchedDumpLeak { get; private set; } = null!;
    public Config<bool> SchedDumpOnExit { get; private set; } = null!;
    public Config<bool> SchedUserIdentity { get; private set; } = null!;
    public Config<bool> SchedThreadLocal { get; private set; } = null!;

    internal SchedTasksAndSchedulingMenu() : base("Tasks and Scheduling")
    {
        Spinlock = this.Config<bool>("SPINLOCK")
            .Prompt("Support Spinlocks")
            .Default(false)
            .Help("Enables support for spinlocks.  Spinlocks are used primarily for\nsynchronization in SMP configurations but are available for general\nsynchronization between CPUs.  Use in a single CPU configuration would\nmost likely be fatal.  Note, however, that this does not depend on\nCONFIG_ARCH_HAVE_MULTICPU.  This permits the use of spinlocks in\nother novel architectures.");

        if (Spinlock.Value)
        {
            TicketSpinlock = this.Config<bool>("TICKET_SPINLOCK")
                .Prompt("Use ticket Spinlocks")
                .Default(false)
                .Help("Use ticket spinlock algorithm.");

            RwSpinlock = this.Config<bool>("RW_SPINLOCK")
                .Prompt("Support read-write Spinlocks")
                .Default(false)
                .Help("Spinlocks are spilit into read and write lock.\nReader can take read lock simultaneously and only one writer\ncan take write lock.");
        }

        Irqchain = this.Config<bool>("IRQCHAIN")
            .Prompt("Enable multi handler sharing a IRQ")
            .Default(false)
            .Help("Enable support for IRQCHAIN.");

        if (Irqchain.Value)
        {
            PreallocIrqchain = this.Config<int>("PREALLOC_IRQCHAIN")
                .Prompt("Number of pre-allocated irq chains")
                .Default(4, when: static () => Symbols.DefaultSmall.Value)
                .Default(8, when: static () => !Symbols.DefaultSmall.Value)
                .Help("The number of pre-allocated irq chain structures.  The system manages\na pool of preallocated irq chain structures to minimize dynamic\nallocations.  You will, however, get better performance and memory\nusage if this value is tuned to minimize such allocations.");
        }

        IrqNworks = this.Config<int>("IRQ_NWORKS")
            .Prompt("Max num of active irq wqueue")
            .Default(8)
            .Help("The max num of active irq wqueue.");

        IrqWorkSection = this.Config<string>("IRQ_WORK_SECTION")
            .Prompt("The section where irq stack is located")
            .Help("The section where irq stack is located.");

        IrqWorkStacksize = this.Config<int>("IRQ_WORK_STACKSIZE")
            .Prompt("The default stack size for isr wqueue")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw)
            .Help("The default stack size for isr wqueue.");

        Irqcount = this.Config<bool>("IRQCOUNT")
            .Default(false);

        if (Symbols.ArchHaveMulticpu.Value)
        {
            if (Symbols.ArchHaveTestset.Value)
            {
                if (Symbols.ArchInterruptstack.Raw != RuleValue.From("0"))
                {
                    Smp = this.Config<bool>("SMP")
                        .Prompt("Symmetric Multi-Processing (SMP)")
                        .Default(false)
                        .Help("Enables support for Symmetric Multi-Processing (SMP) on a multi-CPU\nplatform.\n\nN.B. SMP mode requires the use of ARCH_INTERRUPTSTACK:\n\nCPU0 thread0  ->  IRQ enter -> add thread0 to block_list -> IRQ leave(crash)\n                                                        ||\n                                                        /\\\n                                                       /  \\\nCPU1 thread1  ->  block_task -> take thread0 from block_list -> run thread0\n\nCPU0 IRQ handler use thread0's stack, but thread0 may switch to CPU1, that\nwill caused IRQ handler stack corruption.");
                    if (Symbols.Smp.Value)
                    {
                        Symbols.Spinlock.Value = true;
                        Symbols.Irqcount.Value = true;
                    }
                }
            }
        }

        if (Smp.Value)
        {
            SmpNcpus = this.Config<int>("SMP_NCPUS")
                .Prompt("Number of CPUs")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                .Help("This value identifies the number of CPUs supported by the processor\nthat will be used for SMP.\n\nIf CONFIG_DEBUG_FEATURES is enabled, then the value one is permitted\nfor CONFIG_SMP_NCPUS.  This is not normally a valid setting for an\nSMP configuration.  However, running the SMP logic in a single CPU\nconfiguration is useful during certain testing.");

            SmpDefaultCpuset = this.Config<Hex>("SMP_DEFAULT_CPUSET")
                .Prompt("Default CPU bit set")
                .Default(static () => RuleValue.From("0xffffffff"))
                .Help("Set the Default CPU bits. The way to use the unset CPU is to call the\nsched_setaffinity function to bind a task to the CPU. bit0 means CPU0.");
        }

        SelectedInitializationTask = this.Choice<InitializationTask>(choice =>
        {
            choice.Prompt("Initialization Task");
            choice.Default(InitializationTask.Entry, when: static () => !Symbols.BuildKernel.Value);
            choice.Default(InitializationTask.File, when: static () => !Symbols.BinfmtDisable.Value);
            choice.Default(InitializationTask.None, when: static () => Symbols.BinfmtDisable.Value);

            choice.Option(InitializationTask.None, "INIT_NONE", "None");

            if (!Symbols.BuildKernel.Value)
            {
                choice.Option(InitializationTask.Entry, "INIT_ENTRY", "Via application entry");
            }

            if (!Symbols.BinfmtDisable.Value)
            {
                choice.Option(InitializationTask.File, "INIT_FILE", "Via executable file");
            }
        });

        if (!SelectedInitializationTask.Is(InitializationTask.None))
        {
            InitArgs = this.Config<string>("INIT_ARGS")
                .Prompt("Application argument list")
                .Help("The argument list for user applications. e.g.:\n  \"\\\"arg1\\\",\\\"arg2\\\",\\\"arg3\\\"\"");
        }

        InitStacksize = this.Config<int>("INIT_STACKSIZE")
            .Prompt("Main thread stack size")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw)
            .Help("The size of the stack to allocate for the user initialization thread\nthat is started as soon as the OS completes its initialization.");

        InitPriority = this.Config<int>("INIT_PRIORITY")
            .Prompt("init thread priority")
            .Default(100)
            .Help("The priority of the user initialization thread.");

        if (SelectedInitializationTask.Is(InitializationTask.Entry))
        {
            InitEntrypoint = this.Config<string>("INIT_ENTRYPOINT")
                .Prompt("Application entry point")
                .Default("main")
                .Help("The name of the entry point for user applications.  For the example\napplications this is of the form 'app_main' where 'app' is the application\nname. If not defined, INIT_ENTRYPOINT defaults to \"main\".\n\nNote that main must take \"argc\" and \"argv\" arguments:\n\nint main(int argc, FAR char *argv[])\n\nOtherwise, if using a signature such as \"int main(void)\" a compilation\nerror will result:\n\n> $ make\n> CC:  CustomHello.c <command-line>: error: conflicting types for\n> 'custom_hello_main'\n> CustomHello.c:3:5: note: in expansion of macro 'main'\n>     3 | int main(void)\n>       |     ^~~~");

            InitEntryname = this.Config<string>("INIT_ENTRYNAME")
                .Prompt("Application entry name")
                .Default(static () => Symbols.InitEntrypoint.Raw);
        }

        if (SelectedInitializationTask.Is(InitializationTask.File))
        {
            InitFilepath = this.Config<string>("INIT_FILEPATH")
                .Prompt("Application initialization path")
                .Default("/bin/init")
                .Help("The name of the entry point for user applications.  For the example\napplications this is of the form 'app_main' where 'app' is the application\nname. If not defined, INIT_ENTRYPOINT defaults to \"main\".");

            if (Symbols.BuildFlat.Value)
            {
                InitSymtab = this.Config<string>("INIT_SYMTAB")
                    .Prompt("Symbol table")
                    .Default("NULL", when: static () => !Symbols.ExecfuncsHaveSymtab.Value)
                    .Default(static () => Symbols.ExecfuncsSymtabArray.Raw, when: static () => Symbols.ExecfuncsHaveSymtab.Value)
                    .Help("The name of other global array that holds the exported symbol table.\nThe special string \"NULL\" may be provided if there is no symbol\ntable.  Quotation marks will be stripped when config.h is generated.\n\nNOTE: This setting cannot be used in protected or kernel builds.\nAny kernel mode symbols tables would not be usable for resolving\nsymbols in user mode executables.");
            }

            if (Symbols.BuildFlat.Value)
            {
                InitNexports = this.Config<string>("INIT_NEXPORTS")
                    .Prompt("Symbol table size")
                    .Default("0", when: static () => !Symbols.ExecfuncsHaveSymtab.Value)
                    .Default(static () => Symbols.ExecfuncsNsymbolsVar.Raw, when: static () => Symbols.ExecfuncsHaveSymtab.Value)
                    .Help("The size of the symbol table.  NOTE that is is logically a numeric\nvalue but is represent by a string.  That allows you to put\nsizeof(something) or a macro or a global variable name for the\nsymbol table size.  Quotation marks will be stripped when config.h\nis generated.\n\nNOTE: This setting cannot be used in protected or kernel builds.\nAny kernel mode symbols tables would not be usable for resolving\nsymbols in user mode executables.");
            }

            if (!Symbols.DisableMountpoint.Value)
            {
                InitMount = this.Config<bool>("INIT_MOUNT", isMenu: true)
                    .Prompt("Auto-mount init file system")
                    .Default(false)
                    .Help("In order to use the initial startup program when CONFIG_INIT_FILEPATH\nis provided, it is necessary to mount the initial file system that\nprovides init program.  Normally this mount is done in the board-specific\ninitialization logic.  However, if the mount is very simple, it can be\nperformed by the OS bring-up logic itself by selecting this option.");
            }

            if (InitMount.Value)
            {
                InitMountSource = this.Config<string>("INIT_MOUNT_SOURCE")
                    .Prompt("The block device to mount")
                    .Default("/dev/ram0");

                InitMountTarget = this.Config<string>("INIT_MOUNT_TARGET")
                    .Prompt("Path to the mounted file system")
                    .Default("/bin");

                InitMountFstype = this.Config<string>("INIT_MOUNT_FSTYPE")
                    .Prompt("The file system type to mount")
                    .Default("romfs");

                InitMountFlags = this.Config<Hex>("INIT_MOUNT_FLAGS")
                    .Prompt("Flags passed to mount")
                    .Default(static () => RuleValue.From("0"));

                InitMountData = this.Config<string>("INIT_MOUNT_DATA")
                    .Prompt("Additional data passed to mount")
                    .Default("");
            }
        }

        if (!Symbols.DisableMountpoint.Value && (Symbols.FsRomfs.Value || Symbols.FsCromfs.Value))
        {
            EtcRomfs = this.Config<bool>("ETC_ROMFS", isMenu: true)
                .Prompt("Auto-mount etc baked-in ROMFS image")
                .Default(false)
                .Help("Mount a ROMFS or a CROMFS filesystem at /etc and provide a system init\nscript at /etc/init.d/rc.sysinit and a startup script\nat /etc/init.d/rcS.  The default system init script mounts\n/tmp as TMPFS when FS_TMPFS is enabled, otherwise it can\nfall back to mounting a FAT FS RAMDISK at /tmp.");
        }

        if (EtcRomfs.Value)
        {
            if (Symbols.FsCromfs.Value)
            {
                EtcCromfs = this.Config<bool>("ETC_CROMFS")
                    .Prompt("Support CROMFS (compressed) start-up script")
                    .Default(false)
                    .Help("Mount a CROMFS filesystem at /etc and provide a compressed system\ninit script at /etc/init.d/rc.sysinit and a startup script\nat /etc/init.d/rcS.");
            }

            EtcRomfsmountpt = this.Config<string>("ETC_ROMFSMOUNTPT")
                .Prompt("Mountpoint of the etc romfs image")
                .Default("/etc");

            EtcRomfsdevno = this.Config<int>("ETC_ROMFSDEVNO")
                .Prompt("ROMFS block device minor number")
                .Default(0)
                .Help("This is the minor number of the ROMFS block device.  The default is\n'0' corresponding to /dev/ram0.");

            EtcRomfssectsize = this.Config<int>("ETC_ROMFSSECTSIZE")
                .Prompt("ROMFS sector size")
                .Default(64)
                .Help("This is the sector size to use with the ROMFS volume.  Since the\ndefault volume is very small, this defaults to 64 but should be\nincreased if the ROMFS volume were to be become large.  Any value\nselected must be a power of 2.");

            if (Symbols.FsFat.Value)
            {
                EtcFatdevno = this.Config<int>("ETC_FATDEVNO")
                    .Prompt("FAT block device minor number")
                    .Default(1)
                    .Help("When ETC_ROMFS is selected and FS_TMPFS is disabled, the\ndefault rc.sysinit script mounts a FAT FS under /tmp. This\nis the minor number of the FAT FS block device.  The default\nis '1' corresponding to /dev/ram1.");
            }

            if (Symbols.FsFat.Value)
            {
                EtcFatsectsize = this.Config<int>("ETC_FATSECTSIZE")
                    .Prompt("FAT sector size")
                    .Default(512)
                    .Help("When ETC_ROMFS is selected and FS_TMPFS is disabled, the\ndefault rc.sysinit script mounts a FAT FS under /tmp. This\nis the sector size used with the FAT FS. Default is 512.");
            }

            if (Symbols.FsFat.Value)
            {
                EtcFatnsectors = this.Config<int>("ETC_FATNSECTORS")
                    .Prompt("FAT number of sectors")
                    .Default(1024)
                    .Help("When ETC_ROMFS is selected and FS_TMPFS is disabled, the\ndefault rc.sysinit script mounts a FAT FS under /tmp. This\nis the number of sectors to use with the FAT FS.  Default is\n1024.  The amount of memory used by the FAT FS will be\nETC_FATSECTSIZE * ETC_FATNSECTORS bytes.");
            }

            if (Symbols.FsFat.Value)
            {
                EtcFatmountpt = this.Config<string>("ETC_FATMOUNTPT")
                    .Prompt("FAT mount point")
                    .Default("/tmp")
                    .Help("When ETC_ROMFS is selected and FS_TMPFS is disabled, the\ndefault rc.sysinit script mounts a FAT FS under /tmp. This\nis the location where the FAT FS will be mounted.  Default is\n\"/tmp\".");
            }
        }

        RrInterval = this.Config<int>("RR_INTERVAL")
            .Prompt("Round robin timeslice (MSEC)")
            .Default(0)
            .Help("The round robin timeslice will be set this number of milliseconds;\nRound robin scheduling (SCHED_RR) is enabled by setting this\ninterval to a positive, non-zero value.");

        SchedSporadic = this.Config<bool>("SCHED_SPORADIC")
            .Prompt("Support sporadic scheduling")
            .Default(false)
            .Help("Build in additional logic to support sporadic scheduling\n(SCHED_SPORADIC).");

        if (SchedSporadic.Value)
        {
            SchedSporadicMaxrepl = this.Config<int>("SCHED_SPORADIC_MAXREPL")
                .Prompt("Maximum number of replenishments")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("Controls the size of allocated replenishment structures and, hence,\nalso limits the maximum number of replenishments.");

            SporadicInstrumentation = this.Config<bool>("SPORADIC_INSTRUMENTATION")
                .Prompt("Sporadic scheduler monitor hooks")
                .Default(false)
                .Help("Enables instrumentation in the sporadic scheduler to monitor\nscheduler behavior. If enabled, then the board-specific logic must\nprovide the following functions:\n\n        void arch_sporadic_start(FAR struct tcb_s *tcb);\n        void arch_sporadic_lowpriority(FAR struct tcb_s *tcb);\n        void arch_sporadic_suspend(FAR struct tcb_s *tcb);\n        void arch_sporadic_resume(FAR struct tcb_s *tcb);");
        }

        TaskNameSize = this.Config<int>("TASK_NAME_SIZE")
            .Prompt("Maximum task name size")
            .Default(31)
            .Help("Specifies the maximum size of a task name to save in the TCB.\nUseful if scheduler instrumentation is selected.  Set to zero to\ndisable.  Excludes the NUL terminator; the actual allocated size\nwill be TASK_NAME_SIZE + 1.  The default of 31 then results in\na align-able 32-byte allocation.");

        SchedHaveParent = this.Config<bool>("SCHED_HAVE_PARENT")
            .Prompt("Support parent/child task relationships")
            .Default(false)
            .Help("Remember the ID of the parent task when a new child task is\ncreated.  This support enables some additional features (such as\nSIGCHLD) and modifies the behavior of other interfaces.  For\nexample, it makes waitpid() more standards complete by restricting\nthe waited-for tasks to the children of the caller. Default:\ndisabled.");

        if (SchedHaveParent.Value)
        {
            SchedChildStatus = this.Config<bool>("SCHED_CHILD_STATUS")
                .Prompt("Retain child exit status")
                .Default(false)
                .Help("If this option is selected, then the exit status of the child task\nwill be retained after the child task exits.  This option should be\nselected if you require knowledge of a child process's exit status.\nWithout this setting, wait(), waitpid() or waitid() may fail.  For\nexample, if you do:\n\n1) Start child task\n2) Wait for exit status (using wait(), waitpid(), or waitid()).\n\nThis can fail because the child task may run to completion before\nthe wait begins.  There is a non-standard work-around in this case:\nThe above sequence will work if you disable pre-emption using\nsched_lock() prior to starting the child task, then re-enable pre-\nemption with sched_unlock() after the wait completes.  This works\nbecause the child task is not permitted to run until the wait is in\nplace.\n\nThe standard solution would be to enable SCHED_CHILD_STATUS.  In\nthis case the exit status of the child task is retained after the\nchild exits and the wait will successful obtain the child task's\nexit status whether it is called before the child task exits or not.\n\nWarning:  If you enable this feature, then your application must\neither (1) take responsibility for reaping the child status with wait(),\nwaitpid(), or waitid(), or (2) suppress retention of child status.\nIf you do not reap the child status, then you have a memory leak and\nyour system will eventually fail.\n\nRetention of child status can be suppressed on the parent using logic like:\n\n        struct sigaction sa;\n\n        sa.sa_handler = SIG_IGN;\n        sa.sa_flags = SA_NOCLDWAIT;\n        int ret = sigaction(SIGCHLD, &sa, NULL);");
        }

        if (SchedChildStatus.Value)
        {
            PreallocChildstatus = this.Config<int>("PREALLOC_CHILDSTATUS")
                .Prompt("Number of pre-allocated child status")
                .Default(0)
                .Help("To prevent runaway child status allocations and to improve\nallocation performance, child task exit status structures are pre-\nallocated when the system boots.  This setting determines the number\nof child status structures that will be pre-allocated.\n\nHowever, the number of child status structures may need to be\nsignificantly larger because this number includes the maximum number\nof tasks that are running PLUS the number of tasks that have exit'ed\nwithout having their exit status reaped (via wait(), waitid(), or\nwaitpid()).\n\nObviously, if tasks spawn children indefinitely and never have the\nexit status reaped, then you may have a memory leak!  If you enable\nthe SCHED_CHILD_STATUS feature, then your application must take\nresponsibility for either (1) reaping the child status with wait(),\nwaitpid(), or waitid() or it must (2) suppress retention of child\nstatus.  Otherwise, your system will eventually fail.\n\nRetention of child status can be suppressed on the parent using logic like:\n\n        struct sigaction sa;\n\n        sa.sa_handler = SIG_IGN;\n        sa.sa_flags = SA_NOCLDWAIT;\n        int ret = sigaction(SIGCHLD, &sa, NULL);");

            if (SchedChildStatus.Value && Symbols.DebugFeatures.Value)
            {
                DebugChildstatus = this.Config<bool>("DEBUG_CHILDSTATUS")
                    .Prompt("Enable Child Status Debug Output")
                    .Default(false)
                    .Help("Very detailed... I am sure that you do not want this.");
            }
        }

        if (SchedHaveParent.Value || !Symbols.BuildKernel.Value)
        {
            SchedWaitpid = this.Config<bool>("SCHED_WAITPID")
                .Prompt("Enable waitpid() API")
                .Default(false)
                .Help("Enables the waitpid() interface in a default, non-standard mode\n(non-standard in the sense that the waited for PID need not be child\nof the caller).  If SCHED_HAVE_PARENT is also defined, then this\nsetting will modify the behavior or waitpid() (making more spec\ncompliant) and will enable the waitid() and wait() interfaces as\nwell. Note that SCHED_HAVE_PARENT must be defined in BUILD_KERNEL if\nSCHED_WAITPID is needed.");
        }

        SchedDumpLeak = this.Config<bool>("SCHED_DUMP_LEAK")
            .Prompt("Enable catch task memory leak")
            .Default(false)
            .Help("When this option is enabled, the task's outstanding memory allocations\nare printed using syslog. This helps catch any memory allocated by the\ntask that remains unreleased when the task exits.");

        SchedDumpOnExit = this.Config<bool>("SCHED_DUMP_ON_EXIT")
            .Prompt("Dump all tasks state on exit")
            .Default(false)
            .Help("Dump all tasks state on exit()");

        SchedUserIdentity = this.Config<bool>("SCHED_USER_IDENTITY")
            .Prompt("Support per-task User Identity")
            .Default(false)
            .Help("Enable per-task-group POSIX user and group credentials.\n\nWhen selected, each task group tracks real, effective, and saved-set\nUID/GID values and provides getuid(), getgid(), geteuid(),\ngetegid(), setuid(), setgid(), seteuid(), and setegid().\n\nChild tasks inherit all credential fields from the parent task\ngroup.  setuid()/setgid() update real, effective, and saved-set\nIDs when called with effective privileges; seteuid()/setegid()\nimplement the standard POSIX privilege transition rules.\n\nIf this option is not selected, stub root-only versions of these\ninterfaces are available instead.");

        if (Symbols.ArchHaveThreadLocal.Value)
        {
            SchedThreadLocal = this.Config<bool>("SCHED_THREAD_LOCAL")
                .Prompt("Support __thread/thread_local keyword")
                .Default(false)
                .Help("This option enables architecture-specific TLS support (__thread/thread_local keyword)\nNote: Toolchain must be compiled with '--enable-tls' enabled");
        }
    }
}

internal sealed class SchedPthreadOptionsMenu : Menu
{
    public enum PthreadMutexRobustness { Robust, Unsafe, Both }
    public enum DefaultNormalMutexRobustness { Robust, Unsafe }
    public enum DefaultPthreadMutexProtocol { None, Inherit }
    public Config<bool> PthreadMutexTypes { get; private set; } = null!;
    public Choice<PthreadMutexRobustness> SelectedPthreadMutexRobustness { get; private set; } = null!;
    public Choice<DefaultNormalMutexRobustness> SelectedDefaultNormalMutexRobustness { get; private set; } = null!;
    public Choice<DefaultPthreadMutexProtocol> SelectedDefaultPthreadMutexProtocol { get; private set; } = null!;
    public Config<bool> CancellationPoints { get; private set; } = null!;

    internal SchedPthreadOptionsMenu() : base("Pthread Options")
    {
        PthreadMutexTypes = this.Config<bool>("PTHREAD_MUTEX_TYPES")
            .Prompt("Enable mutex types")
            .Default(false)
            .Help("Set to enable support for recursive and errorcheck mutexes. Enables\npthread_mutexattr_settype().");

        SelectedPthreadMutexRobustness = this.Choice<PthreadMutexRobustness>(choice =>
        {
            choice.Prompt("pthread mutex robustness");
            choice.Default(PthreadMutexRobustness.Both, when: static () => !Symbols.DefaultSmall.Value);
            choice.Default(PthreadMutexRobustness.Unsafe, when: static () => Symbols.DefaultSmall.Value);

            choice.Option(PthreadMutexRobustness.Robust, "PTHREAD_MUTEX_ROBUST", "Robust mutexes")
                .Help("Support only the robust form of the NORMAL mutex.");

            choice.Option(PthreadMutexRobustness.Unsafe, "PTHREAD_MUTEX_UNSAFE", "Traditional unsafe mutexes")
                .Help("Support only the traditional non-robust form of the NORMAL mutex.\nYou should select this option only for backward compatibility with\nsoftware you may be porting or, perhaps, if you are trying to minimize\nfootprint.");

            choice.Option(PthreadMutexRobustness.Both, "PTHREAD_MUTEX_BOTH", "Both robust and unsafe mutexes")
                .Help("Support both forms of NORMAL mutexes.");
        });

        if (SelectedPthreadMutexRobustness.Is(PthreadMutexRobustness.Both))
        {
            SelectedDefaultNormalMutexRobustness = this.Choice<DefaultNormalMutexRobustness>(choice =>
            {
                choice.Prompt("Default NORMAL mutex robustness");
                choice.Default(DefaultNormalMutexRobustness.Unsafe);

                choice.Option(DefaultNormalMutexRobustness.Robust, "PTHREAD_MUTEX_DEFAULT_ROBUST", "Robust default")
                    .Help("The default is robust NORMAL mutexes (non-standard)");

                choice.Option(DefaultNormalMutexRobustness.Unsafe, "PTHREAD_MUTEX_DEFAULT_UNSAFE", "Unsafe default")
                    .Help("The default is traditional unsafe NORMAL mutexes (standard)");
            });
        }

        SelectedDefaultPthreadMutexProtocol = this.Choice<DefaultPthreadMutexProtocol>(choice =>
        {
            choice.Prompt("Default pthread mutex protocol");
            choice.Default(DefaultPthreadMutexProtocol.Inherit);

            choice.Option(DefaultPthreadMutexProtocol.None, "PTHREAD_MUTEX_DEFAULT_PRIO_NONE", "PTHREAD_PRIO_NONE default")
                .Help("By default, pthread mutexes utilize PTHREAD_PRIO_NONE protocol (standard).");

            if (Symbols.PriorityInheritance.Value)
            {
                choice.Option(DefaultPthreadMutexProtocol.Inherit, "PTHREAD_MUTEX_DEFAULT_PRIO_INHERIT", "PTHREAD_PRIO_INHERIT default")
                    .Help("By default, pthread mutexes utilize PTHREAD_PRIO_INHERIT protocol\n(POSIX non-standard but a reasonable choice for most real-time systems).");
            }
        });

        CancellationPoints = this.Config<bool>("CANCELLATION_POINTS")
            .Prompt("Cancellation points")
            .Default(false)
            .Help("Enable POSIX cancellation points for pthread_cancel().  If selected,\ncancellation points will also used with the task_delete() API even if\npthreads are not enabled.");
    }
}

internal sealed class SchedPerformanceMonitoringMenu : Menu
{
    public enum SelectCpuLoadClockSource { None, Sysclk, Extclk, Critmonitor }
    public enum SelectCpuLoadTimer { Oneshot, Period }
    public Config<bool> SchedIrqmonitor { get; private set; } = null!;
    public Config<bool> SchedCritmonitor { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeThread { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeWqueue { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimePreemption { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeCsection { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeBusywait { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeIrq { get; private set; } = null!;
    public Config<int> SchedCritmonitorMaxtimeWdog { get; private set; } = null!;
    public Config<bool> SchedCritmonitorMaxtimePanic { get; private set; } = null!;
    public Choice<SelectCpuLoadClockSource> SelectedSelectCpuLoadClockSource { get; private set; } = null!;
    public Config<int> SchedCpuloadTickspersec { get; private set; } = null!;
    public Choice<SelectCpuLoadTimer> SelectedSelectCpuLoadTimer { get; private set; } = null!;
    public Config<int> CpuloadEntropy { get; private set; } = null!;
    public Config<int> SchedCpuloadTimeconstant { get; private set; } = null!;
    public Config<int> SchedProfileTickspersec { get; private set; } = null!;
    public Config<bool> SchedInstrumentation { get; private set; } = null!;
    public Config<Hex> SchedInstrumentationCpuset { get; private set; } = null!;
    public Config<bool> SchedInstrumentationFilter { get; private set; } = null!;
    public Config<Hex> SchedInstrumentationFilterDefaultMode { get; private set; } = null!;
    public Config<bool> SchedInstrumentationSwitch { get; private set; } = null!;
    public Config<bool> SchedInstrumentationPreemption { get; private set; } = null!;
    public Config<bool> SchedInstrumentationCsection { get; private set; } = null!;
    public Config<bool> SchedInstrumentationSpinlocks { get; private set; } = null!;
    public Config<bool> SchedInstrumentationSyscall { get; private set; } = null!;
    public Config<bool> SchedInstrumentationIrqhandler { get; private set; } = null!;
    public Config<bool> SchedInstrumentationHeap { get; private set; } = null!;
    public Config<bool> SchedInstrumentationWdog { get; private set; } = null!;
    public Config<bool> SchedInstrumentationDump { get; private set; } = null!;
    public Config<bool> SchedInstrumentationFunction { get; private set; } = null!;

    internal SchedPerformanceMonitoringMenu() : base("Performance Monitoring")
    {
        if (Symbols.FsProcfs.Value)
        {
            SchedIrqmonitor = this.Config<bool>("SCHED_IRQMONITOR")
                .Prompt("Enable IRQ monitoring")
                .Default(false)
                .Help("Enabling counting of interrupts from all interrupt sources.  These\ncounts will be available in the mounted procfs file systems at the\ntop-level file, \"irqs\".");
        }

        SchedCritmonitor = this.Config<bool>("SCHED_CRITMONITOR")
            .Prompt("Enable Critical Section monitoring")
            .Default(false)
            .Help("Enables logic that monitors the duration of time that a thread keeps\ninterrupts or pre-emption disabled.  These global locks can have\nnegative consequences to real time performance:  Disabling interrupts\nadds jitter in the time when an interrupt request is asserted until\nthe hardware can respond with the interrupt.  Disabling pre-emption\nadds jitter in the time from when the event is posted in the\ninterrupt handler until the task that responds to the event can run.");
        if (Symbols.SchedCritmonitor.Value)
        {
            Symbols.Irqcount.Value = true;
        }

        if (SchedCritmonitor.Value)
        {
            SchedCritmonitorMaxtimeThread = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_THREAD")
                .Prompt("THREAD max execution time")
                .Default(0)
                .Help("Thread execution time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_THREAD, or system will give a warning.\nFor debugging system latency, 0 means disabled.");

            SchedCritmonitorMaxtimeWqueue = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_WQUEUE")
                .Prompt("WORK queue max execution time")
                .Default(-1)
                .Help("Worker execution time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_WQUEUE, or system will give a warning.\nFor debugging system latency, 0 means disabled.");

            SchedCritmonitorMaxtimePreemption = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_PREEMPTION")
                .Prompt("Pre-emption (sched_lock) max holding time")
                .Default(static () => Symbols.SchedCritmonitorMaxtimeWqueue.Raw)
                .Help("Pre-emption holding time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_PREEMPTION, or system will give a warning.\nFor debugging system latency, 0 means disabled.");

            SchedCritmonitorMaxtimeCsection = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_CSECTION")
                .Prompt("Csection (enter_critical_section) max holding time")
                .Default(static () => Symbols.SchedCritmonitorMaxtimePreemption.Raw)
                .Help("Csection holding time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_CSECTION, or system will give a warning.\nFor debugging system latency, 0 means disabled.");

            SchedCritmonitorMaxtimeBusywait = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_BUSYWAIT")
                .Prompt("Critical section or spinlock max busy waiting time")
                .Default(-1)
                .Help("Busy waiting time to enter critical section or\nget spinlock should be smaller than\nSCHED_CRITMONITOR_MAXTIME_BUSYWAIT, or system will give a warning.\nFor debugging system latency, -1 means disabled.");

            SchedCritmonitorMaxtimeIrq = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_IRQ")
                .Prompt("IRQ max execution time")
                .Default(static () => Symbols.SchedCritmonitorMaxtimeCsection.Raw)
                .Help("IRQ handler execution time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_IRQ, or system will give a warning.\nFor debugging system latency, 0 means disabled.");

            SchedCritmonitorMaxtimeWdog = this.Config<int>("SCHED_CRITMONITOR_MAXTIME_WDOG")
                .Prompt("WDOG callback max execution time")
                .Default(static () => Symbols.SchedCritmonitorMaxtimeIrq.Raw)
                .Help("Wdog callback execution time should be smaller than\nSCHED_CRITMONITOR_MAXTIME_WDOG, or system will give a warning.\nFor debugging system latency, 0 means disabled.");
        }

        if (Symbols.SchedCritmonitorMaxtimeThread.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimeWdog.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimeWqueue.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimePreemption.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimeCsection.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimeBusywait.Raw > RuleValue.From("0") | Symbols.SchedCritmonitorMaxtimeIrq.Raw > RuleValue.From("0"))
        {
            SchedCritmonitorMaxtimePanic = this.Config<bool>("SCHED_CRITMONITOR_MAXTIME_PANIC")
                .Prompt("Monitor timeout panic")
                .Default(false)
                .Help("If this option is enabled, a panic will be triggered when\nIRQ/WQUEUE/PREEMPTION execution time exceeds SCHED_CRITMONITOR_MAXTIME_xxx");
        }

        SelectedSelectCpuLoadClockSource = this.Choice<SelectCpuLoadClockSource>(choice =>
        {
            choice.Prompt("Select CPU load clock source");
            choice.Default(SelectCpuLoadClockSource.None);
            choice.Help("If this option is selected, the timer interrupt handler will monitor\nif the system is IDLE or busy at the time of that the timer interrupt\noccurs.  This is a very coarse measurement, but over a period of time,\nit can very accurately determine the percentage of the time that the\nCPU is IDLE.\n\nThe statistics collected in this could be used, for example, in the\nPROCFS file system to provide CPU load measurements when read.\n\nNote that in tickless mode of operation (SCHED_TICKLESS) there is\nno system timer interrupt and CPU load measurements will not be\npossible unless you provide an alternative clock to drive the\nsampling and select SCHED_CPULOAD_EXTCLK.");

            choice.Option(SelectCpuLoadClockSource.None, "SCHED_CPULOAD_NONE", "None CPU load clock source")
                .Help("If this option is enabled, the system will not support CPU load\nmeasurement.");

            choice.Option(SelectCpuLoadClockSource.Sysclk, "SCHED_CPULOAD_SYSCLK", "Use system clock")
                .Help("If this option is enabled, the system clock is used for cpu load\nmeasurement by default.\n\nThere is a serious issue for the accuracy of measurements if the\nsystem clock is used, however.  NuttX threads are often started at\nthe time of the system timer expiration.  Others may be stopped at\nthe time of the system timer expiration (if round-robin time-slicing\nis enabled).  Such thread behavior occurs synchronously with the\nsystem timer and, hence, is not randomly sampled.  As a consequence,\nthe CPU load attributed to these threads that run synchronously with\nthey system timer may be grossly in error.\nThe CPU load measurements are determined by sampling the active\ntasks periodically at the occurrence to a timer expiration.\nIf tickless is enabled, SYSCLK should not be used. Its error will be\nvery large, and using it for analysis will lead to wrong conclusions.");

            choice.Option(SelectCpuLoadClockSource.Extclk, "SCHED_CPULOAD_EXTCLK", "Use external clock")
                .Help("There is a serious issue for the accuracy of measurements if the\nsystem clock is used, however.  NuttX threads are often started at\nthe time of the system timer expiration.  Others may be stopped at\nthe time of the system timer expiration (if round-robin time-slicing\nis enabled).  Such thread behavior occurs synchronously with the\nsystem timer and, hence, is not randomly sampled.  As a consequence,\nthe CPU load attributed to these threads that run synchronously with\nthey system timer may be grossly in error.\n\nThe solution is to use some other clock that runs at a different\nrate and has timer expirations that are asynchronous with the\nsystem timer.  Then truly accurate load measurements can be\nachieved.  This option enables use of such an \"external\" clock.  The\nimplementation of the clock must be provided by platform-specific\nlogic; that platform-specific logic must call the system function\nnxsched_process_cpuload_ticks() at each timer expiration with interrupts\ndisabled.");

            if (Symbols.SchedCritmonitorMaxtimeThread.Raw >= RuleValue.From("0"))
            {
                choice.Option(SelectCpuLoadClockSource.Critmonitor, "SCHED_CPULOAD_CRITMONITOR", "Use critical monitor")
                    .Help("Use the perfcounter in the core of the chip as a counter, no need to\nuse an external timer. Need to depend on SCHED_CRITMONITOR.\nWhen the task is suspended, call nxsched_critmon_cpuload_ticks to count\nthe recent running time of the task");
            }
        });

        SchedCpuloadTickspersec = this.Config<int>("SCHED_CPULOAD_TICKSPERSEC")
            .Prompt("CPU load sampling clock frequency(HZ)")
            .Default(100)
            .Help("CPU load sampling clock frequency, in HZ. Use sysclk clock source,\nuse wdt, EXTCLK clock source, use an external timer.\nThe default value of 100 corresponds to a 100Hz clock.  NOTE:\nthat 100Hz is the default frequency of the system time and, hence,\nthe worst possible choice in most cases.");

        if (SelectedSelectCpuLoadClockSource.Is(SelectCpuLoadClockSource.Extclk))
        {
            SelectedSelectCpuLoadTimer = this.Choice<SelectCpuLoadTimer>(choice =>
            {
                choice.Prompt("Select CPU load timer");
                choice.Default(SelectCpuLoadTimer.Oneshot);

                choice.Option(SelectCpuLoadTimer.Oneshot, "CPULOAD_ONESHOT", "Use Oneshot timer")
                    .Help("Use an MCU-specific oneshot timer as the external clock.  The\noneshot timer must be configured by board specific logic which must\nthen call:\n\n        void nxsched_oneshot_extclk(FAR struct oneshot_lowerhalf_s *lower);\n\nTo start the CPU load measurement. See include/nuttx/clock.h\n\nNOTE that in this configuration, CONFIG_SCHED_CPULOAD_TICKSPERSEC is\nthe sample rate that will be accomplished by programming the oneshot\ntime repeatedly.  If CPULOAD_ONESHOT_ENTROPY is also selected, then\nthe underly frequency driving the oneshot timer must be\nsignificantly faster than CONFIG_SCHED_CPULOAD_TICKSPERSE to permit\nprecise modulation the sample periods.");

                choice.Option(SelectCpuLoadTimer.Period, "CPULOAD_PERIOD", "Use Period timer")
                    .Help("Use an MCU-specific period timer as the external clock.  The\nperiod timer must be configured by board specific logic which must\nthen call:\n\n        void nxsched_period_extclk(FAR struct timer_lowerhalf_s *lower);\n\nTo start the CPU load measurement. See include/nuttx/clock.h\n\nNOTE that in this configuration, CONFIG_SCHED_CPULOAD_TICKSPERSEC is\nthe sample rate that will be accomplished by programming the period\ntime.");
            });

            CpuloadEntropy = this.Config<int>("CPULOAD_ENTROPY")
                .Prompt("Bits of entropy")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"))
                .Help("This is the number of bits of entropy that will be applied. The\noneshot will be set to this interval:\n\n        CPULOAD_ONESHOT_NOMINAL - (CPULOAD_ONESHOT_ENTROPY / 2) +\n        error + nrand(CPULOAD_ONESHOT_ENTROPY)\n\nWhere\n\n        CPULOAD_ONESHOT_NOMINAL is the nominal sample interval implied\n        by CONFIG_SCHED_CPULOAD_TICKSPERSEC in units of microseconds.\n        CPULOAD_ONESHOT_ENTROPY is (1 << CONFIG_CPULOAD_ENTROPY),\n        and 'error' is an error value that is retained from interval to\n        interval so that although individual intervals are randomized,\n        the average will still be CONFIG_SCHED_CPULOAD_TICKSPERSEC.\n\nThis special value of zero disables entropy.");
        }

        if (!SelectedSelectCpuLoadClockSource.Is(SelectCpuLoadClockSource.None))
        {
            SchedCpuloadTimeconstant = this.Config<int>("SCHED_CPULOAD_TIMECONSTANT")
                .Prompt("CPU load time constant")
                .Default(2)
                .Help("The accumulated CPU count is divided by two when the accumulated\ntick count exceeds this time constant.  This time constant is in\nunits of seconds.");
        }

        SchedProfileTickspersec = this.Config<int>("SCHED_PROFILE_TICKSPERSEC")
            .Prompt("Profile sampling rate")
            .Default(1000)
            .Help("This is the frequency at which the profil function will sample the\nrunning program. The default is 1000Hz.");

        SchedInstrumentation = this.Config<bool>("SCHED_INSTRUMENTATION", isMenu: true)
            .Prompt("System performance monitor hooks")
            .Default(false)
            .Help("Enables instrumentation in scheduler to monitor system performance.\nIf enabled, then the board-specific logic must provide the following\nfunctions (see include/sched.h):\n\n        void sched_note_start(FAR struct tcb_s *tcb);\n        void sched_note_stop(FAR struct tcb_s *tcb);\n\nIf CONFIG_SMP is enabled, then these additional interfaces are\nexpected:\n\n        void sched_note_cpu_start(FAR struct tcb_s *tcb, int cpu);\n        void sched_note_cpu_started(FAR struct tcb_s *tcb);");

        if (SchedInstrumentation.Value)
        {
            if (Symbols.Smp.Value && Symbols.SchedInstrumentationFilter.Value)
            {
                SchedInstrumentationCpuset = this.Config<Hex>("SCHED_INSTRUMENTATION_CPUSET")
                    .Prompt("CPU bit set")
                    .Default(static () => RuleValue.From("0xffff"))
                    .Help("Monitor only CPUs in the bitset.  Bit 0=CPU0, Bit1=CPU1, etc.");
            }

            SchedInstrumentationFilter = this.Config<bool>("SCHED_INSTRUMENTATION_FILTER")
                .Prompt("Instrumentation filter")
                .Default(false)
                .Help("Enables the filter logic for the instrumentation. If this option\nis enabled, the instrumentation data passed to sched_note_add()\ncan be filtered by syscall and IRQ number.\nThe filter logic can be configured by sched_note_filter APIs defined in\ninclude/nuttx/sched_note.h.");

            if (SchedInstrumentationFilter.Value)
            {
                SchedInstrumentationFilterDefaultMode = this.Config<Hex>("SCHED_INSTRUMENTATION_FILTER_DEFAULT_MODE")
                    .Prompt("Default instrumentation filter mode")
                    .Default(static () => RuleValue.From("0x3f"))
                    .Help("Default mode of the instrumentation filter logic.\n        Bit 0 = Enable instrumentation\n        Bit 1 = Enable switch instrumentation\n        Bit 2 = Enable syscall instrumentation\n        Bit 3 = Enable IRQ instrumentation\n        Bit 4 = Enable dump instrumentation\n        Bit 5 = Enable collecting syscall arguments");
            }

            SchedInstrumentationSwitch = this.Config<bool>("SCHED_INSTRUMENTATION_SWITCH")
                .Prompt("Use note switch for instrumentation")
                .Default(false)
                .Help("Use note switch for instrumentation.\n\n        void sched_note_suspend(FAR struct tcb_s *tcb);\n        void sched_note_resume(FAR struct tcb_s *tcb);\n\nIf CONFIG_SMP is enabled, then these additional interfaces are\nexpected:\n\n        void sched_note_cpu_pause(FAR struct tcb_s *tcb, int cpu);\n        void sched_note_cpu_paused(FAR struct tcb_s *tcb);\n        void sched_note_cpu_resume(FAR struct tcb_s *tcb, int cpu);\n        void sched_note_cpu_resumed(FAR struct tcb_s *tcb);\n\nNOTE: These are internal OS interfaces and are called at very\ncritical locations in the OS. There is very little that can be\ndone in these interfaces.  For example, normal devices may not be\nused; syslog output cannot be performed.");

            SchedInstrumentationPreemption = this.Config<bool>("SCHED_INSTRUMENTATION_PREEMPTION")
                .Prompt("Preemption monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for changes to pre-emption state.  Board-\nspecific logic must provide this additional logic.\n\n        void sched_note_preemption(FAR struct tcb_s *tcb, bool state);");

            SchedInstrumentationCsection = this.Config<bool>("SCHED_INSTRUMENTATION_CSECTION")
                .Prompt("Critical section monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for entry and exit from critical sections.\nInterrupts are disabled while within a critical section.  Board-\nspecific logic must provide this additional logic.\n\n        void sched_note_csection(FAR struct tcb_s *tcb, bool state);");
            if (Symbols.SchedInstrumentationCsection.Value)
            {
                Symbols.Irqcount.Value = true;
            }

            SchedInstrumentationSpinlocks = this.Config<bool>("SCHED_INSTRUMENTATION_SPINLOCKS")
                .Prompt("Spinlock monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for spinlock state.  Board-specific logic\nmust provide this additional logic.\n\nvoid sched_note_spinlock(FAR struct tcb_s *tcb, FAR volatile spinlock_t *spinlock, int type)");

            if (Symbols.ArchHaveSyscallHooks.Value)
            {
                SchedInstrumentationSyscall = this.Config<bool>("SCHED_INSTRUMENTATION_SYSCALL")
                    .Prompt("System call monitor hooks")
                    .Default(false)
                    .Help("Enables additional hooks for entry and exit from system call.\nBoard-specific logic must provide this additional logic.\n\n        void sched_note_syscall_enter(int nr, int argc, ...);\n        void sched_note_syscall_leave(int nr, uintptr_t result);");
            }

            SchedInstrumentationIrqhandler = this.Config<bool>("SCHED_INSTRUMENTATION_IRQHANDLER")
                .Prompt("Interrupt handler monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for interrupt handler. Board-specific logic\nmust provide this additional logic.\n\n        void sched_note_irqhandler(int irq, FAR void *handler, bool enter);");

            SchedInstrumentationHeap = this.Config<bool>("SCHED_INSTRUMENTATION_HEAP")
                .Prompt("Heap monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for heap allocation.\n\n        void sched_note_heap(uint8_t event, FAR void* heap, FAR void *mem, size_t size, size_t curused);");

            SchedInstrumentationWdog = this.Config<bool>("SCHED_INSTRUMENTATION_WDOG")
                .Prompt("Watchdog timer monitor hooks")
                .Default(false)
                .Help("Enables additional hooks for watchdog timer.\n\n        void sched_note_wdog(uint8_t event, FAR void *handler, FAR const void *arg);");

            SchedInstrumentationDump = this.Config<bool>("SCHED_INSTRUMENTATION_DUMP")
                .Prompt("Use note dump for instrumentation")
                .Default(false)
                .Help("Use note dump for instrumentation.\n\n        void sched_note_event_ip(uint32_t tag, uintptr_t ip, uint8_t event, FAR const void *buf, size_t len);\n        void sched_note_vprintf_ip(uint32_t tag, uintptr_t ip, FAR const char *fmt, uint32_t type, va_list va) printf_like(3, 0);\n        void sched_note_printf_ip(uint32_t tag, uintptr_t ip, FAR const char *fmt, uint32_t type, ...) printf_like(3, 5);");

            SchedInstrumentationFunction = this.Config<bool>("SCHED_INSTRUMENTATION_FUNCTION")
                .Prompt("Enable function auto-tracing")
                .Default(false)
                .Help("After enabling this option, you can automatically trace the function instrumentation without adding tracepoint manually.\nThis is similar to the Function Trace effect of the linux kernel\nAdd CFLAGS += -finstrument-functions to the makefile to track the required modules.\nThe following compilation option can exclude files that do not want to be tracked in this module\nCFLAGS += -finstrument-functions-exclude-file-list=xxx\nThe following compilation option can exclude functions that do not want to be tracked in this module\nCFLAGS += -finstrument-functions-exclude-function-list=xxx\nFor a more detailed description of compilation options,\nrefer to the \"Program Instrumentation Options\" chapter in the gcc documentation");
        }
    }
}

internal sealed class SchedSystemAutoInstrumentationMenu : Menu
{
    public Config<int> SchedStackRecord { get; private set; } = null!;

    internal SchedSystemAutoInstrumentationMenu() : base("System Auto Instrumentation")
    {
        SchedStackRecord = this.Config<int>("SCHED_STACK_RECORD")
            .Prompt("Maximum stack backtrace to record")
            .Default(0)
            .Help("Specifies the maximum number of stack backtrace to record in the\nTCB.  Useful if scheduler instrumentation is selected.  Set to zero\nto disable.Through instrumentation, record the backtrace at\nthe deepest point in the stack.");
    }
}

internal sealed class SchedFilesAndIOMenu : Menu
{
    public Config<bool> DevConsole { get; private set; } = null!;
    public Config<bool> FdcloneDisable { get; private set; } = null!;
    public Config<bool> FdcloneStdio { get; private set; } = null!;
    public Config<int> NfileDescriptorsPerBlock { get; private set; } = null!;
    public Config<bool> FileStream { get; private set; } = null!;

    internal SchedFilesAndIOMenu() : base("Files and I/O")
    {
        DevConsole = this.Config<bool>("DEV_CONSOLE")
            .Prompt("Enable /dev/console")
            .Default(true)
            .Help("Set if architecture-specific logic provides /dev/console at boot-up\ntime.  Enables stdout, stderr, stdin in the start-up application.\n\nYou need this setting if your console device is ready at boot time.\nFor example, if you are using a serial console, then /dev/console\n(aka, /dev/ttyS0) will be available when the application first starts.\n\nYou must not select DEV_CONSOLE if you console device comes up later\nand is not ready until after the application starts.  At this time,\nthe only console device that behaves this way is a USB serial console.\nWhen the application first starts, the USB is (probably) not yet\nconnected and /dev/console will not be created until later when the\nhost connects to the USB console.");

        FdcloneDisable = this.Config<bool>("FDCLONE_DISABLE")
            .Prompt("Disable cloning of file descriptors")
            .Default(false)
            .Help("Disable cloning of all file descriptors by task_create() when a new\nask is started.  If set, all files/drivers will appear to be closed\nin the new task.");

        FdcloneStdio = this.Config<bool>("FDCLONE_STDIO")
            .Prompt("Disable clone file descriptors without stdio")
            .Default(false)
            .Help("Disable cloning of all but the first three file descriptors (stdin,\nstdout, stderr) by task_create() when a new task is started. If set,\nall files/drivers will appear to be closed in the new task except\nfor stdin, stdout, and stderr.");

        NfileDescriptorsPerBlock = this.Config<int>("NFILE_DESCRIPTORS_PER_BLOCK")
            .Prompt("The number of file descriptors per block")
            .Default(8)
            .Range(static () => RuleValue.From("3"), static () => RuleValue.From("99999"))
            .Help("The number of file descriptors per block(one for each open)");

        FileStream = this.Config<bool>("FILE_STREAM")
            .Prompt("Enable FILE stream")
            .Default(static () => !Symbols.DefaultSmall.Value)
            .Help("Enable the standard buffered input/output support");
    }
}

internal sealed class SchedRtosHooksMenu : Menu
{
    public Config<bool> BoardEarlyInitialize { get; private set; } = null!;
    public Config<bool> BoardLateInitialize { get; private set; } = null!;
    public Config<int> BoardInitthreadStacksize { get; private set; } = null!;
    public Config<int> BoardInitthreadPriority { get; private set; } = null!;

    internal SchedRtosHooksMenu() : base("RTOS hooks")
    {
        BoardEarlyInitialize = this.Config<bool>("BOARD_EARLY_INITIALIZE")
            .Prompt("Custom board early initialization")
            .Default(false)
            .Help("There are three points in time where you can insert custom,\nboard-specific initialization logic:\n\n1) <arch>_board_initialize():  This function is used only for\ninitialization of very low-level things like configuration of\nGPIO pins, power setting.  The OS has not been initialized\nat this point, so you cannot allocate memory or initialize\ndevice drivers at this phase.\n\n2) The next level of initialization is performed by a call to\nup_initialize() (in arch/<arch>/src/common/up_initialize.c).\nThe OS has been initialized at this point and it is okay to\ninitialize drivers in this phase.\n\nAt this same point in time, the OS will also call a board-\nspecific initialization function named board_early_initialize()\nif CONFIG_BOARD_EARLY_INITIALIZE is selected.  The context in\nwhich board_early_initialize() executes is suitable for early\ninitialization of most, simple device drivers and is a logical,\nboard-specific extension of up_initialize().\n\nboard_early_initialize() runs on the startup, initialization thread.\nSome initialization operations cannot be performed on the start-up,\ninitialization thread.  That is because the initialization thread\ncannot wait for event.  Waiting may be required, for example, to\nmount a file system or or initialize a device such as an SD card.\nFor this reason, such driver initialize must be deferred to\nboard_late_initialize().\n\n3) And, finally, just before the user application code starts.\n\nIf CONFIG_BOARD_LATE_INITIALIZE is selected, then an additional\ninitialization call will be performed in the boot-up sequence to a\nfunction called board_late_initialize().  board_late_initialize()\nwill be called after up_initialize() is called and just before the\nmain application is started.  This additional initialization\nphase may be used, for example, to initialize more complex,\nboard-specific device drivers.\n\nWaiting for events, use of I2C, SPI, etc are permissible in the\ncontext of board_late_initialize().  That is because\nboard_late_initialize() will run on a temporary, internal kernel\nthread.");

        BoardLateInitialize = this.Config<bool>("BOARD_LATE_INITIALIZE")
            .Prompt("Custom board late initialization")
            .Default(true)
            .Help("There are three points in time where you can insert custom,\nboard-specific initialization logic:\n\n1) <arch>_board_initialize():  This function is used only for\ninitialization of very low-level things like configuration of\nGPIO pins, power setting.  The OS has not been initialized\nat this point, so you cannot allocate memory or initialize\ndevice drivers at this phase.\n\n2) The next level of initialization is performed by a call to\nup_initialize() (in arch/<arch>/src/common/up_initialize.c).\nThe OS has been initialized at this point and it is okay to\ninitialize drivers in this phase.\n\nAt this same point in time, the OS will also call a board-\nspecific initialization function named board_early_initialize()\nif CONFIG_BOARD_EARLY_INITIALIZE is selected.  The context in\nwhich board_early_initialize() executes is suitable for early\ninitialization of most, simple device drivers and is a logical,\nboard-specific extension of up_initialize().\n\nboard_early_initialize() runs on the startup, initialization thread.\nSome initialization operations cannot be performed on the start-up,\ninitialization thread.  That is because the initialization thread\ncannot wait for event.  Waiting may be required, for example, to\nmount a file system or or initialize a device such as an SD card.\nFor this reason, such driver initialize must be deferred to\nboard_late_initialize().\n\n3) And, finally, just before the user application code starts.\n\nIf CONFIG_BOARD_LATE_INITIALIZE is selected, then an additional\ninitialization call will be performed in the boot-up sequence to a\nfunction called board_late_initialize().  board_late_initialize()\nwill be called after up_initialize() is called and just before the\nmain application is started.  This additional initialization\nphase may be used, for example, to initialize more complex,\nboard-specific device drivers.\n\nWaiting for events, use of I2C, SPI, etc are permissible in the\ncontext of board_late_initialize().  That is because\nboard_late_initialize() will run on a temporary, internal kernel\nthread.");

        if (BoardLateInitialize.Value)
        {
            BoardInitthreadStacksize = this.Config<int>("BOARD_INITTHREAD_STACKSIZE")
                .Prompt("Board initialization thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("The size of the stack to allocate when starting the board\ninitialization thread.");

            BoardInitthreadPriority = this.Config<int>("BOARD_INITTHREAD_PRIORITY")
                .Prompt("Board initialization thread priority")
                .Default(240)
                .Help("The priority of the board initialization thread.  This priority is\nnot a critical setting.  No other application threads will be\nstarted until the board initialization is completed.  Hence, there\nis very little competition for the CPU.");
        }
    }
}

internal sealed class SchedSignalConfigurationMenu : Menu
{
    public enum SignalSupportLevel { EnableAllSignals, EnablePartialSignals, DisableAllSignals }
    public Choice<SignalSupportLevel> SelectedSignalSupportLevel { get; private set; } = null!;
    public Config<int> SigPreallocActions { get; private set; } = null!;
    public Config<int> SigAllocActions { get; private set; } = null!;
    public Config<int> SigPreallocIrqActions { get; private set; } = null!;
    public Config<bool> SigEvthread { get; private set; } = null!;
    public Config<bool> SigEvthreadHpwork { get; private set; } = null!;
    public Config<bool> SigDefault { get; private set; } = null!;
    public Config<bool> SigSigkillAction { get; private set; } = null!;
    public Config<bool> SigSigusr1Action { get; private set; } = null!;
    public Config<bool> SigSigusr2Action { get; private set; } = null!;
    public Config<bool> SigSigpipeAction { get; private set; } = null!;
    public Config<bool> SigSigalrmAction { get; private set; } = null!;
    public Config<bool> SigSigstopAction { get; private set; } = null!;
    public Config<bool> SigSigprofAction { get; private set; } = null!;
    public Config<bool> SigSigpollAction { get; private set; } = null!;
    public Config<bool> SigSigurgAction { get; private set; } = null!;

    internal SchedSignalConfigurationMenu() : base("Signal Configuration")
    {
        SelectedSignalSupportLevel = this.Choice<SignalSupportLevel>(choice =>
        {
            choice.Prompt("Signal support level");
            choice.Default(SignalSupportLevel.EnableAllSignals, when: static () => !Symbols.DefaultSmall.Value);
            choice.Default(SignalSupportLevel.EnablePartialSignals, when: static () => Symbols.DefaultSmall.Value);

            choice.Option(SignalSupportLevel.EnableAllSignals, "ENABLE_ALL_SIGNALS", "Enable full signal support")
                .Help("Enable full POSIX signal support, including signal handling,\nthread cancellation, timers, and process-related notifications.\n\nThis option provides the most complete signal functionality,\nbut increases code size and resource usage.\n\nTypical use cases:\n  - Applications relying on POSIX signals or timers\n  - Systems where memory and CPU resources are sufficient");

            choice.Option(SignalSupportLevel.EnablePartialSignals, "ENABLE_PARTIAL_SIGNALS", "Enable partial signal support")
                .Help("Disable process-related signal functionality while keeping\nbasic signal handling support.\n\nThis option provides a balance between reduced resource usage\nand limited signal functionality.\n\nTypical use cases:\n  - Applications using basic signals without fork/exec\n  - Resource-constrained real-time systems");

            choice.Option(SignalSupportLevel.DisableAllSignals, "DISABLE_ALL_SIGNALS", "Disable all signal support")
                .Help("Disable all signal-related functionality, including signal\nhandling, thread cancellation, timers, and process-related\nnotifications.\n\nThis option provides the smallest footprint and maximum\nresource savings.\n\nTypical use cases:\n  - Hard real-time or safety-critical systems\n  - Applications that do not use POSIX signals or timers");
            if (choice.Is(SignalSupportLevel.DisableAllSignals))
            {
                Symbols.DisableMqueueNotification.Value = true;
            }
        });

        SigPreallocActions = this.Config<int>("SIG_PREALLOC_ACTIONS")
            .Prompt("Number of pre-allocated sigactions")
            .Default(4)
            .Help("The number of pre-allocated sigaction structures.");

        SigAllocActions = this.Config<int>("SIG_ALLOC_ACTIONS")
            .Prompt("Num of sigactions to allocate per time")
            .Default(1)
            .Help("The number of sigactions to allocate per time. Note that\nif this number is larger than 1, the allocation won't be\nreturned to the heap but kept in a free list for reuse.");

        SigPreallocIrqActions = this.Config<int>("SIG_PREALLOC_IRQ_ACTIONS")
            .Prompt("Number of pre-allocated irq actions")
            .Default(4, when: static () => Symbols.DefaultSmall.Value)
            .Default(8, when: static () => !Symbols.DefaultSmall.Value)
            .Help("The number of pre-allocated irq action structures.");

        if (!Symbols.BuildKernel.Value && Symbols.SchedWorkqueue.Value)
        {
            SigEvthread = this.Config<bool>("SIG_EVTHREAD")
                .Prompt("Support SIGEV_THREAD")
                .Default(false)
                .Help("Built in support for the SIGEV_THREAD signal deliver method.\n\nNOTE: The current implementation uses a work queue to notify the\nclient.  This, however, would only work in the FLAT build.  A\ndifferent mechanism would need to be development to support this\nfeature on the PROTECTED or KERNEL build.");
            if (Symbols.SigEvthread.Value)
            {
                if (Symbols.BuildProtected.Value)
                {
                    Symbols.LibcUsrwork.Value = true;
                }
            }
        }

        if (SigEvthread.Value && Symbols.SchedHpwork.Value)
        {
            SigEvthreadHpwork = this.Config<bool>("SIG_EVTHREAD_HPWORK")
                .Prompt("SIGEV_EVTHREAD use HPWORK")
                .Default(false)
                .Help("if selected, SIGEV_THREAD will use the high priority work queue.\nIf not, it will use the low priority work queue (if available).\n\nREVISIT:  This solution is non-optimal.  Some notifications should\nbe high priority and others should be lower priority.  Ideally, you\nshould be able to determine which work queue is used on a\nnotification-by-notification basis.");
        }

        SigDefault = this.Config<bool>("SIG_DEFAULT", isMenu: true)
            .Prompt("Default signal actions")
            .Default(false)
            .Help("Enable to support default signal actions.");

        if (SigDefault.Value)
        {
            this.Comment("Per-signal Default Actions");

            SigSigkillAction = this.Config<bool>("SIG_SIGKILL_ACTION")
                .Prompt("Enable all SIGKILL signals")
                .Default(true)
                .Help("Enable the default action for SIGHUP SIGILL SIGTRAP SIGABRT SIGBUS\nSIGFPE SIGINT SIGKILL SIGSEGV SIGQUIT SIGTERM SIGXCPU  SIGXFSZ and\nSIGSYS (terminate the task).");

            SigSigusr1Action = this.Config<bool>("SIG_SIGUSR1_ACTION")
                .Prompt("SIGUSR1")
                .Default(false)
                .Help("Enable the default action for SIGUSR1 (terminate the task)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGUSR1.");

            SigSigusr2Action = this.Config<bool>("SIG_SIGUSR2_ACTION")
                .Prompt("SIGUSR2")
                .Default(false)
                .Help("Enable the default action for SIGUSR2 (terminate the task)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGUSR2.");

            SigSigpipeAction = this.Config<bool>("SIG_SIGPIPE_ACTION")
                .Prompt("SIGPIPE")
                .Default(false)
                .Help("Enable the default action for SIGPIPE (terminate the task).");

            SigSigalrmAction = this.Config<bool>("SIG_SIGALRM_ACTION")
                .Prompt("SIGALRM SIGVTALRM")
                .Default(false)
                .Help("Enable the default action for SIGALRM AND SIGVTALRM(terminate the task)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGALRM.");

            SigSigstopAction = this.Config<bool>("SIG_SIGSTOP_ACTION")
                .Prompt("SIGSTOP SIGTSTP SIGCONT SIGTTIN SIGTTOU")
                .Default(true)
                .Help("Enable the default action for SIGSTOP SIGTSTP SIGCONT SIGTTIN SIGTTOU\n(suspend the task) and SIGCONT (resume the task).");

            SigSigprofAction = this.Config<bool>("SIG_SIGPROF_ACTION")
                .Prompt("SIGPROF")
                .Default(false)
                .Help("Enable the default action for SIGPROF (nxsig_abnormal_termination)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGPROF.");

            if (Symbols.FsAio.Value)
            {
                SigSigpollAction = this.Config<bool>("SIG_SIGPOLL_ACTION")
                    .Prompt("SIGPOLL")
                    .Default(false)
                    .Help("Enable the default action for SIGPOLL (terminate the task)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGPOLL.");
            }

            SigSigurgAction = this.Config<bool>("SIG_SIGURG_ACTION")
                .Prompt("SIGURG")
                .Default(false)
                .Help("Enable the default action for SIGURG (ignore the signal)\nMake sure that your applications are expecting this POSIX behavior.\nBackward compatible behavior would require that the application use\nsigaction() to ignore SIGURG.");
        }
    }
}

internal sealed class SchedMessageQueueOptionsMenu : Menu
{
    public Config<int> PreallocMqMsgs { get; private set; } = null!;
    public Config<int> PreallocMqIrqMsgs { get; private set; } = null!;
    public Config<int> MqMaxmsgsize { get; private set; } = null!;
    public Config<bool> DisableMqueueNotification { get; private set; } = null!;

    internal SchedMessageQueueOptionsMenu() : base("Message Queue Options")
    {
        PreallocMqMsgs = this.Config<int>("PREALLOC_MQ_MSGS")
            .Prompt("Number of pre-allocated messages")
            .Default(4, when: static () => Symbols.DefaultSmall.Value)
            .Default(8, when: static () => !Symbols.DefaultSmall.Value)
            .Help("The number of pre-allocated message structures.  The system manages\na pool of preallocated message structures to minimize dynamic allocations");

        PreallocMqIrqMsgs = this.Config<int>("PREALLOC_MQ_IRQ_MSGS")
            .Prompt("Number of pre-allocated irq messages")
            .Default(4, when: static () => Symbols.DefaultSmall.Value)
            .Default(8, when: static () => !Symbols.DefaultSmall.Value)
            .Help("The number of pre-allocated irq message structures.");

        MqMaxmsgsize = this.Config<int>("MQ_MAXMSGSIZE")
            .Prompt("Maximum message size")
            .Default(32)
            .Help("Message structures are allocated with a fixed payload size given by this\nsetting (does not include other message structure overhead.");

        DisableMqueueNotification = this.Config<bool>("DISABLE_MQUEUE_NOTIFICATION")
            .Prompt("Disable POSIX message queue notification")
            .Default(static () => Symbols.DefaultSmall.Value)
            .Help("Disable POSIX message queue notification");
    }
}

internal sealed class SchedWorkQueueSupportMenu : Menu
{
    public Config<bool> SchedWorkqueue { get; private set; } = null!;
    public Config<bool> WqueueNotifier { get; private set; } = null!;
    public Config<bool> SchedHpwork { get; private set; } = null!;
    public Config<int> SchedHpnthreads { get; private set; } = null!;
    public Config<int> SchedHpworkpriority { get; private set; } = null!;
    public Config<int> SchedHpworkstacksize { get; private set; } = null!;
    public Config<string> SchedHpworkstacksection { get; private set; } = null!;
    public Config<bool> SchedLpwork { get; private set; } = null!;
    public Config<int> SchedLpnthreads { get; private set; } = null!;
    public Config<int> SchedLpworkpriority { get; private set; } = null!;
    public Config<int> SchedLpworkpriomax { get; private set; } = null!;
    public Config<int> SchedLpworkstacksize { get; private set; } = null!;
    public Config<string> SchedLpworkstacksection { get; private set; } = null!;

    internal SchedWorkQueueSupportMenu() : base("Work queue support")
    {
        SchedWorkqueue = this.Config<bool>("SCHED_WORKQUEUE")
            .Prompt("Enable worker thread")
            .Default(false)
            .Help("Create dedicated \"worker\" threads to handle delayed or asynchronous\nprocessing.");

        if (SchedWorkqueue.Value)
        {
            WqueueNotifier = this.Config<bool>("WQUEUE_NOTIFIER")
                .Prompt("Generic work notifier")
                .Default(false)
                .Help("Enable building of work queue notifier logic that will execute a\nworker function an event occurs.  This is is a general purpose\nnotifier, but was developed specifically to support poll() logic\nwhere the poll must wait for an resources to become available.");
        }

        SchedHpwork = this.Config<bool>("SCHED_HPWORK")
            .Prompt("High priority (kernel) worker thread")
            .Default(false)
            .Help("Create a dedicated high-priority \"worker\" thread to handle delayed\nprocessing from interrupt handlers.  This feature is required for\nsome drivers but, if there are no complaints, can be safely\ndisabled.  The high priority worker thread also performs garbage\ncollection -- completing any delayed memory deallocations from\ninterrupt handlers.  If the high-priority worker thread is disabled,\nthen that clean up will be performed either by (1) the low-priority\nworker thread, if enabled, and if not (2) the IDLE thread instead\n(which runs at the lowest of priority and may not be appropriate if\nmemory reclamation is of high priority)\n\nFor other, less-critical asynchronous or delayed process, the\nlow-priority worker thread is recommended.");
        if (Symbols.SchedHpwork.Value)
        {
            Symbols.SchedWorkqueue.Value = true;
        }

        if (SchedHpwork.Value)
        {
            SchedHpnthreads = this.Config<int>("SCHED_HPNTHREADS")
                .Prompt("Number of high-priority worker threads")
                .Default(1)
                .Help("This options selects multiple, high-priority threads.  This is\nessentially a \"thread pool\" that provides multi-threaded servicing\nof the high-priority work queue.  This breaks the serialization\nof the \"queue\" (hence, it is no longer a queue at all).\n\nCAUTION: Some drivers may use the work queue to serialize\noperations.  They may also use the high-priority work queue if it is\navailable.  If there are multiple high-priority worker threads, then\nthis can result in the loss of that serialization.  There may be\nconcurrent driver operations running on different HP threads and\nthis could lead to a failure.  You may need to visit the use of the\nHP work queue on your configuration is you select\nCONFIG_SCHED_HPNTHREADS > 1");

            SchedHpworkpriority = this.Config<int>("SCHED_HPWORKPRIORITY")
                .Prompt("High priority worker thread priority")
                .Default(224)
                .Help("The execution priority of the higher priority worker thread.\n\nThe higher priority worker thread is intended to serve as the\n\"bottom\" half for device drivers.  As a consequence it must run at\na very high, fixed priority.  Typically, it should be the highest\npriority thread in your system.  Default: 224\n\nFor lower priority, application oriented worker thread support,\nplease consider enabling the lower priority work queue.  The lower\npriority work queue runs at a lower priority, of course, but has\nthe added advantage that it supports \"priority inheritance\" (if\nPRIORITY_INHERITANCE is also selected):  The priority of the lower\npriority worker thread can then be adjusted to match the highest\npriority client.");

            SchedHpworkstacksize = this.Config<int>("SCHED_HPWORKSTACKSIZE")
                .Prompt("High priority worker thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("The stack size allocated for the worker thread.  Default: 2K.");

            SchedHpworkstacksection = this.Config<string>("SCHED_HPWORKSTACKSECTION")
                .Prompt("The section where hpwork stack is located")
                .Default("")
                .Help("The section where hpwork stack is located.");
        }

        SchedLpwork = this.Config<bool>("SCHED_LPWORK")
            .Prompt("Low priority (kernel) worker thread")
            .Default(false)
            .Help("If SCHED_LPWORK is defined then a lower-priority work queue will\nbe created.  This lower priority work queue is better suited for\nmore extended, application oriented processing (such as file system\nclean-up operations or asynchronous I/O)");
        if (Symbols.SchedLpwork.Value)
        {
            Symbols.SchedWorkqueue.Value = true;
        }

        if (SchedLpwork.Value)
        {
            SchedLpnthreads = this.Config<int>("SCHED_LPNTHREADS")
                .Prompt("Number of low-priority worker threads")
                .Default(1, when: static () => !Symbols.FsAio.Value)
                .Default(4, when: static () => Symbols.FsAio.Value)
                .Help("This options selects multiple, low-priority threads.  This is\nessentially a \"thread pool\" that provides multi-threaded servicing\nof the low-priority work queue.  This breaks the serialization\nof the \"queue\" (hence, it is no longer a queue at all).\n\nThis options is required to support, for example, I/O operations\nthat stall waiting for input.  If there is only a single thread,\nthen the entire low-priority queue processing stalls in such cases.\nSuch behavior is necessary to support asynchronous I/O, AIO (for\nexample).\n\nCAUTION: Some drivers may use the work queue to serialize\noperations.  They may also use the low-priority work queue if it is\navailable.  If there are multiple low-priority worker threads, then\nthis can result in the loss of that serialization.  There may be\nconcurrent driver operations running on different LP threads and\nthis could lead to a failure.  You may need to visit the use of the\nLP work queue on your configuration is you select\nCONFIG_SCHED_LPNTHREADS > 1");

            SchedLpworkpriority = this.Config<int>("SCHED_LPWORKPRIORITY")
                .Prompt("Low priority worker thread priority")
                .Default(100)
                .Help("The minimum execution priority of the lower priority worker thread.\n\nThe lower priority worker thread is intended support application-\noriented functions.  The lower priority work queue runs at a lower\npriority, of course, but has the added advantage that it supports\n\"priority inheritance\" (if PRIORITY_INHERITANCE is also selected):\nThe priority of the lower priority worker thread can then be\nadjusted to match the highest priority client.  Default: 100\n\nNOTE: This priority inheritance feature is not automatic.  The\nlower priority worker thread will always a fixed priority unless\nyou implement logic that calls lpwork_boostpriority() to raise the\npriority of the lower priority worker thread (typically called\nbefore scheduling the work) and then call the matching\nlpwork_restorepriority() when the work is completed (typically\ncalled within the work handler at the completion of the work).\nCurrently, only the NuttX asynchronous I/O logic uses this dynamic\nprioritization feature.\n\nThe higher priority worker thread, on the other hand, is intended\nto serve as the \"bottom\" half for device drivers.  As a consequence\nit must run at a very high, fixed priority.  Typically, it should\nbe the highest priority thread in your system.");

            if (Symbols.PriorityInheritance.Value)
            {
                SchedLpworkpriomax = this.Config<int>("SCHED_LPWORKPRIOMAX")
                    .Prompt("Low priority worker thread maximum priority")
                    .Default(176)
                    .Help("The maximum execution priority of the lower priority worker thread.\n\nThe lower priority worker thread is intended support application-\noriented functions.  The lower priority work queue runs at a lower\npriority, of course, but has the added advantage that it supports\n\"priority inheritance\" (if PRIORITY_INHERITANCE is also selected):\nThe priority of the lower priority worker thread can then be\nadjusted to match the highest priority client.\n\nThe higher priority worker thread, on the other hand, is intended\nto serve as the \"bottom\" half for device drivers.  As a consequence\nit must run at a very high, fixed priority.  Typically, it should\nbe the highest priority thread in your system.\n\nThis value provides an upper limit on the priority of the lower\npriority worker thread.  This would be necessary, for example, if\nthe higher priority worker thread were to defer work to the lower\npriority thread.  Clearly, in such a case, you would want to limit\nthe maximum priority of the lower priority work thread.  Default:\n176");
            }

            SchedLpworkstacksize = this.Config<int>("SCHED_LPWORKSTACKSIZE")
                .Prompt("Low priority worker thread stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("The stack size allocated for the lower priority worker thread.  Default: 2K.");

            SchedLpworkstacksection = this.Config<string>("SCHED_LPWORKSTACKSECTION")
                .Prompt("The section where lpwork stack is located")
                .Default("")
                .Help("The section where lpwork stack is located.");
        }
    }
}

internal sealed class SchedStackAndHeapInformationMenu : Menu
{
    public Config<int> DefaultTaskStacksize { get; private set; } = null!;
    public Config<int> IdlethreadStacksize { get; private set; } = null!;
    public Config<int> PthreadStackMin { get; private set; } = null!;
    public Config<int> PthreadStackDefault { get; private set; } = null!;
    public Config<int> PthreadGuardsizeDefault { get; private set; } = null!;

    internal SchedStackAndHeapInformationMenu() : base("Stack and heap information")
    {
        DefaultTaskStacksize = this.Config<int>("DEFAULT_TASK_STACKSIZE")
            .Prompt("The default stack size for tasks")
            .Default(2048)
            .Help("The default stack size for tasks.");

        IdlethreadStacksize = this.Config<int>("IDLETHREAD_STACKSIZE")
            .Prompt("Idle thread stack size")
            .Default(1024)
            .Help("The size of the initial stack used by the IDLE thread.  The IDLE thread\nis the thread that (1) performs the initial boot of the system up to the\npoint where start-up application is spawned, and (2) there after is the\nIDLE thread that executes only when there is no other thread ready to run.");

        PthreadStackMin = this.Config<int>("PTHREAD_STACK_MIN")
            .Prompt("Minimum pthread stack size")
            .Default(256)
            .Help("Minimum pthread stack size");

        PthreadStackDefault = this.Config<int>("PTHREAD_STACK_DEFAULT")
            .Prompt("Default pthread stack size")
            .Default(static () => Symbols.DefaultTaskStacksize.Raw)
            .Help("Default pthread stack size");

        PthreadGuardsizeDefault = this.Config<int>("PTHREAD_GUARDSIZE_DEFAULT")
            .Prompt("Default pthread guard area size")
            .Default(0)
            .Help("This is the default amount of space to reserve at the overflow end of a\npthread stack. At this moment this option simply increases the size\nof thread stacks.");
    }
}
