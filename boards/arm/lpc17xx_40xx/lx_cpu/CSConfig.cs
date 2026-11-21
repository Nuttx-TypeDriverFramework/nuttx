using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Lpc17xx40xx.LxCpu;

internal sealed class LxCpuMenu : Menu
{
    public enum LxCpuOdeAndBootMemorySelection { FlashApp, FlashBoot, Sdram }
    public Choice<LxCpuOdeAndBootMemorySelection> SelectedLxCpuOdeAndBootMemorySelection { get; private set; } = null!;

    internal LxCpuMenu()
    {
        if (Symbols.ArchBoardLxCpu.Value)
        {
            if (Symbols.ArchBoardLxCpu.Value)
            {
                SelectedLxCpuOdeAndBootMemorySelection = this.Choice<LxCpuOdeAndBootMemorySelection>(choice =>
                {
                    choice.Prompt("LX_CPU ode and boot memory selection");
                    choice.Default(LxCpuOdeAndBootMemorySelection.FlashApp);
                    choice.Help("Select where NuttX code/text is stored and how it is started.\nSelect \"Code in internal FLASH - no loader used\" (LX_CPU_BOOT_FLASH_BOOT)\nif the code should be placed directly in start of the internal\nFLASH memory and start directly after MCU reset. If there is\nbool loader then NuttX can be placed into internal FLASH after\nthe loader - \"Code in internal FLASH - loader used\" (LX_CPU_BOOT_FLASH_APP)\nor it can be loaded into external SDRAM and start from there.");

                    choice.Option(LxCpuOdeAndBootMemorySelection.FlashApp, "LX_CPU_BOOT_FLASH_APP", "Code in internal FLASH - loader used");

                    choice.Option(LxCpuOdeAndBootMemorySelection.FlashBoot, "LX_CPU_BOOT_FLASH_BOOT", "Code in internal FLASH - no loader used");

                    choice.Option(LxCpuOdeAndBootMemorySelection.Sdram, "LX_CPU_BOOT_SDRAM", "Code in external SDRAM");
                });
            }
        }
    }
}
