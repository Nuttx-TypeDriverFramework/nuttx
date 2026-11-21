using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Thermal;

internal sealed class ThermalMenu : Menu
{
    public Config<bool> Thermal { get; private set; } = null!;
    public Config<string> ThermalDefaultGovernor { get; private set; } = null!;
    public Config<bool> ThermalGovernorStepWise { get; private set; } = null!;
    public Config<bool> ThermalCdevCpufreq { get; private set; } = null!;
    public Config<bool> ThermalProcfs { get; private set; } = null!;
    public Config<bool> ThermalDummy { get; private set; } = null!;
    public Config<int> ThermalDummyPollingDelay { get; private set; } = null!;
    public Config<bool> ThermalDummyCpufreq { get; private set; } = null!;

    internal ThermalMenu()
    {
        if (Symbols.SchedLpwork.Value)
        {
            Thermal = this.Config<bool>("THERMAL", isMenu: true)
                .Prompt("Thermal framework")
                .Default(false)
                .Help("Enable thermal framework.");
        }

        if (Thermal.Value)
        {
            ThermalDefaultGovernor = this.Config<string>("THERMAL_DEFAULT_GOVERNOR")
                .Prompt("Thermal default governor name")
                .Default("step_wise")
                .Help("Default governor name.");

            ThermalGovernorStepWise = this.Config<bool>("THERMAL_GOVERNOR_STEP_WISE")
                .Prompt("Enable step wise governor")
                .Default(true)
                .Help("Enable step wise governor.");

            if (Symbols.Cpufreq.Raw)
            {
                ThermalCdevCpufreq = this.Config<bool>("THERMAL_CDEV_CPUFREQ")
                    .Prompt("Thermal cpufreq cooling device")
                    .Default(false)
                    .Help("Enable thermal cpufreq cooling device.");
            }

            if (Symbols.FsProcfs.Value)
            {
                ThermalProcfs = this.Config<bool>("THERMAL_PROCFS")
                    .Prompt("Thermal PROCFS support")
                    .Default(false)
                    .Help("Enable thermal procfs.");
            }

            ThermalDummy = this.Config<bool>("THERMAL_DUMMY")
                .Prompt("Thermal dummy driver")
                .Default(false)
                .Help("Enable thermal dummy driver.");

            if (ThermalDummy.Value)
            {
                ThermalDummyPollingDelay = this.Config<int>("THERMAL_DUMMY_POLLING_DELAY")
                    .Prompt("Polling delay")
                    .Default(200)
                    .Help("Polling delay(tick).");

                if (Symbols.Cpufreq.Raw)
                {
                    ThermalDummyCpufreq = this.Config<bool>("THERMAL_DUMMY_CPUFREQ")
                        .Prompt("Dummy cpufreq driver")
                        .Default(false)
                        .Help("Enable cpufreq dummy driver.");
                }
            }
        }
    }
}
