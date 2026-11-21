using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Samd5e5.Same54XplainedPro;

internal sealed class Same54XplainedProMenu : Menu
{
    public enum ExecutionMemory { Runfromflash, Runfromsram }
    public Choice<ExecutionMemory> SelectedExecutionMemory { get; private set; } = null!;
    public Config<bool> Same54XplainedPro32khzxtal { get; private set; } = null!;

    internal Same54XplainedProMenu()
    {
        if (Symbols.ArchBoardSame54XplainedPro.Value)
        {
            SelectedExecutionMemory = this.Choice<ExecutionMemory>(choice =>
            {
                choice.Prompt("Execution memory");
                choice.Default(ExecutionMemory.Runfromflash);

                if (Symbols.BootRunfromflash.Value)
                {
                    choice.Option(ExecutionMemory.Runfromflash, "SAME54_XPLAINED_PRO_RUNFROMFLASH", "Run from FLASH")
                        .Help("This is the normal configuration for building SAM E54 Xplained\nPro code.");
                }

                if (Symbols.BootRunfromisram.Value)
                {
                    choice.Option(ExecutionMemory.Runfromsram, "SAME54_XPLAINED_PRO_RUNFROMSRAM", "Run from SRAM")
                        .Help("During early bring-up, it is safer to execute entirely from\nSRAM until you are confident in the initialization logic.\nThen you can safely switch to FLASH.\n\nREVISIT:  This auto-selects CONFIG_BOOT_RUNFROMISRAM but I have\nfound, with some difficulty, that that choice still defaults to\nCONFIG_BOOT_RUNFROMFLASH, causing link-time failures when running\nfrom SRAM.");
                }
            });

            Same54XplainedPro32khzxtal = this.Config<bool>("SAME54_XPLAINED_PRO_32KHZXTAL")
                .Prompt("32.768 KHz XTAL")
                .Default(false)
                .Help("According to the schematic, a 32.768 KHz crystal is installed  on\nboard.  However, I have been unable to use this crystal and thought\nperhaps it is missing or defective on my board (there is a metal\npackage that could be a crystal on board, but I am not certain).\nAnother, more likely option is that there is a coding error on my\npart that prevents the 32.768 KHz crystal from usable(?)\n\nThe configuration defaults to using the always-on OSCULP32 as the\nslow clock source.  This option will select instead XOSC32 as the\nslow clock source.");
        }
    }
}
