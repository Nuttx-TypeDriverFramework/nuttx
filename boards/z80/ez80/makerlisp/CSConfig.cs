using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Makerlisp;

internal sealed class MakerlispMenu : Menu
{
    public Config<bool> MakerlispVga { get; private set; } = null!;
    public Config<bool> MakerlispCopytoram { get; private set; } = null!;
    public Config<bool> MakerlispSdboot { get; private set; } = null!;

    internal MakerlispMenu()
    {
        if (Symbols.ArchBoardMakerlisp.Value)
        {
            MakerlispVga = this.Config<bool>("MAKERLISP_VGA")
                .Prompt("VGA Controller attached?")
                .Default(false)
                .Help("Select this option if you have an I/O Controller and a VGA vide card\nconnected.");

            if (Symbols.BootRunfromextsram.Value)
            {
                MakerlispCopytoram = this.Config<bool>("MAKERLISP_COPYTORAM")
                    .Prompt("Copy to RAM")
                    .Default(false)
                    .Help("This option is available only when running from external SRAM\n(CONFIG_BOOT_RUNFROMEXTSRAM).  In that case there are two possible\noptions:  (1) The configuration runs entirely out of SRAM and must\nbe copied into SRAM by a boot loader.  Or (2) The configuration\nboots out of FLASH, copies itself to SRAM, and runs from SRAM.  This\nconfiguration setting selects that latter option.");
            }

            MakerlispSdboot = this.Config<bool>("MAKERLISP_SDBOOT")
                .Prompt("Build SD boot loader")
                .Default(false)
                .Help("Select this option only with the boards/makerlisp/sdboot\nconfiguration.  This will enable the components needed only by the\nboot loader.");
            if (Symbols.MakerlispSdboot.Value)
            {
                Symbols.Ez80Bootloader.Value = true;
            }
        }
    }
}
