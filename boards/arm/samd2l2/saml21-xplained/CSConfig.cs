using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.Saml21Xplained;

internal sealed class Saml21XplainedMenu : Menu
{
    public Saml21XplainedCpuClockConfigurationMenu CpuClockConfiguration { get; private set; } = null!;
    public Saml21XplainedProModulesMenu ProModules { get; private set; } = null!;

    internal Saml21XplainedMenu()
    {
        if (Symbols.ArchBoardSaml21Xplained.Value)
        {
            CpuClockConfiguration = this.Add(new Saml21XplainedCpuClockConfigurationMenu());

            ProModules = this.Add(new Saml21XplainedProModulesMenu());
        }
    }
}

internal sealed class Saml21XplainedCpuClockConfigurationMenu : Menu
{
    public enum Osc16mFrequency { Value4mhz, Value8mhz, Value12mhz, Value16mhz }
    public enum DfllClockSource { Osc16msrc, Xosc32ksrc }
    public enum DfllOperatingMode { Openloop, Closedloop, Recovery }
    public Choice<Osc16mFrequency> SelectedOsc16mFrequency { get; private set; } = null!;
    public Config<bool> Saml21XplainedXosc32k { get; private set; } = null!;
    public Config<bool> Saml21XplainedDfll { get; private set; } = null!;
    public Choice<DfllClockSource> SelectedDfllClockSource { get; private set; } = null!;
    public Choice<DfllOperatingMode> SelectedDfllOperatingMode { get; private set; } = null!;

    internal Saml21XplainedCpuClockConfigurationMenu() : base("CPU Clock Configuration")
    {
        SelectedOsc16mFrequency = this.Choice<Osc16mFrequency>(choice =>
        {
            choice.Prompt("OSC16M Frequency");
            choice.Default(Osc16mFrequency.Value4mhz);

            choice.Option(Osc16mFrequency.Value4mhz, "SAML21_XPLAINED_OSC16M_4MHZ", "4 MHz");

            choice.Option(Osc16mFrequency.Value8mhz, "SAML21_XPLAINED_OSC16M_8MHZ", "8 MHz");

            choice.Option(Osc16mFrequency.Value12mhz, "SAML21_XPLAINED_OSC16M_12MHZ", "12 MHz");

            choice.Option(Osc16mFrequency.Value16mhz, "SAML21_XPLAINED_OSC16M_16MHZ", "16 MHz");
        });

        Saml21XplainedXosc32k = this.Config<bool>("SAML21_XPLAINED_XOSC32K")
            .Prompt("Enable XOSC32K")
            .Default(false);

        Saml21XplainedDfll = this.Config<bool>("SAML21_XPLAINED_DFLL")
            .Prompt("Use DFLL")
            .Default(false);

        if (Saml21XplainedDfll.Value)
        {
            SelectedDfllClockSource = this.Choice<DfllClockSource>(choice =>
            {
                choice.Prompt("DFLL Clock Source");
                choice.Default(DfllClockSource.Osc16msrc);

                choice.Option(DfllClockSource.Osc16msrc, "SAML21_XPLAINED_DFLL_OSC16MSRC", "OSC16M");

                choice.Option(DfllClockSource.Xosc32ksrc, "SAML21_XPLAINED_DFLL_XOSC32KSRC", "XOSCK32K");
                if (choice.Is(DfllClockSource.Xosc32ksrc))
                {
                    Symbols.Saml21XplainedXosc32k.Value = true;
                }
            });
        }

        if (Saml21XplainedDfll.Value)
        {
            SelectedDfllOperatingMode = this.Choice<DfllOperatingMode>(choice =>
            {
                choice.Prompt("DFLL Operating Mode");
                choice.Default(DfllOperatingMode.Openloop);

                choice.Option(DfllOperatingMode.Openloop, "SAML21_XPLAINED_DFLL_OPENLOOP", "DFLL Open Loop Mode");

                choice.Option(DfllOperatingMode.Closedloop, "SAML21_XPLAINED_DFLL_CLOSEDLOOP", "DFLL Closed Loop Mode");

                if (Symbols.Experimental.Value)
                {
                    choice.Option(DfllOperatingMode.Recovery, "SAML21_XPLAINED_DFLL_RECOVERY", "DFLL USB Recovery Mode");
                }
            });
        }
    }
}

internal sealed class Saml21XplainedProModulesMenu : Menu
{
    public enum IO1ModuleLocation { Ext1, Ext2 }
    public enum Oled1ModuleLocation { Ext1, Ext2 }
    public Config<bool> Saml21XplainedIomodule { get; private set; } = null!;
    public Choice<IO1ModuleLocation> SelectedIO1ModuleLocation { get; private set; } = null!;
    public Config<bool> Saml21XplainedOled1module { get; private set; } = null!;
    public Choice<Oled1ModuleLocation> SelectedOled1ModuleLocation { get; private set; } = null!;

    internal Saml21XplainedProModulesMenu() : base("SAML21 Xplained Pro Modules")
    {
        Saml21XplainedIomodule = this.Config<bool>("SAML21_XPLAINED_IOMODULE")
            .Prompt("I/O1 Module")
            .Default(false)
            .Help("The I/O 1 module is attached.  This module provides an MMC/SD card\nslot.");

        if (Saml21XplainedIomodule.Value)
        {
            SelectedIO1ModuleLocation = this.Choice<IO1ModuleLocation>(choice =>
            {
                choice.Prompt("I/O1 Module Location");
                choice.Default(IO1ModuleLocation.Ext1);

                choice.Option(IO1ModuleLocation.Ext1, "SAML21_XPLAINED_IOMODULE_EXT1", "EXT1");

                choice.Option(IO1ModuleLocation.Ext2, "SAML21_XPLAINED_IOMODULE_EXT2", "EXT2");
            });
        }

        Saml21XplainedOled1module = this.Config<bool>("SAML21_XPLAINED_OLED1MODULE")
            .Prompt("OLED1 Module")
            .Default(false)
            .Help("The OLED 1 module is attached.  This module provides an OLED plus 3\nadditional switches and 3 additional LEDs.");

        if (Saml21XplainedOled1module.Value)
        {
            SelectedOled1ModuleLocation = this.Choice<Oled1ModuleLocation>(choice =>
            {
                choice.Prompt("OLED1 Module Location");
                choice.Default(Oled1ModuleLocation.Ext1);

                choice.Option(Oled1ModuleLocation.Ext1, "SAML21_XPLAINED_OLED1MODULE_EXT1", "EXT1");

                choice.Option(Oled1ModuleLocation.Ext2, "SAML21_XPLAINED_OLED1MODULE_EXT2", "EXT2");
            });
        }
    }
}
