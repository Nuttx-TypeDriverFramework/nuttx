using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Timers;

internal sealed class TimersMenu : Menu
{
    public TimersTimerDriverSupportMenu TimerDriverSupport { get; private set; } = null!;

    internal TimersMenu()
    {
        TimerDriverSupport = this.Add(new TimersTimerDriverSupportMenu());
    }
}

internal sealed class TimersTimerDriverSupportMenu : Menu
{
    public enum MaximIntegratedRtc { Ds1302, Ds1307, Ds3231, Ds3232, Ds3234 }
    public enum AutoMonitorKeepaliveBy { Capture, Oneshot, Timer, Wdog, Worker, Idle }
    public Config<bool> ArchHavePulsecount { get; private set; } = null!;
    public Config<bool> ArchHavePwmOverwrite { get; private set; } = null!;
    public Config<bool> ArchHavePwmDeadtime { get; private set; } = null!;
    public Config<bool> Pwm { get; private set; } = null!;
    public Config<bool> Pulsecount { get; private set; } = null!;
    public Config<bool> PwmOverwrite { get; private set; } = null!;
    public Config<bool> PwmDeadtime { get; private set; } = null!;
    public Config<int> PwmNchannels { get; private set; } = null!;
    public Config<bool> Capture { get; private set; } = null!;
    public Config<bool> CaptureNotify { get; private set; } = null!;
    public Config<bool> FakeCapture { get; private set; } = null!;
    public Config<bool> Dshot { get; private set; } = null!;
    public Config<int> DshotNchannels { get; private set; } = null!;
    public Config<bool> Timer { get; private set; } = null!;
    public Config<bool> TimerArch { get; private set; } = null!;
    public Config<bool> TimerWdog { get; private set; } = null!;
    public Config<bool> Oneshot { get; private set; } = null!;
    public Config<bool> OneshotCount { get; private set; } = null!;
    public Config<bool> OneshotFastDivision { get; private set; } = null!;
    public Config<bool> AlarmArch { get; private set; } = null!;
    public Config<bool> Rtc { get; private set; } = null!;
    public Config<bool> RtcDatetime { get; private set; } = null!;
    public Config<bool> RtcHires { get; private set; } = null!;
    public Config<int> RtcFrequency { get; private set; } = null!;
    public Config<bool> RtcAdjtime { get; private set; } = null!;
    public Config<bool> RtcAlarm { get; private set; } = null!;
    public Config<int> RtcNalarms { get; private set; } = null!;
    public Config<bool> RtcDriver { get; private set; } = null!;
    public Config<bool> RtcArch { get; private set; } = null!;
    public Config<bool> RtcPeriodic { get; private set; } = null!;
    public Config<bool> RtcIoctl { get; private set; } = null!;
    public Config<bool> RtcExternal { get; private set; } = null!;
    public Config<bool> RtcDsxxxx { get; private set; } = null!;
    public Choice<MaximIntegratedRtc> SelectedMaximIntegratedRtc { get; private set; } = null!;
    public Config<int> Ds3231I2cFrequency { get; private set; } = null!;
    public Config<bool> RtcPcf85263 { get; private set; } = null!;
    public Config<int> Pcf85263I2cFrequency { get; private set; } = null!;
    public Config<bool> RtcPl031 { get; private set; } = null!;
    public Config<bool> RtcMcp794xx { get; private set; } = null!;
    public Config<bool> Mcp794xxDatetimeUtc { get; private set; } = null!;
    public Config<int> Mcp794xxI2cFrequency { get; private set; } = null!;
    public Config<bool> RtcRx8010sj { get; private set; } = null!;
    public Config<int> Rx8010sjI2cFrequency { get; private set; } = null!;
    public Config<bool> RtcRpmsg { get; private set; } = null!;
    public Config<bool> RtcRpmsgServer { get; private set; } = null!;
    public Config<bool> RtcRpmsgSyncBasetime { get; private set; } = null!;
    public Config<bool> Watchdog { get; private set; } = null!;
    public Config<string> WatchdogDevpath { get; private set; } = null!;
    public Config<bool> WatchdogMagicV { get; private set; } = null!;
    public Config<bool> WatchdogPanicNotifier { get; private set; } = null!;
    public Config<bool> WatchdogAutomonitor { get; private set; } = null!;
    public Config<bool> WatchdogTimeoutNotifier { get; private set; } = null!;
    public Choice<AutoMonitorKeepaliveBy> SelectedAutoMonitorKeepaliveBy { get; private set; } = null!;
    public Config<int> WatchdogAutomonitorTimeout { get; private set; } = null!;
    public Config<int> WatchdogAutomonitorPingInterval { get; private set; } = null!;
    public Config<bool> TimersCs2100cp { get; private set; } = null!;
    public Config<bool> Cs2100cpDebug { get; private set; } = null!;
    public Config<bool> Cs2100cpRegdebug { get; private set; } = null!;
    public Config<bool> GoldfishTimer { get; private set; } = null!;
    public Config<bool> PtpClock { get; private set; } = null!;
    public Config<bool> PtpClockDummy { get; private set; } = null!;

    internal TimersTimerDriverSupportMenu() : base("Timer Driver Support")
    {
        ArchHavePulsecount = this.Config<bool>("ARCH_HAVE_PULSECOUNT")
            .Default(false);

        ArchHavePwmOverwrite = this.Config<bool>("ARCH_HAVE_PWM_OVERWRITE")
            .Default(false);

        ArchHavePwmDeadtime = this.Config<bool>("ARCH_HAVE_PWM_DEADTIME")
            .Default(false);

        Pwm = this.Config<bool>("PWM")
            .Prompt("PWM Driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" PWM driver.\nSee include/nuttx/timers/pwm.h for further PWM driver information.");

        if (ArchHavePulsecount.Value)
        {
            Pulsecount = this.Config<bool>("PULSECOUNT")
                .Prompt("Pulse Count Support")
                .Default(false)
                .Help("Some hardware will support generation of a fixed number of pulses.\nThis might be used, for example to support a stepper motor.  If the\nhardware will support a fixed pulse count, then this configuration\nshould be set to enable the capability.");
        }

        if (Pwm.Value)
        {
            if (ArchHavePwmOverwrite.Value)
            {
                PwmOverwrite = this.Config<bool>("PWM_OVERWRITE")
                    .Prompt("PWM Overwrite Support")
                    .Default(false)
                    .Help("Some hardware will support generation of a pin overwrite with 0 or\n1 without the need to wait for an end of cycle. The overwrite is\ncontrolled from an application level the same way duty cycle or\nfrequency is modified.");
            }

            if (ArchHavePwmDeadtime.Value)
            {
                PwmDeadtime = this.Config<bool>("PWM_DEADTIME")
                    .Prompt("PWM Deadtime Support")
                    .Default(false)
                    .Help("Some hardware will support deadtime generators that automatically\ninsert output activation delay for complementary PWM outputs. This\nis useful for H-bridge motor control for example. The deadtime\nvalues are set from application level via the same IOCTL that sets\nup duty cycle and frequency.\n\nFor detailed description about deadtime functionality please refer\nto architecture manuals and datasheets.");
            }

            PwmNchannels = this.Config<int>("PWM_NCHANNELS")
                .Prompt("Number of Output Channels Per Timer")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                .Help("Specifies the number of output channels per timer.  Each timer\nmay support fewer output channels than this value.");
        }

        Capture = this.Config<bool>("CAPTURE")
            .Prompt("Capture Driver Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" Capture driver.\nSee include/nuttx/timers/capture.h for further Capture driver information.");

        if (Capture.Value)
        {
            if (!Symbols.DisableAllSignals.Value)
            {
                CaptureNotify = this.Config<bool>("CAPTURE_NOTIFY")
                    .Prompt("Capture Notification Support")
                    .Default(false)
                    .Help("Some hardware will support notification when a capture event\noccurs.  If the hardware will support notification, then this\nconfiguration should be set to enable the capability.");
            }

            if (Symbols.CaptureNsignals.Raw > RuleValue.From("0"))
            {
                FakeCapture = this.Config<bool>("FAKE_CAPTURE")
                    .Prompt("Fake Capture Driver")
                    .Default(false)
                    .Help("Enables a fake capture driver for testing purposes.");
            }
        }

        Dshot = this.Config<bool>("DSHOT")
            .Prompt("DShot Driver Support")
            .Default(false)
            .Help("This selection enables the DShot driver for ESC control.");

        if (Dshot.Value)
        {
            DshotNchannels = this.Config<int>("DSHOT_NCHANNELS")
                .Prompt("Maximum DShot channels in API structs")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                .Help("Specifies the number of output channels per timer.  Each timer\nmay support fewer output channels than this value.");
        }

        Timer = this.Config<bool>("TIMER")
            .Prompt("Timer Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" timer\ndriver. See include/nuttx/timers/timer.h for further timer driver\ninformation.");

        if (Timer.Value)
        {
            TimerArch = this.Config<bool>("TIMER_ARCH")
                .Prompt("Timer Arch Implementation")
                .Help("Implement timer arch API on top of timer driver interface.");
            if (Symbols.TimerArch.Value)
            {
                Symbols.ArchHaveTickless.Value = true;
                Symbols.ArchHaveTimekeeping.Value = true;
                if (Symbols.SchedTickless.Value)
                {
                    Symbols.SchedTicklessLimitMaxSleep.Value = true;
                }
            }

            TimerWdog = this.Config<bool>("TIMER_WDOG")
                .Prompt("Timer Implementation by watchdog")
                .Default(false)
                .Help("This option allows the timer implementation to be based on the\nwatchdog (wdog) driver interface.");
        }

        Oneshot = this.Config<bool>("ONESHOT")
            .Prompt("Oneshot timer driver")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" oneshot timer\ndriver. See include/nuttx/timers/oneshot.h for further oneshot timer\ndriver information.");

        if (Oneshot.Value)
        {
            OneshotCount = this.Config<bool>("ONESHOT_COUNT")
                .Default(false)
                .Help("This option enables the oneshot implementation to be based on the\nnew clock device driver interfaces.");

            if (OneshotCount.Value)
            {
                OneshotFastDivision = this.Config<bool>("ONESHOT_FAST_DIVISION")
                    .Default(false)
                    .Help("This option will enable the invariant-divisor division optimization in\nthe clock device driver implementation, which can improve performance\nfor certain architectures. It is recommended to enable it on 32-bit\narchitecture that do not support hardware division and 64-bit\narchitecture that hardware division is slow.");
            }

            AlarmArch = this.Config<bool>("ALARM_ARCH")
                .Prompt("Alarm Arch Implementation")
                .Help("Implement alarm arch API on top of oneshot driver interface.");
            if (Symbols.AlarmArch.Value)
            {
                Symbols.ArchHaveTickless.Value = true;
                Symbols.ArchHaveTimekeeping.Value = true;
                if (Symbols.SchedTickless.Value)
                {
                    Symbols.SchedTicklessAlarm.Value = true;
                }
                if (Symbols.SchedTickless.Value)
                {
                    Symbols.SchedTicklessLimitMaxSleep.Value = true;
                }
            }
        }

        Rtc = this.Config<bool>("RTC", isMenu: true)
            .Prompt("RTC Driver Support")
            .Default(false)
            .Help("This selection enables configuration of a real time clock (RTCdriver.\nSee include/nuttx/timers/rtc.h for further RTC driver information.\nMost RTC drivers are MCU specific and may require other specific\nsettings.");

        if (Rtc.Value)
        {
            RtcDatetime = this.Config<bool>("RTC_DATETIME")
                .Prompt("Date/Time RTC Support")
                .Default(false)
                .Help("There are two general types of RTC:  (1) A simple battery backed\ncounter that keeps the time when power is down, and (2) a full\ndate / time RTC the provides the date and time information, often in\nBCD format.  If RTC_DATETIME is selected, it specifies this second kind\nof RTC. In this case, the RTC is used to \"seed\" the normal NuttX timer\nand the NuttX system timer provides for higher resolution time.");

            if (!RtcDatetime.Value)
            {
                RtcHires = this.Config<bool>("RTC_HIRES")
                    .Prompt("Hi-Res RTC Support")
                    .Default(false)
                    .Help("If RTC_DATETIME not selected, then the simple, battery backed counter\nis used.  There are two different implementations of such simple\ncounters based on the time resolution of the counter: The typical RTC\nkeeps time to resolution of 1 second, usually supporting a 32-bit\ntime_t value.  In this case, the RTC is used to \"seed\" the normal NuttX\ntimer and the NuttX timer provides for higherresoution time.\n\nIf RTC_HIRES is enabled in the NuttX configuration, then the RTC\nprovides higher resolution time and completely replaces the system\ntimer for purpose of date and time.");

                if (RtcHires.Value)
                {
                    RtcFrequency = this.Config<int>("RTC_FREQUENCY")
                        .Prompt("Hi-Res RTC frequency")
                        .Default(1)
                        .Help("If RTC_HIRES is defined, then the frequency of the high resolution RTC\nmust be provided.  If RTC_HIRES is not defined, RTC_FREQUENCY is\nassumed to be one Hz.");
                }

                if (RtcHires.Value)
                {
                    RtcAdjtime = this.Config<bool>("RTC_ADJTIME")
                        .Prompt("RTC Adjustment Support")
                        .Default(static () => Symbols.N.Raw)
                        .Help("Enable support for adjtime() to adjust RTC run rate. The following\ninterface must be provided by RTC driver:\n\n        int up_rtc_adjtime(long ppb);");
                }
            }

            if (!Symbols.DisableAllSignals.Value)
            {
                RtcAlarm = this.Config<bool>("RTC_ALARM")
                    .Prompt("RTC Alarm Support")
                    .Default(false)
                    .Help("Enable if the RTC hardware supports setting of an alarm.  A callback\nfunction will be executed when the alarm goes off.");
            }

            if (RtcAlarm.Value)
            {
                RtcNalarms = this.Config<int>("RTC_NALARMS")
                    .Prompt("Number of alarms")
                    .Default(1)
                    .Help("Number of alarms supported by the hardware.");
            }

            RtcDriver = this.Config<bool>("RTC_DRIVER")
                .Prompt("RTC Driver Support")
                .Default(false)
                .Help("This selection enables building of the \"upper-half\" RTC\ndriver. See include/nuttx/timers/rtc.h for further RTC driver\ninformation.");

            if (RtcDriver.Value)
            {
                RtcArch = this.Config<bool>("RTC_ARCH")
                    .Prompt("RTC Arch Implementation")
                    .Default(false)
                    .Help("Implement RTC arch API on top of RTC driver interface.");

                if (!Symbols.DisableAllSignals.Value)
                {
                    RtcPeriodic = this.Config<bool>("RTC_PERIODIC")
                        .Prompt("RTC Periodic Interrupts")
                        .Default(false)
                        .Help("Add interrupt controls for RTCs that support periodic interrupts.");
                }

                RtcIoctl = this.Config<bool>("RTC_IOCTL")
                    .Prompt("RTC IOCTLs")
                    .Default(false)
                    .Help("Support the RTC interface ioctl() method.  This allows you to add\narchitecture-specific RTC operations to the RTC interface");
            }

            RtcExternal = this.Config<bool>("RTC_EXTERNAL")
                .Prompt("External RTC Support")
                .Default(false)
                .Help("In modern MCUs, the RTC is usually implement as an internal\nperipheral to the MCU.  An option is to use an external RTC\nconnected to the MCU typically via SPI or I2C.\n\nIf an external RTC is connect to the MCU through some bus, then the\nRTC will not be available to the system until after the system\nfully boots up and is able to access the bus.  In that case, this\nsetting must be included to suppress attempts to initialize the RTC\nearly in the boot sequence.");

            if (RtcExternal.Value)
            {
                RtcDsxxxx = this.Config<bool>("RTC_DSXXXX")
                    .Prompt("DS130x/DS323x RTC Driver")
                    .Default(false)
                    .Help("Enables support for the Maxim Integrated DS3231 I2C RTC timer.");
                if (Symbols.RtcDsxxxx.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.RtcDatetime.Value = true;
                }
            }

            if (RtcDsxxxx.Value)
            {
                SelectedMaximIntegratedRtc = this.Choice<MaximIntegratedRtc>(choice =>
                {
                    choice.Prompt("Maxim Integrated RTC");
                    choice.Default(MaximIntegratedRtc.Ds3231);

                    choice.Option(MaximIntegratedRtc.Ds1302, "RTC_DS1302", "DS1302")
                        .Help("Enables support for the Maxim Integrated DS1302 serial RTC timer.");

                    choice.Option(MaximIntegratedRtc.Ds1307, "RTC_DS1307", "DS1307")
                        .Help("Enables support for the Maxim Integrated DS1307 I2C RTC timer.");

                    choice.Option(MaximIntegratedRtc.Ds3231, "RTC_DS3231", "DS3231")
                        .Help("Enables support for the Maxim Integrated DS3231 I2C RTC timer.");

                    choice.Option(MaximIntegratedRtc.Ds3232, "RTC_DS3232", "DS3232")
                        .Help("Enables support for the Maxim Integrated DS3232 I2C RTC timer.");

                    if (Symbols.Experimental.Value)
                    {
                        choice.Option(MaximIntegratedRtc.Ds3234, "RTC_DS3234", "DS3234")
                            .Help("Enables support for the Maxim Integrated DS3234 SPI RTC timer.\n\nNot yet implemented.");
                    }
                });

                Ds3231I2cFrequency = this.Config<int>("DS3231_I2C_FREQUENCY")
                    .Prompt("DS1307/DS323x I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            if (RtcExternal.Value)
            {
                RtcPcf85263 = this.Config<bool>("RTC_PCF85263")
                    .Prompt("PCF85263 RTC Driver")
                    .Default(false)
                    .Help("Enables support for the NXP PCF85263 I2C RTC timer.");
                if (Symbols.RtcPcf85263.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.RtcDatetime.Value = true;
                }
            }

            if (RtcPcf85263.Value)
            {
                Pcf85263I2cFrequency = this.Config<int>("PCF85263_I2C_FREQUENCY")
                    .Prompt("PCF85263 I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            RtcPl031 = this.Config<bool>("RTC_PL031")
                .Prompt("PL031 RTC Support")
                .Default(false);

            if (RtcExternal.Value)
            {
                RtcMcp794xx = this.Config<bool>("RTC_MCP794XX")
                    .Prompt("MCP794XX RTC Driver")
                    .Default(false)
                    .Help("Enables support for the Microchip MCP794XX I2C RTC timer.");
                if (Symbols.RtcMcp794xx.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.RtcDatetime.Value = true;
                }
            }

            if (RtcMcp794xx.Value)
            {
                Mcp794xxDatetimeUtc = this.Config<bool>("MCP794XX_DATETIME_UTC")
                    .Prompt("Store datetime in UTC")
                    .Default(false)
                    .Help("If set, the datetime is stored in UTC timezone instead of timezone\ndefined by local time.");

                Mcp794xxI2cFrequency = this.Config<int>("MCP794XX_I2C_FREQUENCY")
                    .Prompt("MCP794XX I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            if (RtcExternal.Value)
            {
                RtcRx8010sj = this.Config<bool>("RTC_RX8010SJ")
                    .Prompt("RX8010SJ RTC Driver")
                    .Default(false)
                    .Help("Enables support for the EPSON RX-8010SJ I2C RTC timer.");
                if (Symbols.RtcRx8010sj.Value)
                {
                    Symbols.I2c.Value = true;
                    Symbols.RtcDatetime.Value = true;
                }
            }

            if (RtcRx8010sj.Value)
            {
                Rx8010sjI2cFrequency = this.Config<int>("RX8010SJ_I2C_FREQUENCY")
                    .Prompt("RX8010SJ I2C frequency")
                    .Default(400000)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("400000"));
            }

            if (Symbols.Rpmsg.Value)
            {
                RtcRpmsg = this.Config<bool>("RTC_RPMSG")
                    .Prompt("RPMSG RTC Driver")
                    .Default(false);
                if (Symbols.RtcRpmsg.Value)
                {
                    Symbols.ArchHaveRtcSubseconds.Value = true;
                }
            }

            if (Symbols.Rpmsg.Value)
            {
                RtcRpmsgServer = this.Config<bool>("RTC_RPMSG_SERVER")
                    .Prompt("The RTC RPMSG Role");
            }

            if (!RtcRpmsgServer.Value && !Symbols.ClockTimekeeping.Value)
            {
                RtcRpmsgSyncBasetime = this.Config<bool>("RTC_RPMSG_SYNC_BASETIME")
                    .Prompt("Update g_basetime from rpmsg.")
                    .Default(false)
                    .Help("Prevent g_basetime differences in multi-core situations.");
            }
        }

        Watchdog = this.Config<bool>("WATCHDOG", isMenu: true)
            .Prompt("Watchdog Timer Support")
            .Default(false)
            .Help("This selection enables building of the \"upper-half\" watchdog timer\ndriver. See include/nuttx/timers/watchdog.h for further watchdog timer driver\ninformation.");

        if (Watchdog.Value)
        {
            WatchdogDevpath = this.Config<string>("WATCHDOG_DEVPATH")
                .Prompt("Watchdog Device Path")
                .Default("/dev/watchdog0")
                .Help("Please, check how your specific chip or board uses this symbol.\nFYI: It's NOT used by the Auto-monitor feature.");

            WatchdogMagicV = this.Config<bool>("WATCHDOG_MAGIC_V")
                .Prompt("Watchdog Device Magic num")
                .Default(true)
                .Help("The watchdog can be stopped by writing 'V' to the watchdog's device node");

            WatchdogPanicNotifier = this.Config<bool>("WATCHDOG_PANIC_NOTIFIER")
                .Prompt("Enable watchdog panic notifier")
                .Default(false)
                .Help("When system PANIC, wdog_notifier() will be called to disable the watchdog,\nthis is an useful option for debug if you want to keep crash scene.");

            WatchdogAutomonitor = this.Config<bool>("WATCHDOG_AUTOMONITOR", isMenu: true)
                .Prompt("Auto-monitor")
                .Help("The auto-monitor provides an OS-internal mechanism for automatically\nstart and repeatedly reset the WDTs that were previous selected.\nOnce the Auto-monitor is enabled, it will reset all\nregistered watchdog timers. If you start a specific WDT, the auto-monitor\nwill stop for that WDT and the application should take care of this from\nnow on.");

            if (WatchdogAutomonitor.Value)
            {
                WatchdogTimeoutNotifier = this.Config<bool>("WATCHDOG_TIMEOUT_NOTIFIER")
                    .Prompt("Enable watchdog timeout notifier")
                    .Default(false)
                    .Help("The watchdog timeout notifier chain mechanism supports users registering\ncustom callback functions, which will be called when the watchdog timer\nmanaged by Auto-monitor times out.");

                SelectedAutoMonitorKeepaliveBy = this.Choice<AutoMonitorKeepaliveBy>(choice =>
                {
                    choice.Prompt("Auto-monitor keepalive by");
                    choice.Default(AutoMonitorKeepaliveBy.Wdog);

                    choice.Option(AutoMonitorKeepaliveBy.Capture, "WATCHDOG_AUTOMONITOR_BY_CAPTURE", "Capture callback")
                        .Help("Feed watchdog through watchdog_ops_s::capture callback periodically");

                    if (Oneshot.Value)
                    {
                        choice.Option(AutoMonitorKeepaliveBy.Oneshot, "WATCHDOG_AUTOMONITOR_BY_ONESHOT", "Oneshot callback")
                            .Help("Feed watchdog through oneshot_lowerhalf_s functions periodically");
                    }

                    if (Timer.Value)
                    {
                        choice.Option(AutoMonitorKeepaliveBy.Timer, "WATCHDOG_AUTOMONITOR_BY_TIMER", "Timer callback")
                            .Help("Feed watchdog through timer_lowerhalf_s functions periodically");
                    }

                    choice.Option(AutoMonitorKeepaliveBy.Wdog, "WATCHDOG_AUTOMONITOR_BY_WDOG", "Wdog callback")
                        .Help("Feed watchdog through wdog functions periodically");

                    if (Symbols.SchedWorkqueue.Value)
                    {
                        choice.Option(AutoMonitorKeepaliveBy.Worker, "WATCHDOG_AUTOMONITOR_BY_WORKER", "Worker callback")
                            .Help("Feed watchdog through wqueue functions periodically");
                    }

                    if (Symbols.Pm.Value)
                    {
                        choice.Option(AutoMonitorKeepaliveBy.Idle, "WATCHDOG_AUTOMONITOR_BY_IDLE", "Idle callback")
                            .Help("Feed watchdog before idle through pm_callback_s::notify callback");
                    }
                });

                WatchdogAutomonitorTimeout = this.Config<int>("WATCHDOG_AUTOMONITOR_TIMEOUT")
                    .Prompt("Auto-monitor reset timeout(millisecond)")
                    .Default(60000);

                if (!SelectedAutoMonitorKeepaliveBy.Is(AutoMonitorKeepaliveBy.Capture) && !SelectedAutoMonitorKeepaliveBy.Is(AutoMonitorKeepaliveBy.Idle))
                {
                    WatchdogAutomonitorPingInterval = this.Config<int>("WATCHDOG_AUTOMONITOR_PING_INTERVAL")
                        .Prompt("Auto-monitor keep a live interval")
                        .Range(static () => RuleValue.From("0"), static () => Symbols.WatchdogAutomonitorTimeout.Raw)
                        .Default(0)
                        .Help("If the interval is 0, it will change to (WATCHDOG_AUTOMONITOR_TIMEOUT / 2).\nThis interval will only be used by auto-monitor in oneshot, timer, wdog or\nworker case.");
                }
            }
        }

        if (Symbols.I2c.Value)
        {
            TimersCs2100cp = this.Config<bool>("TIMERS_CS2100CP")
                .Prompt("CS2100-CP Fraction-N Clock Multiplier");
        }

        if (TimersCs2100cp.Value)
        {
            if (Symbols.DebugFeatures.Value)
            {
                Cs2100cpDebug = this.Config<bool>("CS2100CP_DEBUG")
                    .Prompt("Enable CS2100-CP Debug Features");
            }

            if (Symbols.DebugFeatures.Value)
            {
                Cs2100cpRegdebug = this.Config<bool>("CS2100CP_REGDEBUG")
                    .Prompt("Enable CS2100-CP Register Debug");
            }
        }

        GoldfishTimer = this.Config<bool>("GOLDFISH_TIMER")
            .Prompt("Enable GOLDFISH_TIMER")
            .Default(false)
            .Help("Goldfish timer is a virtual timer device that is used in the Android\nemulator. It is used to provide a virtual timer to the guest OS.\nSee: https://android.googlesource.com/platform/external/qemu/+/master/docs/GOLDFISH-VIRTUAL-HARDWARE.TXT");
        if (Symbols.GoldfishTimer.Value)
        {
            Symbols.OneshotCount.Value = true;
        }

        PtpClock = this.Config<bool>("PTP_CLOCK")
            .Prompt("PTP clock driver")
            .Default(false)
            .Help("The IEEE 1588 standard defines a method to precisely\nsynchronize distributed clocks over Ethernet networks. The\nstandard defines a Precision Time Protocol (PTP), which can\nbe used to achieve synchronization within a few dozen\nmicroseconds. In addition, with the help of special hardware\ntime stamping units, it can be possible to achieve\nsynchronization to within a few hundred nanoseconds.\n\nThis driver adds support for PTP clocks as character\ndevices. If you want to use a PTP clock, then you should\nalso enable at least one clock driver as well.");

        PtpClockDummy = this.Config<bool>("PTP_CLOCK_DUMMY")
            .Prompt("the dummy test driver for ptp clock")
            .Default(false)
            .Help("The dummy test driver.");
        if (Symbols.PtpClockDummy.Value)
        {
            Symbols.PtpClock.Value = true;
        }
    }
}
