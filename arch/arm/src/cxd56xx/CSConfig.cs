using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Cxd56xx;

internal sealed class Cxd56xxMenu : Menu
{
    public Config<bool> Cxd56ArchOpts { get; private set; } = null!;
    public Cxd56xxCXD56xxPackageConfigurationMenu CXD56xxPackageConfiguration { get; private set; } = null!;

    internal Cxd56xxMenu()
    {
        this.Comment("CXD56xx Options");

        Cxd56ArchOpts = this.Config<bool>("CXD56_ARCH_OPTS")
            .Default(true);
        if (Symbols.Cxd56ArchOpts.Value)
        {
            Symbols.ArchDma.Value = true;
            if (Symbols.Mmcsd.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        CXD56xxPackageConfiguration = this.Add(new Cxd56xxCXD56xxPackageConfigurationMenu());
    }
}

internal sealed class Cxd56xxCXD56xxPackageConfigurationMenu : Menu
{
    public enum CXD56xxPackageSelection { Fcbga, Wlcsp }
    public enum CXD56xxCoreSelection { Maincore, Subcore }
    public Choice<CXD56xxPackageSelection> SelectedCXD56xxPackageSelection { get; private set; } = null!;
    public Choice<CXD56xxCoreSelection> SelectedCXD56xxCoreSelection { get; private set; } = null!;
    public Config<bool> Cxd56CustomPinconfig { get; private set; } = null!;
    public Config<bool> Cxd56Backuplog { get; private set; } = null!;
    public Config<bool> Cxd56ResetOnCrash { get; private set; } = null!;
    public Config<int> Cxd56XoscClock { get; private set; } = null!;
    public Config<bool> Cxd56Sph { get; private set; } = null!;
    public Config<bool> Cxd56Pmic { get; private set; } = null!;
    public Config<bool> Cxd56PmicInt { get; private set; } = null!;
    public Config<bool> Cxd56Cpufifo { get; private set; } = null!;
    public Config<bool> Cxd56Icc { get; private set; } = null!;
    public Config<int> Cxd56CpufifoEntries { get; private set; } = null!;
    public Config<int> Cxd56CpufifoNbuffers { get; private set; } = null!;
    public Config<bool> Cxd56Farapi { get; private set; } = null!;
    public Cxd56xxFarApiConfigurationMenu FarApiConfiguration { get; private set; } = null!;
    public Cxd56xxTimerOptionsMenu TimerOptions { get; private set; } = null!;
    public Config<bool> Cxd56Pm { get; private set; } = null!;
    public Config<bool> CpufreqReleaseLock { get; private set; } = null!;
    public Config<bool> Cxd56PmProcfs { get; private set; } = null!;
    public Config<bool> Cxd56PmDebug { get; private set; } = null!;
    public Config<bool> Cxd56PmDebugError { get; private set; } = null!;
    public Config<bool> Cxd56PmDebugWarn { get; private set; } = null!;
    public Config<bool> Cxd56PmDebugInfo { get; private set; } = null!;
    public Config<bool> Cxd56Gauge { get; private set; } = null!;
    public Config<bool> Cxd56Charger { get; private set; } = null!;
    public Config<bool> Cxd56ChargerTempPrecise { get; private set; } = null!;
    public Cxd56xxNxAudioDriverSupportMenu NxAudioDriverSupport { get; private set; } = null!;
    public Cxd56xxPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Cxd56xxStorageOptionsMenu StorageOptions { get; private set; } = null!;
    public Config<bool> Cxd56Ge2d { get; private set; } = null!;
    public Config<bool> Cxd56Gnss { get; private set; } = null!;
    public Cxd56xxGnssSettingsMenu GnssSettings { get; private set; } = null!;
    public Config<bool> Cxd56Geofence { get; private set; } = null!;
    public Config<bool> Cxd56Testset { get; private set; } = null!;
    public Config<bool> Cxd56TestsetWithHwsem { get; private set; } = null!;
    public Config<bool> Cxd56UseSysbus { get; private set; } = null!;
    public Config<bool> Cxd56GnssRam { get; private set; } = null!;
    public Config<bool> Cxd56GnssHeap { get; private set; } = null!;

    internal Cxd56xxCXD56xxPackageConfigurationMenu() : base("CXD56xx Package Configuration")
    {
        SelectedCXD56xxPackageSelection = this.Choice<CXD56xxPackageSelection>(choice =>
        {
            choice.Prompt("CXD56xx package selection");
            choice.Default(CXD56xxPackageSelection.Fcbga, when: static () => !Symbols.Cxd56100Pin.Raw);
            choice.Default(CXD56xxPackageSelection.Wlcsp, when: static () => Symbols.Cxd56100Pin.Raw);

            choice.Option(CXD56xxPackageSelection.Fcbga, "CXD56_FCBGA", "FCBGA 185 pin package");

            choice.Option(CXD56xxPackageSelection.Wlcsp, "CXD56_WLCSP", "WLCSP 100 pin package");
        });

        SelectedCXD56xxCoreSelection = this.Choice<CXD56xxCoreSelection>(choice =>
        {
            choice.Prompt("CXD56xx core selection");
            choice.Default(CXD56xxCoreSelection.Maincore);

            choice.Option(CXD56xxCoreSelection.Maincore, "CXD56_MAINCORE", "Main Core");

            choice.Option(CXD56xxCoreSelection.Subcore, "CXD56_SUBCORE", "Sub Core");
        });

        Cxd56CustomPinconfig = this.Config<bool>("CXD56_CUSTOM_PINCONFIG")
            .Prompt("Board-specific pin configuration")
            .Default(false)
            .Help("Custom PIN Configuration of CXD56xx pins to fit a specific board.\nIf this option is enabled, some PINs configurations are overwritten\nin \"boards/arm/cxd56xx/<board>/include/board_pinconfig.h\"\nfrom \"arch/arm/src/cxd56xx/hardware/cxd56xx_pinconfig.h\".");

        this.Comment("Debug Features");

        Cxd56Backuplog = this.Config<bool>("CXD56_BACKUPLOG")
            .Prompt("Backup Log driver")
            .Default(true);

        Cxd56ResetOnCrash = this.Config<bool>("CXD56_RESET_ON_CRASH")
            .Prompt("Enable Board Reset on crash")
            .Default(false)
            .Help("If selected the board_crashdump should reset the machine after\nsaving the state of the machine");

        this.Comment("Basic Options");

        Cxd56XoscClock = this.Config<int>("CXD56_XOSC_CLOCK")
            .Default(26000000);

        Cxd56Sph = this.Config<bool>("CXD56_SPH")
            .Default(static () => Symbols.Asmp.Raw);

        Cxd56Pmic = this.Config<bool>("CXD56_PMIC")
            .Default(() => SelectedCXD56xxCoreSelection.Is(CXD56xxCoreSelection.Maincore));

        if (Cxd56Pmic.Value)
        {
            if (Symbols.SchedWorkqueue.Value)
            {
                Cxd56PmicInt = this.Config<bool>("CXD56_PMIC_INT")
                    .Prompt("PMIC interrupt")
                    .Default(false)
                    .Help("Enable PMIC interrupt.");
            }
        }

        Cxd56Cpufifo = this.Config<bool>("CXD56_CPUFIFO")
            .Default(true);

        Cxd56Icc = this.Config<bool>("CXD56_ICC")
            .Default(true);

        if (Cxd56Cpufifo.Value)
        {
            Cxd56CpufifoEntries = this.Config<int>("CXD56_CPUFIFO_ENTRIES")
                .Prompt("CPU Tx FIFO elements")
                .Default(8);
        }

        if (Cxd56Icc.Value)
        {
            Cxd56CpufifoNbuffers = this.Config<int>("CXD56_CPUFIFO_NBUFFERS")
                .Prompt("CPU Rx FIFO elements")
                .Default(8);
        }

        Cxd56Farapi = this.Config<bool>("CXD56_FARAPI")
            .Default(() => SelectedCXD56xxCoreSelection.Is(CXD56xxCoreSelection.Maincore));

        if (Cxd56Farapi.Value)
        {
            FarApiConfiguration = this.Add(new Cxd56xxFarApiConfigurationMenu());
        }

        this.Comment("Timer Options");

        TimerOptions = this.Add(new Cxd56xxTimerOptionsMenu());

        this.Comment("Power Management Options");

        Cxd56Pm = this.Config<bool>("CXD56_PM", isMenu: true)
            .Prompt("Power Management")
            .Default(true);

        if (Cxd56Pm.Value)
        {
            CpufreqReleaseLock = this.Config<bool>("CPUFREQ_RELEASE_LOCK")
                .Prompt("Dynamic clock control")
                .Default(false)
                .Help("CPU frequency lock allows the system clock to be changed dynamically.\nAcquiring the higher frequency lock will improve the performance, but\nwill increase the power consumption. If this is enabled, the system\nclock is the lower frequency unless the frequency lock is acquired.\nIf disabled, the system clock will not change and will remain at the\nmaximum system clock.");

            Cxd56PmProcfs = this.Config<bool>("CXD56_PM_PROCFS")
                .Prompt("Power Management PROCFS support")
                .Default(false)
                .Help("Enable the power domain status or the clock frequency monitor.");

            Cxd56PmDebug = this.Config<bool>("CXD56_PM_DEBUG")
                .Prompt("Power Management Debug Features")
                .Default(false)
                .Help("Enable power management debug features.");

            if (Cxd56PmDebug.Value)
            {
                if (Symbols.DebugError.Value)
                {
                    Cxd56PmDebugError = this.Config<bool>("CXD56_PM_DEBUG_ERROR")
                        .Prompt("Power Management Error Output")
                        .Default(false)
                        .Help("Enable power management error output to SYSLOG.");
                }

                if (Symbols.DebugWarn.Value)
                {
                    Cxd56PmDebugWarn = this.Config<bool>("CXD56_PM_DEBUG_WARN")
                        .Prompt("Power Management Warnings Output")
                        .Default(false)
                        .Help("Enable power management warning output to SYSLOG.");
                }

                if (Symbols.DebugInfo.Value)
                {
                    Cxd56PmDebugInfo = this.Config<bool>("CXD56_PM_DEBUG_INFO")
                        .Prompt("Power Management Informational Output")
                        .Default(false)
                        .Help("Enable power management informational output to SYSLOG.");
                }
            }
        }

        Cxd56Gauge = this.Config<bool>("CXD56_GAUGE")
            .Prompt("CXD5247 battery gauge")
            .Default(false)
            .Help("Enable battery gauge driver.\nThis is not a lower half of power driver, but compatible with NuttX gauge driver.");
        if (Symbols.Cxd56Gauge.Value)
        {
            Symbols.BatteryGauge.Value = true;
        }

        Cxd56Charger = this.Config<bool>("CXD56_CHARGER")
            .Prompt("CXD5247 battery charger")
            .Default(false)
            .Help("Enable battery charger driver.\nThis is not a lower half of power driver, but compatible with NuttX charger driver.");
        if (Symbols.Cxd56Charger.Value)
        {
            Symbols.BatteryCharger.Value = true;
        }

        if (Cxd56Charger.Value)
        {
            Cxd56ChargerTempPrecise = this.Config<bool>("CXD56_CHARGER_TEMP_PRECISE")
                .Prompt("Precise Temperature")
                .Default(true)
                .Help("Get temperature precisely. If this option is enabled, driver calculate precisely\nfrom register value to degrees Celsius.\nThis option requires libm.");
        }

        this.Comment("NuttX style Audio Driver Support");

        NxAudioDriverSupport = this.Add(new Cxd56xxNxAudioDriverSupportMenu());

        this.Comment("Peripheral Support");

        PeripheralSupport = this.Add(new Cxd56xxPeripheralSupportMenu());

        this.Comment("Storage Options");

        StorageOptions = this.Add(new Cxd56xxStorageOptionsMenu());

        Cxd56Ge2d = this.Config<bool>("CXD56_GE2D")
            .Prompt("Graphics Engine")
            .Default(false)
            .Help("A hardware image processor device.");

        Cxd56Gnss = this.Config<bool>("CXD56_GNSS")
            .Prompt("GNSS device")
            .Default(false);

        if (Cxd56Gnss.Value)
        {
            GnssSettings = this.Add(new Cxd56xxGnssSettingsMenu());

            if (Cxd56Gnss.Value)
            {
                Cxd56Geofence = this.Config<bool>("CXD56_GEOFENCE")
                    .Prompt("Geofence Support")
                    .Default(true);
            }
        }

        if (Symbols.Smp.Value)
        {
            Cxd56Testset = this.Config<bool>("CXD56_TESTSET")
                .Prompt("Use custom testset for spinlock")
                .Default(true)
                .Help("Use custom testset");
        }

        if (Cxd56Testset.Value)
        {
            Cxd56TestsetWithHwsem = this.Config<bool>("CXD56_TESTSET_WITH_HWSEM")
                .Prompt("Use custom testset based on hardware semaphore")
                .Default(static () => !Symbols.Cxd56UseSysbus.Value);
        }

        Cxd56UseSysbus = this.Config<bool>("CXD56_USE_SYSBUS")
            .Prompt("Use the system bus for the data section")
            .Default(true)
            .Help("To make ldrex/strex work correctly, this option must be enabled");
        if (Symbols.Cxd56UseSysbus.Value)
        {
            if (Symbols.Elf.Value)
            {
                Symbols.ArchUseTextHeap.Value = true;
            }
        }

        Cxd56GnssRam = this.Config<bool>("CXD56_GNSS_RAM")
            .Prompt("Use GNSS RAM as general memory")
            .Default(() => !SelectedCXD56xxCoreSelection.Is(CXD56xxCoreSelection.Subcore))
            .Help("Enable to use GNSS RAM as general memory. As long as the GNSS feature\nis not used, GNSS RAM can be used as general memory. This memory is\n640KByte total, which is lower performance than the application RAM.");

        if (Cxd56GnssRam.Value)
        {
            Cxd56GnssHeap = this.Config<bool>("CXD56_GNSS_HEAP")
                .Prompt("Use GNSS RAM as heap memory")
                .Default(true)
                .Help("Enable to use GNSS RAM as heap memory.");
        }
    }
}

internal sealed class Cxd56xxFarApiConfigurationMenu : Menu
{
    public Config<bool> Cxd56FarapiVersionCheck { get; private set; } = null!;
    public Config<bool> Cxd56FarapiVersionFailedPanic { get; private set; } = null!;
    public Config<bool> Cxd56FarapiDebug { get; private set; } = null!;

    internal Cxd56xxFarApiConfigurationMenu() : base("Far API Configuration")
    {
        Cxd56FarapiVersionCheck = this.Config<bool>("CXD56_FARAPI_VERSION_CHECK")
            .Prompt("Far API Version Compatibility Check")
            .Default(true)
            .Help("Enable the Far API version compatibility check. If the version\nmismatch is detected during system boot up, the target system shows\nthe message to update the loader and gnssfw firmwares.");

        if (Cxd56FarapiVersionCheck.Value)
        {
            Cxd56FarapiVersionFailedPanic = this.Config<bool>("CXD56_FARAPI_VERSION_FAILED_PANIC")
                .Prompt("Far API Version Check Failed to PANIC")
                .Default(false)
                .Help("If the version mismatch is detected, do PANIC() to stop the system.");
        }

        Cxd56FarapiDebug = this.Config<bool>("CXD56_FARAPI_DEBUG")
            .Prompt("Debug Far API");
    }
}

internal sealed class Cxd56xxTimerOptionsMenu : Menu
{
    public enum TimerDividerSelection { Value1, Value16, Value256 }
    public Config<bool> Cxd56Rtc { get; private set; } = null!;
    public Config<bool> Cxd56RtcLateinit { get; private set; } = null!;
    public Config<bool> Cxd56Timer { get; private set; } = null!;
    public Choice<TimerDividerSelection> SelectedTimerDividerSelection { get; private set; } = null!;
    public Config<bool> Cxd56Wdt { get; private set; } = null!;
    public Config<bool> Cxd56WdtInterrupt { get; private set; } = null!;
    public Config<bool> Cxd56WdtRegdebug { get; private set; } = null!;

    internal Cxd56xxTimerOptionsMenu() : base("Timer Options")
    {
        Cxd56Rtc = this.Config<bool>("CXD56_RTC", isMenu: true)
            .Prompt("Real Time Clock (RTC)")
            .Default(true)
            .Help("Support RTC");

        if (Cxd56Rtc.Value)
        {
            Cxd56RtcLateinit = this.Config<bool>("CXD56_RTC_LATEINIT")
                .Prompt("Late RTC initialization")
                .Default(true)
                .Help("Enable the late RTC initialization after waiting until the external\nCXD5247 RTC clock is stable. It will take 2 seconds typically at the\ninitial boot by power on reset.");
        }

        Cxd56Timer = this.Config<bool>("CXD56_TIMER", isMenu: true)
            .Prompt("Timer")
            .Default(true);
        if (Symbols.Cxd56Timer.Value)
        {
            Symbols.Timer.Value = true;
        }

        if (Cxd56Timer.Value)
        {
            SelectedTimerDividerSelection = this.Choice<TimerDividerSelection>(choice =>
            {
                choice.Prompt("Timer divider selection");
                choice.Default(TimerDividerSelection.Value1);
                choice.Help("Timer divider selects 1, 16 or 256. The smaller the divider, the higher\ntime resolution, but the shorter the maximum time until wrap-around.");

                choice.Option(TimerDividerSelection.Value1, "CXD56_TIMER_DIVIDER_1", "Divider 1");

                choice.Option(TimerDividerSelection.Value16, "CXD56_TIMER_DIVIDER_16", "Divider 16");

                choice.Option(TimerDividerSelection.Value256, "CXD56_TIMER_DIVIDER_256", "Divider 256");
            });
        }

        Cxd56Wdt = this.Config<bool>("CXD56_WDT", isMenu: true)
            .Prompt("Watchdog Timer (WDT)")
            .Default(true);
        if (Symbols.Cxd56Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        if (Cxd56Wdt.Value)
        {
            Cxd56WdtInterrupt = this.Config<bool>("CXD56_WDT_INTERRUPT")
                .Prompt("Interrupt on timeout")
                .Default(true)
                .Help("This watchdog timer run 2 laps as long as the counter is not reloaded.\nIn the first lap, the watchdog interrupt occurs. Without interrupt\nclear, The reset signal is asserted in the second timeout. This setting\nenables the first interrupt.");

            if (Symbols.DebugWatchdogInfo.Value)
            {
                Cxd56WdtRegdebug = this.Config<bool>("CXD56_WDT_REGDEBUG")
                    .Prompt("Register level debug")
                    .Default(false)
                    .Help("Enable low-level register debug output");
            }
        }
    }
}

internal sealed class Cxd56xxNxAudioDriverSupportMenu : Menu
{
    public Config<bool> AudioCxd56 { get; private set; } = null!;
    public Config<bool> AudioCxd56Src { get; private set; } = null!;
    public Config<int> Cxd56AudioNumBuffers { get; private set; } = null!;
    public Config<int> Cxd56AudioBufferSize { get; private set; } = null!;
    public Config<int> Cxd56AudioWorkerStacksize { get; private set; } = null!;

    internal Cxd56xxNxAudioDriverSupportMenu() : base("NX Audio Driver Support")
    {
        if (Symbols.Audio.Value)
        {
            AudioCxd56 = this.Config<bool>("AUDIO_CXD56")
                .Prompt("CXD56 audio driver")
                .Default(false)
                .Help("Enable support for audio playback using the CXD5247 chip on the\nCXD56 Spresense board.");
            if (Symbols.AudioCxd56.Value)
            {
                Symbols.AudioDriverSpecificBuffers.Value = true;
            }
        }

        if (AudioCxd56.Value)
        {
            if (Symbols.AudioDriverSpecificBuffers.Value)
            {
                AudioCxd56Src = this.Config<bool>("AUDIO_CXD56_SRC")
                    .Prompt("CXD56 audio sample rate converter")
                    .Default(false)
                    .Help("Enable support for audio playback using the CXD5247 chip on the\nCXD56 Spresense board with sample rate converter.");
                if (Symbols.AudioCxd56Src.Value)
                {
                    Symbols.AudioSrc.Value = true;
                }

                Cxd56AudioNumBuffers = this.Config<int>("CXD56_AUDIO_NUM_BUFFERS")
                    .Prompt("Number of audio buffers to use")
                    .Default(4);

                Cxd56AudioBufferSize = this.Config<int>("CXD56_AUDIO_BUFFER_SIZE")
                    .Prompt("Size of each audio buffer")
                    .Default(4096);
            }

            Cxd56AudioWorkerStacksize = this.Config<int>("CXD56_AUDIO_WORKER_STACKSIZE")
                .Prompt("Worker thread stack size")
                .Default(768);
        }
    }
}

internal sealed class Cxd56xxPeripheralSupportMenu : Menu
{
    public enum Spi5PinConfiguration { Emmc, Sdio }
    public enum InputGain { M6db, Value0db, Value6db, Value12db, Value14db }
    public enum InputGain2 { M6db, Value0db, Value6db, Value12db, Value14db }
    public enum SelectLpadcChannel { Lpadc0, Lpadc1, Lpadc2, Lpadc3, Lpadc01, LpadcAll }
    public enum ScuClockMode { Value32k, Rcosc, Xosc }
    public enum Scu32kClockSource { Rcrtc, Rtc }
    public Config<bool> Cxd56Dmac { get; private set; } = null!;
    public Config<bool> Cxd56GpioIrq { get; private set; } = null!;
    public Config<bool> Cxd56Uart0 { get; private set; } = null!;
    public Config<int> Cxd56Uart0Baud { get; private set; } = null!;
    public Config<int> Cxd56Uart0Parity { get; private set; } = null!;
    public Config<int> Cxd56Uart0Bits { get; private set; } = null!;
    public Config<int> Cxd56Uart02stop { get; private set; } = null!;
    public Config<bool> Cxd56Uart0Flowcontrol { get; private set; } = null!;
    public Config<bool> Cxd56Uart1 { get; private set; } = null!;
    public Config<bool> Cxd56Uart2 { get; private set; } = null!;
    public Config<bool> Cxd56Spi { get; private set; } = null!;
    public Config<bool> Cxd56SpiDriver { get; private set; } = null!;
    public Config<int> Cxd56SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Cxd56Spi0 { get; private set; } = null!;
    public Config<bool> Cxd56Spi3 { get; private set; } = null!;
    public Config<bool> Cxd56Spi3Scuseq { get; private set; } = null!;
    public Config<bool> Cxd56Spi3Cs0 { get; private set; } = null!;
    public Config<bool> Cxd56Spi3Cs1 { get; private set; } = null!;
    public Config<bool> Cxd56Spi3Cs2 { get; private set; } = null!;
    public Config<bool> Cxd56Spi4 { get; private set; } = null!;
    public Config<bool> Cxd56DmacSpi4Tx { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi4TxCh { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi4TxMaxsize { get; private set; } = null!;
    public Config<bool> Cxd56DmacSpi4Rx { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi4RxCh { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi4RxMaxsize { get; private set; } = null!;
    public Config<bool> Cxd56Spi5 { get; private set; } = null!;
    public Choice<Spi5PinConfiguration> SelectedSpi5PinConfiguration { get; private set; } = null!;
    public Config<bool> Cxd56DmacSpi5Tx { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi5TxCh { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi5TxMaxsize { get; private set; } = null!;
    public Config<bool> Cxd56DmacSpi5Rx { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi5RxCh { get; private set; } = null!;
    public Config<int> Cxd56DmacSpi5RxMaxsize { get; private set; } = null!;
    public Config<bool> Cxd56I2c { get; private set; } = null!;
    public Config<bool> Cxd56I2c0 { get; private set; } = null!;
    public Config<bool> Cxd56I2c0Scuseq { get; private set; } = null!;
    public Config<bool> Cxd56I2c1 { get; private set; } = null!;
    public Config<bool> Cxd56I2c1Scuseq { get; private set; } = null!;
    public Config<bool> Cxd56I2c2 { get; private set; } = null!;
    public Config<bool> Cxd56I2cDriver { get; private set; } = null!;
    public Config<bool> Cxd56Usbdev { get; private set; } = null!;
    public Config<bool> Cxd56Pwm { get; private set; } = null!;
    public Config<bool> Cxd56Pwm0 { get; private set; } = null!;
    public Config<bool> Cxd56Pwm1 { get; private set; } = null!;
    public Config<bool> Cxd56Pwm2 { get; private set; } = null!;
    public Config<bool> Cxd56Pwm3 { get; private set; } = null!;
    public Config<bool> Cxd56Adc { get; private set; } = null!;
    public Config<bool> Cxd56Hpadc0 { get; private set; } = null!;
    public Config<int> Cxd56Hpadc0Freq { get; private set; } = null!;
    public Choice<InputGain> SelectedInputGain { get; private set; } = null!;
    public Config<int> Cxd56Hpadc0Offset { get; private set; } = null!;
    public Config<int> Cxd56Hpadc0Gain { get; private set; } = null!;
    public Config<int> Cxd56Hpadc0Fsize { get; private set; } = null!;
    public Config<bool> Cxd56Hpadc0Highspeed { get; private set; } = null!;
    public Config<bool> Cxd56Hpadc1 { get; private set; } = null!;
    public Config<int> Cxd56Hpadc1Freq { get; private set; } = null!;
    public Choice<InputGain2> SelectedInputGain2 { get; private set; } = null!;
    public Config<int> Cxd56Hpadc1Offset { get; private set; } = null!;
    public Config<int> Cxd56Hpadc1Gain { get; private set; } = null!;
    public Config<int> Cxd56Hpadc1Fsize { get; private set; } = null!;
    public Config<bool> Cxd56Lpadc { get; private set; } = null!;
    public Choice<SelectLpadcChannel> SelectedSelectLpadcChannel { get; private set; } = null!;
    public Cxd56xxLpadc0Menu Lpadc0 { get; private set; } = null!;
    public Cxd56xxLpadc1Menu Lpadc1 { get; private set; } = null!;
    public Cxd56xxLpadc2Menu Lpadc2 { get; private set; } = null!;
    public Cxd56xxLpadc3Menu Lpadc3 { get; private set; } = null!;
    public Config<bool> Cxd56Scu { get; private set; } = null!;
    public Config<int> Cxd56ScuPrediv { get; private set; } = null!;
    public Choice<ScuClockMode> SelectedScuClockMode { get; private set; } = null!;
    public Config<int> Cxd56ScuXoscDiv { get; private set; } = null!;
    public Choice<Scu32kClockSource> SelectedScu32kClockSource { get; private set; } = null!;
    public Config<bool> Cxd56ScuDebug { get; private set; } = null!;
    public Config<bool> Cxd56ScuDebugErr { get; private set; } = null!;
    public Config<bool> Cxd56ScuDebugWarn { get; private set; } = null!;
    public Config<bool> Cxd56ScuDebugInfo { get; private set; } = null!;
    public Config<bool> Cxd56Udmac { get; private set; } = null!;
    public Config<bool> Cxd56Cisif { get; private set; } = null!;
    public Config<bool> Cxd56Hostif { get; private set; } = null!;
    public Config<bool> Cxd56HostifDebug { get; private set; } = null!;
    public Config<bool> Cxd56HostifDebugError { get; private set; } = null!;
    public Config<bool> Cxd56HostifDebugWarn { get; private set; } = null!;
    public Config<bool> Cxd56HostifDebugInfo { get; private set; } = null!;

    internal Cxd56xxPeripheralSupportMenu() : base("Peripheral Support")
    {
        Cxd56Dmac = this.Config<bool>("CXD56_DMAC")
            .Prompt("DMAC")
            .Default(true)
            .Help("Enables DMAC\nCurrently supports SPI4 TX/RX and SPI5 TX/RX");

        Cxd56GpioIrq = this.Config<bool>("CXD56_GPIO_IRQ")
            .Prompt("GPIO interrupt")
            .Default(true)
            .Help("Enable support for GPIO interrupts");

        Cxd56Uart0 = this.Config<bool>("CXD56_UART0")
            .Prompt("UART0")
            .Default(false)
            .Help("UART interface with hardware flow control in the application subsystem.");

        if (Cxd56Uart0.Value)
        {
            Cxd56Uart0Baud = this.Config<int>("CXD56_UART0_BAUD")
                .Prompt("CXD56 UART0 BAUD")
                .Default(921600);

            Cxd56Uart0Parity = this.Config<int>("CXD56_UART0_PARITY")
                .Prompt("CXd56 UART0 parity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("CXD56 UART0 parity.  0=None, 1=Odd, 2=Even.  Default: None");

            Cxd56Uart0Bits = this.Config<int>("CXD56_UART0_BITS")
                .Prompt("CXD56 UART0 number of bits")
                .Default(8)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("8"))
                .Help("CXD56 UART0 number of bits.  Default: 8");

            Cxd56Uart02stop = this.Config<int>("CXD56_UART0_2STOP")
                .Prompt("CXD56 UART0 two stop bits")
                .Default(0)
                .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

            Cxd56Uart0Flowcontrol = this.Config<bool>("CXD56_UART0_FLOWCONTROL")
                .Prompt("CXD56 UART0 flow control")
                .Default(false)
                .Help("Enable CXD56 UART0 RTS flow control");
        }

        Cxd56Uart1 = this.Config<bool>("CXD56_UART1")
            .Prompt("UART1")
            .Default(true)
            .Help("UART interface in the communication subsystem. This doesn't have any\nhardware flow control, and is mainly used for debug console.");
        if (Symbols.Cxd56Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Cxd56Uart2 = this.Config<bool>("CXD56_UART2")
            .Prompt("UART2")
            .Default(false)
            .Help("UART interface with hardware flow control in the application subsystem.");
        if (Symbols.Cxd56Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
        }

        Cxd56Spi = this.Config<bool>("CXD56_SPI")
            .Prompt("SPI");

        if (Cxd56Spi.Value)
        {
            Cxd56SpiDriver = this.Config<bool>("CXD56_SPI_DRIVER")
                .Prompt("SPI character driver")
                .Default(true)
                .Help("Build in support for a character driver at /dev/spi[N] that may be\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.");
            if (Symbols.Cxd56SpiDriver.Value)
            {
                Symbols.SpiDriver.Value = true;
            }

            if (Cxd56Dmac.Value)
            {
                Cxd56SpiDmathreshold = this.Config<int>("CXD56_SPI_DMATHRESHOLD")
                    .Prompt("SPI DMA threshold")
                    .Default(64)
                    .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
            }

            Cxd56Spi0 = this.Config<bool>("CXD56_SPI0")
                .Prompt("SPI0");

            Cxd56Spi3 = this.Config<bool>("CXD56_SPI3", isMenu: true)
                .Prompt("SPI3");

            if (Cxd56Spi3.Value)
            {
                if (Symbols.Cxd56Scu.Value)
                {
                    Cxd56Spi3Scuseq = this.Config<bool>("CXD56_SPI3_SCUSEQ")
                        .Prompt("SCU Sequencer")
                        .Default(true)
                        .Help("Use the sensor control unit (SCU) sequencer.");
                }

                Cxd56Spi3Cs0 = this.Config<bool>("CXD56_SPI3_CS0")
                    .Prompt("SPI3 Chip Select 0")
                    .Default(true)
                    .Help("Enable chip select 0 of SPI3");

                Cxd56Spi3Cs1 = this.Config<bool>("CXD56_SPI3_CS1")
                    .Prompt("SPI3 Chip Select 1")
                    .Default(false)
                    .Help("Enable chip select 1 of SPI3");

                Cxd56Spi3Cs2 = this.Config<bool>("CXD56_SPI3_CS2")
                    .Prompt("SPI3 Chip Select 2")
                    .Default(false)
                    .Help("Enable chip select 2 of SPI3");
            }

            Cxd56Spi4 = this.Config<bool>("CXD56_SPI4", isMenu: true)
                .Prompt("SPI4");

            if (Cxd56Spi4.Value)
            {
                Cxd56DmacSpi4Tx = this.Config<bool>("CXD56_DMAC_SPI4_TX")
                    .Prompt("DMAC support for SPI4 TX")
                    .Default(false)
                    .Help("Enables DMAC for SPI4 TX");
                if (Symbols.Cxd56DmacSpi4Tx.Value)
                {
                    Symbols.Cxd56Dmac.Value = true;
                }

                if (Cxd56DmacSpi4Tx.Value)
                {
                    Cxd56DmacSpi4TxCh = this.Config<int>("CXD56_DMAC_SPI4_TX_CH")
                        .Prompt("TX channel")
                        .Default(2)
                        .Range(static () => RuleValue.From("2"), static () => RuleValue.From("6"));

                    Cxd56DmacSpi4TxMaxsize = this.Config<int>("CXD56_DMAC_SPI4_TX_MAXSIZE")
                        .Prompt("Max size to be sent in bytes")
                        .Default(192000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1572864"))
                        .Help("This value should be same as RX.");
                }

                Cxd56DmacSpi4Rx = this.Config<bool>("CXD56_DMAC_SPI4_RX")
                    .Prompt("DMAC support for SPI4 RX")
                    .Default(false)
                    .Help("Enables DMAC for SPI4 RX");
                if (Symbols.Cxd56DmacSpi4Rx.Value)
                {
                    Symbols.Cxd56Dmac.Value = true;
                }

                if (Cxd56DmacSpi4Rx.Value)
                {
                    Cxd56DmacSpi4RxCh = this.Config<int>("CXD56_DMAC_SPI4_RX_CH")
                        .Prompt("RX channel")
                        .Default(3)
                        .Range(static () => RuleValue.From("2"), static () => RuleValue.From("6"));

                    Cxd56DmacSpi4RxMaxsize = this.Config<int>("CXD56_DMAC_SPI4_RX_MAXSIZE")
                        .Prompt("Max size to be received in bytes")
                        .Default(192000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1572864"))
                        .Help("This value should be same as TX.");
                }
            }

            Cxd56Spi5 = this.Config<bool>("CXD56_SPI5", isMenu: true)
                .Prompt("SPI5");

            if (Cxd56Spi5.Value)
            {
                SelectedSpi5PinConfiguration = this.Choice<Spi5PinConfiguration>(choice =>
                {
                    choice.Prompt("SPI5 pin configuration");
                    choice.Default(Spi5PinConfiguration.Emmc);

                    choice.Option(Spi5PinConfiguration.Emmc, "CXD56_SPI5_PINMAP_EMMC", "SPI5 pin assign to eMMC")
                        .Help("SPI5 assigns to the shared pins with eMMC.");

                    choice.Option(Spi5PinConfiguration.Sdio, "CXD56_SPI5_PINMAP_SDIO", "SPI5 pin assign to SDIO")
                        .Help("SPI5 assigns to the shared pins with SDIO.");
                });

                Cxd56DmacSpi5Tx = this.Config<bool>("CXD56_DMAC_SPI5_TX")
                    .Prompt("DMAC support for SPI5 TX")
                    .Default(false)
                    .Help("Enables DMAC for SPI5 TX");
                if (Symbols.Cxd56DmacSpi5Tx.Value)
                {
                    Symbols.Cxd56Dmac.Value = true;
                }

                if (Cxd56DmacSpi5Tx.Value)
                {
                    Cxd56DmacSpi5TxCh = this.Config<int>("CXD56_DMAC_SPI5_TX_CH")
                        .Prompt("TX channel")
                        .Default(4)
                        .Range(static () => RuleValue.From("2"), static () => RuleValue.From("6"));

                    Cxd56DmacSpi5TxMaxsize = this.Config<int>("CXD56_DMAC_SPI5_TX_MAXSIZE")
                        .Prompt("Max size to be sent in bytes")
                        .Default(1516)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1572864"))
                        .Help("This value should be same as RX.");
                }

                Cxd56DmacSpi5Rx = this.Config<bool>("CXD56_DMAC_SPI5_RX")
                    .Prompt("DMAC support for SPI5 RX")
                    .Default(false)
                    .Help("Enables DMAC for SPI5 RX");
                if (Symbols.Cxd56DmacSpi5Rx.Value)
                {
                    Symbols.Cxd56Dmac.Value = true;
                }

                if (Cxd56DmacSpi5Rx.Value)
                {
                    Cxd56DmacSpi5RxCh = this.Config<int>("CXD56_DMAC_SPI5_RX_CH")
                        .Prompt("RX channel")
                        .Default(5)
                        .Range(static () => RuleValue.From("2"), static () => RuleValue.From("6"));

                    Cxd56DmacSpi5RxMaxsize = this.Config<int>("CXD56_DMAC_SPI5_RX_MAXSIZE")
                        .Prompt("Max size to be received in bytes")
                        .Default(1516)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1572864"))
                        .Help("This value should be same as TX.");
                }
            }
        }

        Cxd56I2c = this.Config<bool>("CXD56_I2C")
            .Prompt("I2C");
        if (Symbols.Cxd56I2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Cxd56I2c.Value)
        {
            Cxd56I2c0 = this.Config<bool>("CXD56_I2C0", isMenu: true)
                .Prompt("I2C0");

            if (Cxd56I2c0.Value)
            {
                if (Symbols.Cxd56Scu.Value)
                {
                    Cxd56I2c0Scuseq = this.Config<bool>("CXD56_I2C0_SCUSEQ")
                        .Prompt("SCU Sequencer")
                        .Default(true)
                        .Help("Use the sensor control unit (SCU) sequencer.");
                }
            }

            Cxd56I2c1 = this.Config<bool>("CXD56_I2C1", isMenu: true)
                .Prompt("I2C1");

            if (Cxd56I2c1.Value)
            {
                if (Symbols.Cxd56Scu.Value)
                {
                    Cxd56I2c1Scuseq = this.Config<bool>("CXD56_I2C1_SCUSEQ")
                        .Prompt("SCU Sequencer")
                        .Default(true)
                        .Help("Use the sensor control unit (SCU) sequencer.");
                }
            }

            Cxd56I2c2 = this.Config<bool>("CXD56_I2C2")
                .Prompt("I2C2");

            Cxd56I2cDriver = this.Config<bool>("CXD56_I2C_DRIVER")
                .Prompt("I2C character driver")
                .Default(false)
                .Help("Build in support for a character driver at /dev/i2c[N] that may be\nused to perform I2C bus transfers from applications.  The intent of\nthis driver is to support I2C testing.  It is not suitable for use\nin any real driver application.");
            if (Symbols.Cxd56I2cDriver.Value)
            {
                Symbols.I2cDriver.Value = true;
            }
        }

        Cxd56Usbdev = this.Config<bool>("CXD56_USBDEV")
            .Prompt("USB")
            .Default(false)
            .Help("Enables USB");

        Cxd56Pwm = this.Config<bool>("CXD56_PWM")
            .Prompt("PWM");

        if (Cxd56Pwm.Value)
        {
            Cxd56Pwm0 = this.Config<bool>("CXD56_PWM0")
                .Prompt("PWM0")
                .Default(false)
                .Help("Enable PWM channel 0");

            Cxd56Pwm1 = this.Config<bool>("CXD56_PWM1")
                .Prompt("PWM1")
                .Default(false)
                .Help("Enable PWM channel 1");

            Cxd56Pwm2 = this.Config<bool>("CXD56_PWM2")
                .Prompt("PWM2")
                .Default(false)
                .Help("Enable PWM channel 2");

            Cxd56Pwm3 = this.Config<bool>("CXD56_PWM3")
                .Prompt("PWM3")
                .Default(false)
                .Help("Enable PWM channel 3");
        }

        if (Symbols.Cxd56Scu.Value)
        {
            Cxd56Adc = this.Config<bool>("CXD56_ADC")
                .Prompt("ADC")
                .Default(false)
                .Help("Support ADC interface");
        }

        if (Cxd56Adc.Value)
        {
            Cxd56Hpadc0 = this.Config<bool>("CXD56_HPADC0", isMenu: true)
                .Prompt("HPADC0")
                .Default(false);

            if (Cxd56Hpadc0.Value)
            {
                Cxd56Hpadc0Freq = this.Config<int>("CXD56_HPADC0_FREQ")
                    .Prompt("Coefficient of sampling frequency")
                    .Default(11, when: static () => Symbols.Cxd56Scu32K.Value)
                    .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value)
                    .Default(7, when: static () => Symbols.Cxd56ScuXosc.Value)
                    .Range(static () => RuleValue.From("9"), static () => RuleValue.From("11"), when: static () => Symbols.Cxd56Scu32K.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Cxd56ScuRcosc.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Cxd56ScuXosc.Value)
                    .Help("This configuration set to sampling frequency calculated by the following formula.\n        Sampling frequency = adc clock / 2 ^ n [Hz]\n        adc clock = SCU32K       : if SCU clock is SCU32K.\n        adc clock = RCOSC / 4    : if SCU clock is RCOSC.\n        adc clock = XOSC / 3 / 4 : if SCU clock is XOSC 26MHz.\nNote. Setable range depends on the SCU clock mode.\n        SCU32K : 9 to 11\n        RCOSC  : 0 to 7 (0 ~ 6 : over-sampling mode)\n        XOSC   : 0 to 7 (0 ~ 6 : over-sampling mode)");

                SelectedInputGain = this.Choice<InputGain>(choice =>
                {
                    choice.Prompt("Input Gain");
                    choice.Default(InputGain.Value0db);

                    choice.Option(InputGain.M6db, "CXD56_HPADC0_INPUT_GAIN_M6DB", "-6 dB");

                    choice.Option(InputGain.Value0db, "CXD56_HPADC0_INPUT_GAIN_0DB", "0 dB");

                    choice.Option(InputGain.Value6db, "CXD56_HPADC0_INPUT_GAIN_6DB", "+6 dB");

                    choice.Option(InputGain.Value12db, "CXD56_HPADC0_INPUT_GAIN_12DB", "+12 dB");

                    choice.Option(InputGain.Value14db, "CXD56_HPADC0_INPUT_GAIN_14DB", "+14 dB");
                });

                Cxd56Hpadc0Offset = this.Config<int>("CXD56_HPADC0_OFFSET")
                    .Prompt("Offset")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

                Cxd56Hpadc0Gain = this.Config<int>("CXD56_HPADC0_GAIN")
                    .Prompt("Gain")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

                Cxd56Hpadc0Fsize = this.Config<int>("CXD56_HPADC0_FSIZE")
                    .Prompt("SCU FIFO size")
                    .Default(64)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
                    .Help("SCU FIFO size");

                if (!Symbols.Cxd56Lpadc.Value && !Symbols.Cxd56Hpadc1.Value && !Cxd56I2c0Scuseq.Value && !Cxd56I2c1Scuseq.Value && !Cxd56Spi3Scuseq.Value)
                {
                    Cxd56Hpadc0Highspeed = this.Config<bool>("CXD56_HPADC0_HIGHSPEED")
                        .Prompt("High speed support")
                        .Default(false)
                        .Help("Enable high-speed ADC. It supports a sampling rate of up to 512kHz\nonly for HPADC0. In other to use the 512kHz sampling rate, SCU clock\nmode should be selected CXD56_SCU_XOSC, and Coefficient of sampling\nfrequency CXD56_HPADC0_FREQ should be set 2. When this is enabled,\nother ADC channels and SCU sequencers cannot be used at the same time.");
                }
            }

            Cxd56Hpadc1 = this.Config<bool>("CXD56_HPADC1", isMenu: true)
                .Prompt("HPADC1")
                .Default(false);

            if (Cxd56Hpadc1.Value)
            {
                Cxd56Hpadc1Freq = this.Config<int>("CXD56_HPADC1_FREQ")
                    .Prompt("Coefficient of sampling frequency")
                    .Default(11, when: static () => Symbols.Cxd56Scu32K.Value)
                    .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value)
                    .Default(7, when: static () => Symbols.Cxd56ScuXosc.Value)
                    .Range(static () => RuleValue.From("9"), static () => RuleValue.From("11"), when: static () => Symbols.Cxd56Scu32K.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Cxd56ScuRcosc.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => Symbols.Cxd56ScuXosc.Value)
                    .Help("This configuration set to sampling frequency calculated by the following formula.\n        Sampling frequency = adc clock / 2 ^ n [Hz]\n        adc clock = SCU32K       : if SCU clock is SCU32K.\n        adc clock = RCOSC / 4    : if SCU clock is RCOSC.\n        adc clock = XOSC / 3 / 4 : if SCU clock is XOSC 26MHz.\nNote. Setable range depends on the SCU clock mode.\n        SCU32K : 9 to 11\n        RCOSC  : 0 to 7 (0 ~ 6 : over-sampling mode)\n        XOSC   : 0 to 7 (0 ~ 6 : over-sampling mode)");

                SelectedInputGain2 = this.Choice<InputGain2>(choice =>
                {
                    choice.Prompt("Input Gain");
                    choice.Default(InputGain2.Value0db);

                    choice.Option(InputGain2.M6db, "CXD56_HPADC1_INPUT_GAIN_M6DB", "-6 dB");

                    choice.Option(InputGain2.Value0db, "CXD56_HPADC1_INPUT_GAIN_0DB", "0 dB");

                    choice.Option(InputGain2.Value6db, "CXD56_HPADC1_INPUT_GAIN_6DB", "+6 dB");

                    choice.Option(InputGain2.Value12db, "CXD56_HPADC1_INPUT_GAIN_12DB", "+12 dB");

                    choice.Option(InputGain2.Value14db, "CXD56_HPADC1_INPUT_GAIN_14DB", "+14 dB");
                });

                Cxd56Hpadc1Offset = this.Config<int>("CXD56_HPADC1_OFFSET")
                    .Prompt("Offset")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

                Cxd56Hpadc1Gain = this.Config<int>("CXD56_HPADC1_GAIN")
                    .Prompt("Gain")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

                Cxd56Hpadc1Fsize = this.Config<int>("CXD56_HPADC1_FSIZE")
                    .Prompt("SCU FIFO size")
                    .Default(64)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
                    .Help("SCU FIFO size");
            }

            Cxd56Lpadc = this.Config<bool>("CXD56_LPADC")
                .Prompt("LPADC")
                .Default(false);

            if (Cxd56Lpadc.Value)
            {
                SelectedSelectLpadcChannel = this.Choice<SelectLpadcChannel>(choice =>
                {
                    choice.Prompt("Select LPADC channel");
                    choice.Default(SelectLpadcChannel.LpadcAll);

                    choice.Option(SelectLpadcChannel.Lpadc0, "CXD56_LPADC0", "LPADC channel 0")
                        .Help("Enable LPADC channel 0.\nOther LPADC channel can not be used.");

                    choice.Option(SelectLpadcChannel.Lpadc1, "CXD56_LPADC1", "LPADC channel 1")
                        .Help("Enable LPADC channel 1.\nOther LPADC channel can not be used.");

                    choice.Option(SelectLpadcChannel.Lpadc2, "CXD56_LPADC2", "LPADC channel 2")
                        .Help("Enable LPADC channel 2.\nOther LPADC channel can not be used.");

                    choice.Option(SelectLpadcChannel.Lpadc3, "CXD56_LPADC3", "LPADC channel 3")
                        .Help("Enable LPADC channel 3.\nOther LPADC channel can not be used.");

                    choice.Option(SelectLpadcChannel.Lpadc01, "CXD56_LPADC0_1", "LPADC channel 0 and channel 1")
                        .Help("Enable LPADC channel 0 and LPADC channel 1.\nSwitch the LPADC channel 0 sampling and LPADC channel 1 sampling in time division.");

                    choice.Option(SelectLpadcChannel.LpadcAll, "CXD56_LPADC_ALL", "LPADC all channels")
                        .Help("Enable LPADC all channels.\nSwitch the LPADC all channels sampling in time division.");
                });

                if (SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc0) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc01) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.LpadcAll))
                {
                    Lpadc0 = this.Add(new Cxd56xxLpadc0Menu());
                }

                if (SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc1) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc01) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.LpadcAll))
                {
                    Lpadc1 = this.Add(new Cxd56xxLpadc1Menu());
                }

                if (SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc2) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.LpadcAll))
                {
                    Lpadc2 = this.Add(new Cxd56xxLpadc2Menu());
                }

                if (SelectedSelectLpadcChannel.Is(SelectLpadcChannel.Lpadc3) || SelectedSelectLpadcChannel.Is(SelectLpadcChannel.LpadcAll))
                {
                    Lpadc3 = this.Add(new Cxd56xxLpadc3Menu());
                }
            }
        }

        Cxd56Scu = this.Config<bool>("CXD56_SCU", isMenu: true)
            .Prompt("Sensor Control Unit (SCU)")
            .Default(true);

        if (Cxd56Scu.Value)
        {
            Cxd56ScuPrediv = this.Config<int>("CXD56_SCU_PREDIV")
                .Prompt("Sequencer Sampling Predivider")
                .Default(64)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Help("This configuration related to maximum sampling rate based\non 32.768KHz.\ne.g. 32768 / 64 = 512 (samples)");

            SelectedScuClockMode = this.Choice<ScuClockMode>(choice =>
            {
                choice.Prompt("SCU clock mode");
                choice.Default(ScuClockMode.Rcosc);

                choice.Option(ScuClockMode.Value32k, "CXD56_SCU_32K", "Same with SCU32K");

                choice.Option(ScuClockMode.Rcosc, "CXD56_SCU_RCOSC", "RCOSC");

                choice.Option(ScuClockMode.Xosc, "CXD56_SCU_XOSC", "XOSC");
            });

            if (SelectedScuClockMode.Is(ScuClockMode.Xosc))
            {
                Cxd56ScuXoscDiv = this.Config<int>("CXD56_SCU_XOSC_DIV")
                    .Prompt("SCU XOSC predivider")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"));
            }

            SelectedScu32kClockSource = this.Choice<Scu32kClockSource>(choice =>
            {
                choice.Prompt("SCU32K clock source");
                choice.Default(Scu32kClockSource.Rtc);

                choice.Option(Scu32kClockSource.Rcrtc, "CXD56_SCU32K_RCRTC", "RCRTC");

                choice.Option(Scu32kClockSource.Rtc, "CXD56_SCU32K_RTC", "RTC");
            });

            Cxd56ScuDebug = this.Config<bool>("CXD56_SCU_DEBUG")
                .Prompt("SCU Debug")
                .Default(false);

            if (Cxd56ScuDebug.Value)
            {
                Cxd56ScuDebugErr = this.Config<bool>("CXD56_SCU_DEBUG_ERR")
                    .Prompt("Error Messages")
                    .Default(false);
            }

            if (Cxd56ScuDebugErr.Value)
            {
                Cxd56ScuDebugWarn = this.Config<bool>("CXD56_SCU_DEBUG_WARN")
                    .Prompt("Warning Messages")
                    .Default(false);
            }

            if (Cxd56ScuDebugWarn.Value)
            {
                Cxd56ScuDebugInfo = this.Config<bool>("CXD56_SCU_DEBUG_INFO")
                    .Prompt("Info Messages")
                    .Default(false);
            }

            Cxd56Udmac = this.Config<bool>("CXD56_UDMAC")
                .Prompt("DMAC support")
                .Default(true)
                .Help("Use DMAC for reading sensing data from SCU FIFO.");
            if (Symbols.Cxd56Udmac.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        Cxd56Cisif = this.Config<bool>("CXD56_CISIF")
            .Prompt("CMOS image sensor interface")
            .Default(false)
            .Help("CMOS image sensor interface for cx5602 chip");

        Cxd56Hostif = this.Config<bool>("CXD56_HOSTIF")
            .Prompt("Host interface")
            .Default(false)
            .Help("Host interface supports I2C or SPI slave feature.");

        if (Cxd56Hostif.Value)
        {
            Cxd56HostifDebug = this.Config<bool>("CXD56_HOSTIF_DEBUG")
                .Prompt("Host interface Debug Features")
                .Default(false)
                .Help("Enable host interface device debug features.");
        }

        if (Cxd56HostifDebug.Value)
        {
            if (Symbols.DebugError.Value)
            {
                Cxd56HostifDebugError = this.Config<bool>("CXD56_HOSTIF_DEBUG_ERROR")
                    .Prompt("Host interface Error Output")
                    .Default(false)
                    .Help("Enable host interface error output to SYSLOG.");
            }

            if (Symbols.DebugWarn.Value)
            {
                Cxd56HostifDebugWarn = this.Config<bool>("CXD56_HOSTIF_DEBUG_WARN")
                    .Prompt("Host interface Warnings Output")
                    .Default(false)
                    .Help("Enable host interface warning output to SYSLOG.");
            }

            if (Symbols.DebugInfo.Value)
            {
                Cxd56HostifDebugInfo = this.Config<bool>("CXD56_HOSTIF_DEBUG_INFO")
                    .Prompt("Host interface Informational Output")
                    .Default(false)
                    .Help("Enable host interface informational output to SYSLOG.");
            }
        }
    }
}

internal sealed class Cxd56xxStorageOptionsMenu : Menu
{
    public Config<bool> Cxd56Sfc { get; private set; } = null!;
    public Config<int> Cxd56SfcPageShiftSize { get; private set; } = null!;
    public Config<bool> Cxd56SfcVerifyWrite { get; private set; } = null!;
    public Config<bool> Cxd56Sdio { get; private set; } = null!;
    public Config<bool> Cxd56SdioDma { get; private set; } = null!;
    public Config<bool> Cxd56SdioWidthD1Only { get; private set; } = null!;
    public Config<bool> Cxd56SdioDisableCdWp { get; private set; } = null!;
    public Config<bool> Cxd56Spisd { get; private set; } = null!;
    public Config<int> Cxd56SpisdSlotNo { get; private set; } = null!;
    public Config<int> Cxd56SpisdSpiCh { get; private set; } = null!;
    public Config<bool> Cxd56Emmc { get; private set; } = null!;
    public Config<bool> Cxd56EmmcVendorToshiba { get; private set; } = null!;

    internal Cxd56xxStorageOptionsMenu() : base("Storage Options")
    {
        Cxd56Sfc = this.Config<bool>("CXD56_SFC", isMenu: true)
            .Prompt("SPI Flash")
            .Default(static () => !Symbols.Cxd56Subcore.Value);
        if (Symbols.Cxd56Sfc.Value)
        {
            Symbols.Mtd.Value = true;
        }

        if (Cxd56Sfc.Value)
        {
            Cxd56SfcPageShiftSize = this.Config<int>("CXD56_SFC_PAGE_SHIFT_SIZE")
                .Prompt("SPI Flash page shift size")
                .Default(12)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("12"))
                .Help("Specify page shift size to determine block size of SPI flash access.\nRelationship between page shift size and block size is as follows.\npage shift size : block size\n        8 : 256\n        9 : 512\n        10 : 1024\n        11 : 2048\n        12 : 4096\nWhen file system is SMART file system, please set the value to SMART\nDevice sector size or less.\nFollowing equation is satisfied.\nMTD_SMART_SECTOR_SIZE >= (1 << CXD56_SFC_PAGE_SHIFT_SIZE)");

            Cxd56SfcVerifyWrite = this.Config<bool>("CXD56_SFC_VERIFY_WRITE")
                .Prompt("Enable write with verify")
                .Default(false)
                .Help("Enable SPI flash write function with verify.");
        }

        if (Symbols.SchedWorkqueue.Value)
        {
            Cxd56Sdio = this.Config<bool>("CXD56_SDIO", isMenu: true)
                .Prompt("SDIO SD Card")
                .Default(false);
            if (Symbols.Cxd56Sdio.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
                Symbols.Mmcsd.Value = true;
                Symbols.MmcsdSdio.Value = true;
            }
        }

        if (Cxd56Sdio.Value)
        {
            Cxd56SdioDma = this.Config<bool>("CXD56_SDIO_DMA")
                .Prompt("Support DMA data transfers")
                .Default(true)
                .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
            if (Symbols.Cxd56SdioDma.Value)
            {
                Symbols.SdioDma.Value = true;
            }

            Cxd56SdioWidthD1Only = this.Config<bool>("CXD56_SDIO_WIDTH_D1_ONLY")
                .Prompt("Use D1 only")
                .Default(false)
                .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");

            Cxd56SdioDisableCdWp = this.Config<bool>("CXD56_SDIO_DISABLE_CD_WP")
                .Prompt("Disable the CD and WP pin for SDIO")
                .Default(true)
                .Help("Disable the CD and WP pin for Embedded SDIO.If the CD pin is not disable,\nthe SDIO initialization will be failed.");
        }

        Cxd56Spisd = this.Config<bool>("CXD56_SPISD", isMenu: true)
            .Prompt("SPI SD Card")
            .Default(false);
        if (Symbols.Cxd56Spisd.Value)
        {
            Symbols.MmcsdSpi.Value = true;
        }

        if (Cxd56Spisd.Value)
        {
            Cxd56SpisdSlotNo = this.Config<int>("CXD56_SPISD_SLOT_NO")
                .Prompt("SPI SD Card Slot Number")
                .Default(0)
                .Help("Select spi sd card slot number.");

            Cxd56SpisdSpiCh = this.Config<int>("CXD56_SPISD_SPI_CH")
                .Prompt("SPI channel number")
                .Default(5)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("5"))
                .Help("Select spi channel number to use spi sd card.");
        }

        Cxd56Emmc = this.Config<bool>("CXD56_EMMC")
            .Prompt("eMMC")
            .Default(false)
            .Help("Emmc driver for cxd56xx chip");

        if (Cxd56Emmc.Value)
        {
            Cxd56EmmcVendorToshiba = this.Config<bool>("CXD56_EMMC_VENDOR_TOSHIBA")
                .Prompt("Toshiba eMMC device")
                .Default(false)
                .Help("Enable vendor-specific commands for Toshiba eMMC device.");
        }
    }
}

internal sealed class Cxd56xxGnssSettingsMenu : Menu
{
    public enum Gnss1ppsOutput { Gnss1ppsOut, HifIrqOut }
    public Config<int> Cxd56GnssNpollwaiters { get; private set; } = null!;
    public Config<int> Cxd56GnssNsignalreceivers { get; private set; } = null!;
    public Config<int> Cxd56GnssWorkerStacksize { get; private set; } = null!;
    public Config<int> Cxd56GnssWorkerThreadPriority { get; private set; } = null!;
    public Config<string> Cxd56GnssBackupFilename { get; private set; } = null!;
    public Config<string> Cxd56GnssCepFilename { get; private set; } = null!;
    public Config<bool> Cxd56GnssCepOnSpiflash { get; private set; } = null!;
    public Config<bool> Cxd56GnssFwRtk { get; private set; } = null!;
    public Choice<Gnss1ppsOutput> SelectedGnss1ppsOutput { get; private set; } = null!;
    public Config<bool> Cxd56GnssDebugFeature { get; private set; } = null!;
    public Config<bool> Cxd56GnssDebugError { get; private set; } = null!;
    public Config<bool> Cxd56GnssDebugWarn { get; private set; } = null!;
    public Config<bool> Cxd56GnssDebugInfo { get; private set; } = null!;

    internal Cxd56xxGnssSettingsMenu() : base("GNSS settings")
    {
        Cxd56GnssNpollwaiters = this.Config<int>("CXD56_GNSS_NPOLLWAITERS")
            .Prompt("GNSS max poll waiters")
            .Default(4);

        Cxd56GnssNsignalreceivers = this.Config<int>("CXD56_GNSS_NSIGNALRECEIVERS")
            .Prompt("GNSS max signal receivers")
            .Default(4);

        Cxd56GnssWorkerStacksize = this.Config<int>("CXD56_GNSS_WORKER_STACKSIZE")
            .Prompt("GNSS worker thread stack size")
            .Default(128);

        Cxd56GnssWorkerThreadPriority = this.Config<int>("CXD56_GNSS_WORKER_THREAD_PRIORITY")
            .Prompt("GNSS worker thread priority")
            .Default(255);

        Cxd56GnssBackupFilename = this.Config<string>("CXD56_GNSS_BACKUP_FILENAME")
            .Prompt("GNSS backup file name")
            .Default("/mnt/spif/gnss_backup.bin")
            .Help("Specify the path and file name of backup data.");

        Cxd56GnssCepFilename = this.Config<string>("CXD56_GNSS_CEP_FILENAME")
            .Prompt("GNSS CEP file name")
            .Default("/mnt/sd0/gnss_cep.bin")
            .Help("Specify the path and file name of cep data.");

        Cxd56GnssCepOnSpiflash = this.Config<bool>("CXD56_GNSS_CEP_ON_SPIFLASH")
            .Prompt("GNSS CEP file on SPI-Flash")
            .Default(false)
            .Help("Use a cep file on SPI-Flash.");

        Cxd56GnssFwRtk = this.Config<bool>("CXD56_GNSS_FW_RTK")
            .Prompt("Support carrier-phase data output for Real-Time Kinematic")
            .Default(false)
            .Help("This is experimental function.");

        SelectedGnss1ppsOutput = this.Choice<Gnss1ppsOutput>(choice =>
        {
            choice.Prompt("GNSS 1PPS output");
            choice.Default(Gnss1ppsOutput.HifIrqOut);

            if (Symbols.Cxd56Fcbga.Value)
            {
                choice.Option(Gnss1ppsOutput.Gnss1ppsOut, "CXD56_GNSS_1PPS_PIN_GNSS_1PPS_OUT", "Use PIN_GNSS_1PPS_OUT")
                    .Help("GNSS 1PPS output from PIN_GNSS_1PPS_OUT pin.");
            }

            choice.Option(Gnss1ppsOutput.HifIrqOut, "CXD56_GNSS_1PPS_PIN_HIF_IRQ_OUT", "Use PIN_HIF_IRQ_OUT")
                .Help("GNSS 1PPS output from PIN_HIF_IRQ_OUT pin.");
        });

        Cxd56GnssDebugFeature = this.Config<bool>("CXD56_GNSS_DEBUG_FEATURE")
            .Prompt("GNSS debug feature");

        if (Cxd56GnssDebugFeature.Value)
        {
            Cxd56GnssDebugError = this.Config<bool>("CXD56_GNSS_DEBUG_ERROR")
                .Prompt("GNSS debug error");

            Cxd56GnssDebugWarn = this.Config<bool>("CXD56_GNSS_DEBUG_WARN")
                .Prompt("GNSS debug warn");

            Cxd56GnssDebugInfo = this.Config<bool>("CXD56_GNSS_DEBUG_INFO")
                .Prompt("GNSS debug info");
        }
    }
}

internal sealed class Cxd56xxLpadc0Menu : Menu
{
    public Config<int> Cxd56Lpadc0Freq { get; private set; } = null!;
    public Config<int> Cxd56Lpadc0Offset { get; private set; } = null!;
    public Config<int> Cxd56Lpadc0Gain { get; private set; } = null!;
    public Config<int> Cxd56Lpadc0Fsize { get; private set; } = null!;

    internal Cxd56xxLpadc0Menu() : base("LPADC0")
    {
        Cxd56Lpadc0Freq = this.Config<int>("CXD56_LPADC0_FREQ")
            .Prompt("Coefficient of sampling frequency")
            .Default(12, when: static () => Symbols.Cxd56Scu32K.Value)
            .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value || Symbols.Cxd56ScuXosc.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc0.Value)
            .Range(static () => RuleValue.From("3"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc0.Value)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc0.Value)
            .Range(static () => RuleValue.From("12"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("6"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("6"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Help("This configuration set to sampling frequency calculated by the following formula.\n\nNote: Available range depends on the SCU clock mode.\n\n(Use channel 0 only) Sampling frequency = SCU32K / 2 ^ n [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  3 to 15\n        XOSC   :  2 to 15\n\n(Use channel 0/1) Sampling frequency = SCU32K / 2 ^ (n+1) [Hz]\n        SCU32K : 12 to 15\n        RCOSC  :  6 to 15\n        XOSC   :  6 to 15\n\n(Use all of channels) Sampling frequency = SCU32K / 2 ^ (n+2) [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  7 to 15\n        XOSC   :  7 to 15");

        Cxd56Lpadc0Offset = this.Config<int>("CXD56_LPADC0_OFFSET")
            .Prompt("Offset")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc0Gain = this.Config<int>("CXD56_LPADC0_GAIN")
            .Prompt("Gain")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc0Fsize = this.Config<int>("CXD56_LPADC0_FSIZE")
            .Prompt("SCU FIFO size")
            .Default(16)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
            .Help("SCU FIFO size");
    }
}

internal sealed class Cxd56xxLpadc1Menu : Menu
{
    public Config<int> Cxd56Lpadc1Freq { get; private set; } = null!;
    public Config<int> Cxd56Lpadc1Offset { get; private set; } = null!;
    public Config<int> Cxd56Lpadc1Gain { get; private set; } = null!;
    public Config<int> Cxd56Lpadc1Fsize { get; private set; } = null!;

    internal Cxd56xxLpadc1Menu() : base("LPADC1")
    {
        Cxd56Lpadc1Freq = this.Config<int>("CXD56_LPADC1_FREQ")
            .Prompt("Coefficient of sampling frequency")
            .Default(12, when: static () => Symbols.Cxd56Scu32K.Value)
            .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value || Symbols.Cxd56ScuXosc.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc1.Value)
            .Range(static () => RuleValue.From("3"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc1.Value)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc1.Value)
            .Range(static () => RuleValue.From("12"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("6"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("6"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc01.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Help("This configuration set to sampling frequency calculated by the following formula.\n\nNote: Available range depends on the SCU clock mode.\n\n(Use channel 1 only) Sampling frequency = SCU32K / 2 ^ n [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  3 to 15\n        XOSC   :  2 to 15\n\n(Use channel 0/1) Sampling frequency = SCU32K / 2 ^ (n+1) [Hz]\n        SCU32K : 12 to 15\n        RCOSC  :  6 to 15\n        XOSC   :  6 to 15\n\n(Use all of channels) Sampling frequency = SCU32K / 2 ^ (n+2) [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  7 to 15\n        XOSC   :  7 to 15");

        Cxd56Lpadc1Offset = this.Config<int>("CXD56_LPADC1_OFFSET")
            .Prompt("Offset")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc1Gain = this.Config<int>("CXD56_LPADC1_GAIN")
            .Prompt("Gain")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc1Fsize = this.Config<int>("CXD56_LPADC1_FSIZE")
            .Prompt("SCU FIFO size")
            .Default(16)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
            .Help("SCU FIFO size");
    }
}

internal sealed class Cxd56xxLpadc2Menu : Menu
{
    public Config<int> Cxd56Lpadc2Freq { get; private set; } = null!;
    public Config<int> Cxd56Lpadc2Offset { get; private set; } = null!;
    public Config<int> Cxd56Lpadc2Gain { get; private set; } = null!;
    public Config<int> Cxd56Lpadc2Fsize { get; private set; } = null!;

    internal Cxd56xxLpadc2Menu() : base("LPADC2")
    {
        Cxd56Lpadc2Freq = this.Config<int>("CXD56_LPADC2_FREQ")
            .Prompt("Coefficient of sampling frequency")
            .Default(12, when: static () => Symbols.Cxd56Scu32K.Value)
            .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value || Symbols.Cxd56ScuXosc.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc2.Value)
            .Range(static () => RuleValue.From("3"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc2.Value)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc2.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Help("This configuration set to sampling frequency calculated by the following formula.\n\nNote: Available range depends on the SCU clock mode.\n\n(Use channel 2 only) Sampling frequency = SCU32K / 2 ^ n [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  3 to 15\n        XOSC   :  2 to 15\n\n(Use all of channels) Sampling frequency = SCU32K / 2 ^ (n+2) [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  7 to 15\n        XOSC   :  7 to 15");

        Cxd56Lpadc2Offset = this.Config<int>("CXD56_LPADC2_OFFSET")
            .Prompt("Offset")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc2Gain = this.Config<int>("CXD56_LPADC2_GAIN")
            .Prompt("Gain")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc2Fsize = this.Config<int>("CXD56_LPADC2_FSIZE")
            .Prompt("SCU FIFO size")
            .Default(16)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
            .Help("SCU FIFO size");
    }
}

internal sealed class Cxd56xxLpadc3Menu : Menu
{
    public Config<int> Cxd56Lpadc3Freq { get; private set; } = null!;
    public Config<int> Cxd56Lpadc3Offset { get; private set; } = null!;
    public Config<int> Cxd56Lpadc3Gain { get; private set; } = null!;
    public Config<int> Cxd56Lpadc3Fsize { get; private set; } = null!;

    internal Cxd56xxLpadc3Menu() : base("LPADC3")
    {
        Cxd56Lpadc3Freq = this.Config<int>("CXD56_LPADC3_FREQ")
            .Prompt("Coefficient of sampling frequency")
            .Default(12, when: static () => Symbols.Cxd56Scu32K.Value)
            .Default(7, when: static () => Symbols.Cxd56ScuRcosc.Value || Symbols.Cxd56ScuXosc.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56Lpadc3.Value)
            .Range(static () => RuleValue.From("3"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56Lpadc3.Value)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56Lpadc3.Value)
            .Range(static () => RuleValue.From("11"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56Scu32K.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuRcosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Range(static () => RuleValue.From("7"), static () => RuleValue.From("15"), when: static () => Symbols.Cxd56ScuXosc.Value && Symbols.Cxd56LpadcAll.Value)
            .Help("This configuration set to sampling frequency calculated by the following formula.\n\nNote: Available range depends on the SCU clock mode.\n\n(Use channel 3 only) Sampling frequency = SCU32K / 2 ^ n [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  3 to 15\n        XOSC   :  2 to 15\n\n(Use all of channels) Sampling frequency = SCU32K / 2 ^ (n+2) [Hz]\n        SCU32K : 11 to 15\n        RCOSC  :  7 to 15\n        XOSC   :  7 to 15");

        Cxd56Lpadc3Offset = this.Config<int>("CXD56_LPADC3_OFFSET")
            .Prompt("Offset")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc3Gain = this.Config<int>("CXD56_LPADC3_GAIN")
            .Prompt("Gain")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"));

        Cxd56Lpadc3Fsize = this.Config<int>("CXD56_LPADC3_FSIZE")
            .Prompt("SCU FIFO size")
            .Default(16)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("40960"))
            .Help("SCU FIFO size");
    }
}
