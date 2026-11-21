using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Sam34.Sam4lXplained;

internal sealed class Sam4lXplainedMenu : Menu
{
    public Sam4lXplainedProModulesMenu ProModules { get; private set; } = null!;

    internal Sam4lXplainedMenu()
    {
        if (Symbols.ArchBoardSam4lXplained.Value)
        {
            ProModules = this.Add(new Sam4lXplainedProModulesMenu());
        }
    }
}

internal sealed class Sam4lXplainedProModulesMenu : Menu
{
    public enum IO1ModuleLocation { Ext1, Ext2 }
    public enum Oled1ModuleLocation { Ext1, Ext2 }
    public Config<bool> Sam4lXplainedSlcd1module { get; private set; } = null!;
    public Config<bool> Sam4lXplainedIomodule { get; private set; } = null!;
    public Choice<IO1ModuleLocation> SelectedIO1ModuleLocation { get; private set; } = null!;
    public Config<bool> Sam4lXplainedOled1module { get; private set; } = null!;
    public Choice<Oled1ModuleLocation> SelectedOled1ModuleLocation { get; private set; } = null!;

    internal Sam4lXplainedProModulesMenu() : base("SAM4L Xplained Pro Modules")
    {
        Sam4lXplainedSlcd1module = this.Config<bool>("SAM4L_XPLAINED_SLCD1MODULE")
            .Prompt("SLCD1 Module")
            .Default(false)
            .Help("The SLCD 1 module is attached.  This module provides a segment LCD\nthat connects directly to the \"EXT5 SEGMENT LCD\" connector.  When\nthe SLCD is connected, EXT2 is not available for other modules.");

        Sam4lXplainedIomodule = this.Config<bool>("SAM4L_XPLAINED_IOMODULE")
            .Prompt("I/O1 Module")
            .Default(false)
            .Help("The I/O 1 module is attached.  This module provides an MMC/SD card\nslot.");

        if (Sam4lXplainedIomodule.Value)
        {
            SelectedIO1ModuleLocation = this.Choice<IO1ModuleLocation>(choice =>
            {
                choice.Prompt("I/O1 Module Location");
                choice.Default(IO1ModuleLocation.Ext1);

                choice.Option(IO1ModuleLocation.Ext1, "SAM4L_XPLAINED_IOMODULE_EXT1", "EXT1");

                if (!Sam4lXplainedSlcd1module.Value)
                {
                    choice.Option(IO1ModuleLocation.Ext2, "SAM4L_XPLAINED_IOMODULE_EXT2", "EXT2");
                }
            });
        }

        Sam4lXplainedOled1module = this.Config<bool>("SAM4L_XPLAINED_OLED1MODULE")
            .Prompt("OLED1 Module")
            .Default(false)
            .Help("The OLED 1 module is attached.  This module provides an OLED plus 3\nadditional switches and 3 additional LEDs.");

        if (Sam4lXplainedOled1module.Value)
        {
            SelectedOled1ModuleLocation = this.Choice<Oled1ModuleLocation>(choice =>
            {
                choice.Prompt("OLED1 Module Location");
                choice.Default(Oled1ModuleLocation.Ext1);

                choice.Option(Oled1ModuleLocation.Ext1, "SAM4L_XPLAINED_OLED1MODULE_EXT1", "EXT1");

                if (!Sam4lXplainedSlcd1module.Value)
                {
                    choice.Option(Oled1ModuleLocation.Ext2, "SAM4L_XPLAINED_OLED1MODULE_EXT2", "EXT2");
                }
            });
        }
    }
}
