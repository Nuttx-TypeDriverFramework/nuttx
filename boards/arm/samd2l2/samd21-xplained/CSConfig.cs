using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd2l2.Samd21Xplained;

internal sealed class Samd21XplainedMenu : Menu
{
    public enum Usart4Connection { Ext1, Ext2, Ext3 }
    public Samd21XplainedProModulesMenu ProModules { get; private set; } = null!;
    public Choice<Usart4Connection> SelectedUsart4Connection { get; private set; } = null!;

    internal Samd21XplainedMenu()
    {
        if (Symbols.ArchBoardSamd21Xplained.Value)
        {
            ProModules = this.Add(new Samd21XplainedProModulesMenu());

            if (Symbols.Usart4SerialConsole.Value)
            {
                SelectedUsart4Connection = this.Choice<Usart4Connection>(choice =>
                {
                    choice.Prompt("USART 4 Connection");
                    choice.Default(Usart4Connection.Ext3);

                    if (!Symbols.Samd21XplainedOled1moduleExt1.Value && !Symbols.Samd21XplainedIomoduleExt1.Value)
                    {
                        choice.Option(Usart4Connection.Ext1, "SAMD21_XPLAINED_USART4_EXT1", "EXT1")
                            .Help("Select this option if the serial console is on SERCOM4 connected via\nEXT1.  The RX will be on PB9 and TX signal will be on PB8.");
                    }

                    if (!Symbols.Samd21XplainedOled1moduleExt2.Value && !Symbols.Samd21XplainedIomoduleExt2.Value)
                    {
                        choice.Option(Usart4Connection.Ext2, "SAMD21_XPLAINED_USART4_EXT2", "EXT2")
                            .Help("Select this option if the serial console is on SERCOM4 connected via\nEXT2.  The RX will be on PB13 and TX signal will be on PB12.");
                    }

                    choice.Option(Usart4Connection.Ext3, "SAMD21_XPLAINED_USART4_EXT3", "EXT3")
                        .Help("Select this option if the serial console is on SERCOM4 connect via\nEXT3.  The RX will be on PB11 and TX signal will be on PB10.");
                });
            }
        }
    }
}

internal sealed class Samd21XplainedProModulesMenu : Menu
{
    public enum IO1ModuleLocation { Ext1, Ext2 }
    public enum Oled1ModuleLocation { Ext1, Ext2 }
    public Config<bool> Samd21XplainedIomodule { get; private set; } = null!;
    public Choice<IO1ModuleLocation> SelectedIO1ModuleLocation { get; private set; } = null!;
    public Config<bool> Samd21XplainedOled1module { get; private set; } = null!;
    public Choice<Oled1ModuleLocation> SelectedOled1ModuleLocation { get; private set; } = null!;

    internal Samd21XplainedProModulesMenu() : base("SAMD21 Xplained Pro Modules")
    {
        Samd21XplainedIomodule = this.Config<bool>("SAMD21_XPLAINED_IOMODULE")
            .Prompt("I/O1 Module")
            .Default(false)
            .Help("The I/O 1 module is attached.  This module provides an MMC/SD card\nslot.");

        if (Samd21XplainedIomodule.Value)
        {
            SelectedIO1ModuleLocation = this.Choice<IO1ModuleLocation>(choice =>
            {
                choice.Prompt("I/O1 Module Location");
                choice.Default(IO1ModuleLocation.Ext1);

                choice.Option(IO1ModuleLocation.Ext1, "SAMD21_XPLAINED_IOMODULE_EXT1", "EXT1");

                choice.Option(IO1ModuleLocation.Ext2, "SAMD21_XPLAINED_IOMODULE_EXT2", "EXT2");
            });
        }

        Samd21XplainedOled1module = this.Config<bool>("SAMD21_XPLAINED_OLED1MODULE")
            .Prompt("OLED1 Module")
            .Default(false)
            .Help("The OLED 1 module is attached.  This module provides an OLED plus 3\nadditional switches and 3 additional LEDs.");

        if (Samd21XplainedOled1module.Value)
        {
            SelectedOled1ModuleLocation = this.Choice<Oled1ModuleLocation>(choice =>
            {
                choice.Prompt("OLED1 Module Location");
                choice.Default(Oled1ModuleLocation.Ext1);

                choice.Option(Oled1ModuleLocation.Ext1, "SAMD21_XPLAINED_OLED1MODULE_EXT1", "EXT1");

                choice.Option(Oled1ModuleLocation.Ext2, "SAMD21_XPLAINED_OLED1MODULE_EXT2", "EXT2");
            });
        }
    }
}
