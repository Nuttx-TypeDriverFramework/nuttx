using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.X8664.Src.Intel64;

internal sealed class Intel64Menu : Menu
{
    public enum SystemTimerSource { TscDeadline, Tsc, HpetAlarm }
    public Config<bool> ArchIntel64HaveTsc { get; private set; } = null!;
    public Config<bool> ArchIntel64HasTscAdjust { get; private set; } = null!;
    public Config<int> ArchIntel64CacheLinesize { get; private set; } = null!;
    public Config<int> ArchIntel64DcacheSize { get; private set; } = null!;
    public Config<int> ArchIntel64IcacheSize { get; private set; } = null!;
    public Config<bool> ArchIntel64HaveClwb { get; private set; } = null!;
    public Choice<SystemTimerSource> SelectedSystemTimerSource { get; private set; } = null!;
    public Config<int> ArchIntel64CoreFreqKhz { get; private set; } = null!;
    public Config<bool> ArchIntel64TscFreqVmware { get; private set; } = null!;
    public Config<int> ArchIntel64ApicFreqKhz { get; private set; } = null!;
    public Config<bool> Intel64Hpet { get; private set; } = null!;
    public Config<Hex> Intel64HpetBase { get; private set; } = null!;
    public Config<bool> Intel64Hpet32bit { get; private set; } = null!;
    public Config<bool> Intel64HpetFsb { get; private set; } = null!;
    public Config<int> ArchIntel64HpetAlarmChan { get; private set; } = null!;
    public Config<int> Intel64HpetChannels { get; private set; } = null!;
    public Config<int> Intel64HpetMinDelay { get; private set; } = null!;
    public Config<bool> Intel64Oneshot { get; private set; } = null!;
    public Config<int> Intel64OneshotMaxtimers { get; private set; } = null!;
    public Config<bool> ArchIntel64HavePcid { get; private set; } = null!;
    public Config<bool> ArchIntel64HaveRdrand { get; private set; } = null!;
    public Config<bool> ArchIntel64DisableIntInit { get; private set; } = null!;
    public Config<bool> ArchIntel64DisableCet { get; private set; } = null!;
    public Config<bool> ArchIntel64DisableVectorize { get; private set; } = null!;

    internal Intel64Menu()
    {
        if (Symbols.ArchIntel64.Value)
        {
            this.Comment("intel64 Configuration Options");

            ArchIntel64HaveTsc = this.Config<bool>("ARCH_INTEL64_HAVE_TSC");

            if (ArchIntel64HaveTsc.Value && Symbols.SchedTickless.Value)
            {
                ArchIntel64HasTscAdjust = this.Config<bool>("ARCH_INTEL64_HAS_TSC_ADJUST")
                    .Prompt("MSR_IA32_TSC_ADJUST support")
                    .Default(true)
                    .Help("MSR_IA32_TSC_ADJUST is used to adjust the offset of the Time Stamp Counter (TSC).");
            }

            if (Symbols.ArchDcache.Value || Symbols.ArchIcache.Value)
            {
                ArchIntel64CacheLinesize = this.Config<int>("ARCH_INTEL64_CACHE_LINESIZE")
                    .Prompt("Cache line size (hardcoded)")
                    .Default(64)
                    .Help("Cache line size. If set to 0, we read the value from CPUID,\n(Probably) all new Intel CPUs have this value equal to 64.");
            }

            if (Symbols.ArchDcache.Value)
            {
                ArchIntel64DcacheSize = this.Config<int>("ARCH_INTEL64_DCACHE_SIZE")
                    .Prompt("Data cache line size (L1d)")
                    .Default(0)
                    .Help("Data cache line size (L1d). If set to 0, we read the value from CPUID.");
            }

            if (Symbols.ArchIcache.Value)
            {
                ArchIntel64IcacheSize = this.Config<int>("ARCH_INTEL64_ICACHE_SIZE")
                    .Prompt("Instruction cache line size (L1i)")
                    .Default(0)
                    .Help("Instruction cache line size (L1i). If set to 0, we read the value from CPUID.");
            }

            ArchIntel64HaveClwb = this.Config<bool>("ARCH_INTEL64_HAVE_CLWB")
                .Prompt("CLWB support")
                .Default(false)
                .Help("Select to enable the use of CLWB to write back cache line");

            SelectedSystemTimerSource = this.Choice<SystemTimerSource>(choice =>
            {
                choice.Prompt("System Timer Source");
                choice.Default(SystemTimerSource.TscDeadline);
                choice.Help("Choose which hardware resource will drive NuttX\nsystem time");

                choice.Option(SystemTimerSource.TscDeadline, "ARCH_INTEL64_TSC_DEADLINE", "TSC DEADLINE timer support")
                    .Help("Select to enable the use of TSC DEADLINE timer of x86_64");
                if (choice.Is(SystemTimerSource.TscDeadline))
                {
                    Symbols.ArchIntel64HaveTsc.Value = true;
                    Symbols.Oneshot.Value = true;
                    Symbols.OneshotCount.Value = true;
                    Symbols.OneshotFastDivision.Value = true;
                    Symbols.AlarmArch.Value = true;
                }

                choice.Option(SystemTimerSource.Tsc, "ARCH_INTEL64_TSC", "TSC APIC timer support")
                    .Help("Select to enable the use of TSC APIC timer of x86_64");
                if (choice.Is(SystemTimerSource.Tsc))
                {
                    Symbols.ArchIntel64HaveTsc.Value = true;
                }

                choice.Option(SystemTimerSource.HpetAlarm, "ARCH_INTEL64_HPET_ALARM", "HPET timer alarm support")
                    .Help("With this option you can enable ALARM_ARCH features that works on top of\nthe HPET timer instance. This is an alternative method to TSC timer to\nprovide the system clock.");
                if (choice.Is(SystemTimerSource.HpetAlarm))
                {
                    Symbols.AlarmArch.Value = true;
                }
            });

            if (SelectedSystemTimerSource.Is(SystemTimerSource.TscDeadline))
            {
                ArchIntel64CoreFreqKhz = this.Config<int>("ARCH_INTEL64_CORE_FREQ_KHZ")
                    .Prompt("CPU Core frequency in kHz")
                    .Default(2000000)
                    .Help("The CPU Core frequency (without Turbo boost). This is used\nto set the TSC deadline timer frequency. If set to 0 we try to get\nfrequency from CPUID.");

                if (Symbols.ArchIntel64CoreFreqKhz.Raw == RuleValue.From("0"))
                {
                    ArchIntel64TscFreqVmware = this.Config<bool>("ARCH_INTEL64_TSC_FREQ_VMWARE")
                        .Prompt("Use CPUID 0x40000010 to get CPU Core frequency")
                        .Default(false)
                        .Help("Use CPUID 0x40000010 defined by VMware to get CPU Core frequency\nin virtualized environments.");
                }
            }

            if (SelectedSystemTimerSource.Is(SystemTimerSource.Tsc))
            {
                ArchIntel64ApicFreqKhz = this.Config<int>("ARCH_INTEL64_APIC_FREQ_KHZ")
                    .Prompt("APIC timer frequency in kHz")
                    .Default(2000000)
                    .Help("The APIC timer frequency. This is used to set the APIC timer\nfrequency in case of no TSC DEADLINE timer is available.");
            }

            Intel64Hpet = this.Config<bool>("INTEL64_HPET")
                .Prompt("HPET timer support")
                .Default(false)
                .Help("Select to enable the HPET timer support");

            if (Intel64Hpet.Value)
            {
                Intel64HpetBase = this.Config<Hex>("INTEL64_HPET_BASE")
                    .Prompt("HPET timer base address")
                    .Default(static () => RuleValue.From("0xfed00000"))
                    .Help("Configure base address for HPET. In the future, we can get this address from\nthe ACPI table if ACPI support is enabled.");

                Intel64Hpet32bit = this.Config<bool>("INTEL64_HPET_32BIT")
                    .Prompt("HPET is 32bit")
                    .Default(false)
                    .Help("Configure HPET in 32-bit mode.");

                Intel64HpetFsb = this.Config<bool>("INTEL64_HPET_FSB")
                    .Prompt("HPET use FSB for interrupt")
                    .Default(false)
                    .Help("Use FSB for interrupt (works like MSI interrupts).");

                if (SelectedSystemTimerSource.Is(SystemTimerSource.HpetAlarm))
                {
                    ArchIntel64HpetAlarmChan = this.Config<int>("ARCH_INTEL64_HPET_ALARM_CHAN")
                        .Prompt("HPET timer alarm channel")
                        .Default(0);
                }

                Intel64HpetChannels = this.Config<int>("INTEL64_HPET_CHANNELS")
                    .Prompt("HPET timer supported channels")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                    .Help("Configure the number of supported HPET channels (called HPET timers\nin HPET spec). We use HPET legacy replacement for interrupts which\nmeans that Timer 0 and Timer 1 interrupts are hardcoded, but Timer 2\nneeds additional attention to configure interrupt routing.\nTimer 2 will most likely not work with QEMU.");

                Intel64HpetMinDelay = this.Config<int>("INTEL64_HPET_MIN_DELAY")
                    .Prompt("HPET minimum supported delay in micro-seconds")
                    .Default(1000)
                    .Help("HPET use free running up-counter and a comparators which generate events\nonly on a equal event. This can results in event miss if we set too small\ndelay. In that case we must set a minimum value for delay that always work.\nFor the QEMU target this value should be as high as 1000, but for real\nhardware it may go much lower (for i7-1255U CPU it works with values <10).");
            }

            Intel64Oneshot = this.Config<bool>("INTEL64_ONESHOT")
                .Prompt("Oneshot HPET timer support")
                .Default(false)
                .Help("Select to enable the oneshot timer support");
            if (Symbols.Intel64Oneshot.Value)
            {
                Symbols.Intel64Hpet.Value = true;
            }

            if (Intel64Oneshot.Value)
            {
                Intel64OneshotMaxtimers = this.Config<int>("INTEL64_ONESHOT_MAXTIMERS")
                    .Prompt("Maximum number of oneshot timers")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                    .Help("Determines the maximum number of oneshot timers that can be\nsupported.");
            }

            ArchIntel64HavePcid = this.Config<bool>("ARCH_INTEL64_HAVE_PCID")
                .Prompt("PCID support")
                .Default(true)
                .Help("Select to enable the use of PCID to reduce TLB flush");

            ArchIntel64HaveRdrand = this.Config<bool>("ARCH_INTEL64_HAVE_RDRAND")
                .Prompt("RDRAND support")
                .Default(true)
                .Help("Select to enable the use of RDRAND for /dev/random");

            ArchIntel64DisableIntInit = this.Config<bool>("ARCH_INTEL64_DISABLE_INT_INIT")
                .Prompt("Disable Initialization of 8259/APIC/IO-APIC")
                .Default(false)
                .Help("Select to disable all initialization related to interrupt\ncontrollers. This is necessary if those are already\ninitialized, i.e. Jailhouse system.");

            ArchIntel64DisableCet = this.Config<bool>("ARCH_INTEL64_DISABLE_CET")
                .Prompt("Disable CET completely")
                .Help("Intel CET (Control-flow Enforcement Technology) is a hardware\nenhancement aimed at mitigating the Retpoline vulnerability.\nIt inserts the endbr64 instruction at the beginning of functions,\nwhich may impact CPU branch prediction performance.");

            ArchIntel64DisableVectorize = this.Config<bool>("ARCH_INTEL64_DISABLE_VECTORIZE")
                .Prompt("Disable vectorize completely")
                .Help("Disable the compiler from vectorizing code optimization during compilation");
        }
    }
}
