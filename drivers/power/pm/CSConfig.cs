using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Power.Pm;

internal sealed class PmMenu : Menu
{
    public Config<bool> Pm { get; private set; } = null!;
    public Config<int> PmNdomains { get; private set; } = null!;
    public Config<bool> PmProcfs { get; private set; } = null!;
    public Config<bool> PmRuntime { get; private set; } = null!;
    public Config<bool> PmGovernorGreedy { get; private set; } = null!;
    public Config<bool> PmGovernorStability { get; private set; } = null!;
    public Config<bool> PmGovernorActivity { get; private set; } = null!;
    public PmGovernorOptionsMenu GovernorOptions { get; private set; } = null!;

    internal PmMenu()
    {
        Pm = this.Config<bool>("PM", isMenu: true)
            .Prompt("Power management (PM) system")
            .Default(false)
            .Help("Power management (PM) system. It consists of an OS interface\nto board logic which can be used to obtain a recommended\npower level according to a power management policy set by the\ncurrently chosen PM governor. It is also used by drivers which\ncan allow or not a power level to be changed or not.");

        if (Pm.Value)
        {
            PmNdomains = this.Config<int>("PM_NDOMAINS")
                .Prompt("Number of PM activity domains")
                .Default(1)
                .Help("Defines the number of \"domains\" that the PM system can control.\nFor example, you may want to separately manage the power from the\nNetwork domain, shutting down the network when it is not be used,\nfrom the UI domain, shutting down the UI when it is not in use.\nFor SMP case, should add CONFIG_SMP_NCPU manually, or will lead to\na static assert.");

            if (Symbols.FsProcfsRegister.Value)
            {
                PmProcfs = this.Config<bool>("PM_PROCFS")
                    .Prompt("PM proc fs support")
                    .Help("Enable procfs for pm.");
            }

            PmRuntime = this.Config<bool>("PM_RUNTIME")
                .Prompt("PM runtime support")
                .Default(false)
                .Help("Enable PM runtime that can suspend/resume device by driver\nwhen system is running. If the device is not used, you can use\nPM runtime interface to suspend the device. When the device is\nneeded again, the driver can call the framework to wake up\nthe device.");

            PmGovernorGreedy = this.Config<bool>("PM_GOVERNOR_GREEDY")
                .Prompt("Greedy governor")
                .Help("This governor simply suggests the lowest-possible power state,\nconsidering any states locked by calls to pm_stay() (accessible\nvia BOARDIOC_PM_STAY boardctl calls).");

            PmGovernorStability = this.Config<bool>("PM_GOVERNOR_STABILITY")
                .Prompt("Stability governor")
                .Help("This governor will hold power state to ensure the request is stable\nenough, other behavior is similar with greedy.\nonly when stay in WFI for enough time allow goto target state, or\nwill backward to the last state used.\nconsidering any states locked by calls to pm_stay() (accessible\nvia BOARDIOC_PM_STAY boardctl calls).");

            PmGovernorActivity = this.Config<bool>("PM_GOVERNOR_ACTIVITY")
                .Prompt("Activity based")
                .Help("The activity based governor receives activity reports from drivers\nin units which are accumulated during a certain time slice interval.\nThe governor will then switch between power states given a set of\nactivity thresholds for each state.");

            GovernorOptions = this.Add(new PmGovernorOptionsMenu());
        }
    }
}

internal sealed class PmGovernorOptionsMenu : Menu
{
    public Config<int> PmGovernorExplicitRelax { get; private set; } = null!;
    public Config<int> PmGovernorStabilityIdleThresh { get; private set; } = null!;
    public Config<int> PmGovernorStabilityStandbyThresh { get; private set; } = null!;
    public Config<int> PmGovernorStabilitySleepThresh { get; private set; } = null!;
    public Config<int> PmGovernorSlicems { get; private set; } = null!;
    public Config<int> PmGovernorMemory { get; private set; } = null!;
    public Config<int> PmGovernorCoefn { get; private set; } = null!;
    public Config<int> PmGovernorCoef1 { get; private set; } = null!;
    public Config<int> PmGovernorCoef2 { get; private set; } = null!;
    public Config<int> PmGovernorCoef3 { get; private set; } = null!;
    public Config<int> PmGovernorCoef4 { get; private set; } = null!;
    public Config<int> PmGovernorCoef5 { get; private set; } = null!;
    public Config<int> PmGovernorIdleenterThresh { get; private set; } = null!;
    public Config<int> PmGovernorIdleexitThresh { get; private set; } = null!;
    public Config<int> PmGovernorIdleenterCount { get; private set; } = null!;
    public Config<int> PmGovernorStandbyenterThresh { get; private set; } = null!;
    public Config<int> PmGovernorStandbyexitThresh { get; private set; } = null!;
    public Config<int> PmGovernorStandbyenterCount { get; private set; } = null!;
    public Config<int> PmGovernorSleepenterThresh { get; private set; } = null!;
    public Config<int> PmGovernorSleepexitThresh { get; private set; } = null!;
    public Config<int> PmGovernorSleepenterCount { get; private set; } = null!;

    internal PmGovernorOptionsMenu() : base("Governor options")
    {
        PmGovernorExplicitRelax = this.Config<int>("PM_GOVERNOR_EXPLICIT_RELAX")
            .Prompt("Stay initially at PM_NORMAL")
            .Default(0)
            .Help("If you boot into NSH, especially using the greedy PM governor, since\nNuttX will almost immediately go idle (when waiting for a prompt), the\nlowest possible run-level will be selected, which may not be desirable.\nThis is not a problem if you directly run you application at boot, which\ncan hold off power levels using pm_stay() (via boardctl).\n\nThis option will initialize all run levels as if\npm_stay/pm_staytimeout() were to be called once for each.\n\nif set to -1, that means pm_stay(), so that your application\nneeds to call pm_relax() (via boardctl()) for every run-level you\nwish to allow to enter.\n\nif set to timeout (unit: ms), that means pm_staytimeout(ms).\npm_relax() will be auto called after timeout.");

        if (Symbols.PmGovernorStability.Value)
        {
            PmGovernorStabilityIdleThresh = this.Config<int>("PM_GOVERNOR_STABILITY_IDLE_THRESH")
                .Prompt("Enter idle thresh >= (ticks)")
                .Default(0)
                .Help("Only if first time try goto idle, can remain wfi for (ticks)\nand second time still try goto this state, goto idle,\notherwise keep last state.\nonly if remained for >=(ticks), allow goto idle state.\nset to 0 disable stability check for idle state.");

            PmGovernorStabilityStandbyThresh = this.Config<int>("PM_GOVERNOR_STABILITY_STANDBY_THRESH")
                .Prompt("Enter standby thresh >= (ticks)")
                .Default(0)
                .Help("Only if first time try goto standby, can remain wfi for (ticks)\nand second time still try goto this state, goto standby,\notherwise keep last state.\nonly if remained for >=(ticks), allow goto standby state.\nset to 0 disable stability check for standby state.");

            PmGovernorStabilitySleepThresh = this.Config<int>("PM_GOVERNOR_STABILITY_SLEEP_THRESH")
                .Prompt("Enter sleep thresh >= (ticks)")
                .Default(0)
                .Help("Only if first time try goto sleep, can remain wfi for (ticks)\nand second time still try goto this state, goto sleep,\notherwise keep last state.\nonly if remained for >=(ticks), allow goto sleep state.\nset to 0 disable stability check for sleep state.");
        }

        if (Symbols.PmGovernorActivity.Value)
        {
            PmGovernorSlicems = this.Config<int>("PM_GOVERNOR_SLICEMS")
                .Prompt("PM time slice (msec)")
                .Default(100)
                .Help("The power management module collects activity counts in time slices.\nAt the end of the time slice, the count accumulated during that\ninterval is applied to an averaging algorithm to determine the\nactivity level.\n\nCONFIG_PM_GOVERNOR_SLICEMS provides the duration of that time slice in\nmilliseconds.  Default: 100 Milliseconds");

            PmGovernorMemory = this.Config<int>("PM_GOVERNOR_MEMORY")
                .Prompt("PM memory (msec)")
                .Default(2)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("6"))
                .Help("The averaging algorithm is simply: Y = (An*X + SUM(Ai*Yi))/SUM(Aj),\nwhere i = 1..n-1 and j= 1..n, n is the length of the \"memory\",\nAi is the weight applied to each value, and X is the current\nactivity.  These weights may be negative and a limited to the\nrange of int16_t.\n\n  CONFIG_PM_GOVERNOR_MEMORY provides the memory for the algorithm.\n    Default: 2\n  CONFIG_PM_GOVERNOR_COEFn provides weight for each sample.  Default: 1\n\nSetting CONFIG_PM_GOVERNOR_MEMORY=1 disables all smoothing.");

            PmGovernorCoefn = this.Config<int>("PM_GOVERNOR_COEFN")
                .Prompt("PM coefficient")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY.");

            PmGovernorCoef1 = this.Config<int>("PM_GOVERNOR_COEF1")
                .Prompt("PM coefficient 1")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY.");

            PmGovernorCoef2 = this.Config<int>("PM_GOVERNOR_COEF2")
                .Prompt("PM coefficient 2")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY\n\nIgnored if CONFIG_PM_GOVERNOR_MEMORY <= 2");

            PmGovernorCoef3 = this.Config<int>("PM_GOVERNOR_COEF3")
                .Prompt("PM coefficient 3")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY\n\nIgnored if CONFIG_PM_GOVERNOR_MEMORY <= 3");

            PmGovernorCoef4 = this.Config<int>("PM_GOVERNOR_COEF4")
                .Prompt("PM coefficient 4")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY\n\nIgnored if CONFIG_PM_GOVERNOR_MEMORY <= 4");

            PmGovernorCoef5 = this.Config<int>("PM_GOVERNOR_COEF5")
                .Prompt("PM coefficient 5")
                .Default(1)
                .Help("See help associated with CONFIG_PM_GOVERNOR_MEMORY\n\nIgnored if CONFIG_PM_GOVERNOR_MEMORY <= 5");

            PmGovernorIdleenterThresh = this.Config<int>("PM_GOVERNOR_IDLEENTER_THRESH")
                .Prompt("PM IDLE enter threshold")
                .Default(1)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: <=1: Essentially no activity");

            PmGovernorIdleexitThresh = this.Config<int>("PM_GOVERNOR_IDLEEXIT_THRESH")
                .Prompt("PM IDLE exit threshold")
                .Default(2)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: >=2: Active");

            PmGovernorIdleenterCount = this.Config<int>("PM_GOVERNOR_IDLEENTER_COUNT")
                .Prompt("PM IDLE enter count")
                .Default(30)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: Thirty IDLE slices to enter IDLE mode from normal");

            PmGovernorStandbyenterThresh = this.Config<int>("PM_GOVERNOR_STANDBYENTER_THRESH")
                .Prompt("PM STANDBY enter threshold")
                .Default(1)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: <=1: Essentially no activity");

            PmGovernorStandbyexitThresh = this.Config<int>("PM_GOVERNOR_STANDBYEXIT_THRESH")
                .Prompt("PM STANDBY exit threshold")
                .Default(2)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: >=2: Active");

            PmGovernorStandbyenterCount = this.Config<int>("PM_GOVERNOR_STANDBYENTER_COUNT")
                .Prompt("PM STANDBY enter count")
                .Default(50)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: Fifty IDLE slices to enter STANDBY mode from IDLE");

            PmGovernorSleepenterThresh = this.Config<int>("PM_GOVERNOR_SLEEPENTER_THRESH")
                .Prompt("PM SLEEP enter threshold")
                .Default(1)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: <=1: Essentially no activity");

            PmGovernorSleepexitThresh = this.Config<int>("PM_GOVERNOR_SLEEPEXIT_THRESH")
                .Prompt("PM SLEEP exit threshold")
                .Default(2)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: >=2: Active");

            PmGovernorSleepenterCount = this.Config<int>("PM_GOVERNOR_SLEEPENTER_COUNT")
                .Prompt("PM SLEEP enter count")
                .Default(70)
                .Help("State changes then occur when the weight activity account crosses\nthreshold values for certain periods of time (time slice count).\n\n  CONFIG_PM_xxxENTER_THRESH is the threshold value for entering state xxx.\n  CONFIG_PM_xxxENTER_COUNT is the count for entering state xxx.\n\nResuming to normal state, on the other hand, is usually immediate and\ncontrolled by wakeup conditions established by the platform.\n\nDefault: Fifty IDLE slices to enter SLEEP mode from STANDBY");
        }
    }
}
