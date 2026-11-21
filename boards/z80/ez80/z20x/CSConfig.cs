using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Z80.Ez80.Z20x;

internal sealed class Z20xMenu : Menu
{
    public enum Selection { Sdboot, W25boot, Program, Standalone, Copytoram }
    public Choice<Selection> SelectedSelection { get; private set; } = null!;
    public Config<int> Z20xW25Progsize { get; private set; } = null!;
    public Config<bool> Z20xW25Chardev { get; private set; } = null!;
    public Config<int> Z20xW25Minor { get; private set; } = null!;

    internal Z20xMenu()
    {
        if (Symbols.ArchBoardZ20x.Value)
        {
            SelectedSelection = this.Choice<Selection>(choice =>
            {
                choice.Prompt("Build selection");
                choice.Default(Selection.Program);

                if (Symbols.Ez80Spi.Value && Symbols.MmcsdSpi.Value)
                {
                    choice.Option(Selection.Sdboot, "Z20X_SDBOOT", "SD boot loader")
                        .Help("Select this option only with the boards/z20x/sdboot\nconfiguration.  This will enable the components needed only by the\nboot loader.");
                    if (choice.Is(Selection.Sdboot))
                    {
                        Symbols.LibcHex2bin.Value = true;
                        Symbols.Ez80Bootloader.Value = true;
                    }
                }

                if (Symbols.Z20xW25Chardev.Value)
                {
                    if (Symbols.Ez80Spi.Value && Symbols.MtdW25.Value)
                    {
                        choice.Option(Selection.W25boot, "Z20X_W25BOOT", "W25 boot loader")
                            .Help("Select this option only with the boards/z20x/w25boot\nconfiguration.  This will enable the components needed only by the\nboot loader.");
                        if (choice.Is(Selection.W25boot))
                        {
                            Symbols.LibcHex2bin.Value = true;
                            Symbols.Ez80Bootloader.Value = true;
                        }
                    }
                }

                choice.Option(Selection.Program, "Z20X_PROGRAM", "Loadable program")
                    .Help("Normal program that resides on SD card or in W25 FLASH and is\nloaded into RAM by a bootloader.");
                if (choice.Is(Selection.Program))
                {
                    Symbols.Ez80Program.Value = true;
                }

                if (Symbols.BootRunfromflash.Value)
                {
                    choice.Option(Selection.Standalone, "Z20X_STANDALONE", "Standalone FLASH progroam")
                        .Help("Select this option only to build a small program that executes\nfrom z20x FLASH memory.");
                }

                if (Symbols.BootRunfromextsram.Value)
                {
                    choice.Option(Selection.Copytoram, "Z20X_COPYTORAM", "Copy to RAM")
                        .Help("This option is available only when running from external SRAM\n(CONFIG_BOOT_RUNFROMEXTSRAM).  In that case there are two possible\noptions:  (1) The configuration runs entirely out of SRAM and must\nbe copied into SRAM by a boot loader.  Or (2) The configuration\nboots out of FLASH, copies itself to SRAM, and runs from SRAM.  This\nconfiguration setting selects that latter option.");
                }
            });

            if (SelectedSelection.Is(Selection.W25boot))
            {
                Z20xW25Progsize = this.Config<int>("Z20X_W25_PROGSIZE")
                    .Prompt("W25 partition size")
                    .Default(262144)
                    .Range(static () => RuleValue.From("131072"), static () => RuleValue.From("524288"))
                    .Help("This is the size of the partition at the beginning to the W25\nserial FLASH that will be used to hold the boot program.  Since\nthis program must run from SRAM, there would be no purpose int\nmaking this size any larger than the size of the internal SRAM.");
            }

            if (Symbols.Ez80Spi.Value && Symbols.MtdW25.Value)
            {
                Z20xW25Chardev = this.Config<bool>("Z20X_W25_CHARDEV")
                    .Prompt("Character device")
                    .Default(true);
                if (Symbols.Z20xW25Chardev.Value)
                {
                    Symbols.Bch.Value = true;
                }
            }

            if (Z20xW25Chardev.Value)
            {
                Z20xW25Minor = this.Config<int>("Z20X_W25_MINOR")
                    .Prompt("W25 device minor number")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"));
            }
        }
    }
}
