using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.FireStm32v2;

internal sealed class FireStm32v2Menu : Menu
{
    public enum SelectWildfireStm32Version { Stm32v2, Stm32v3 }
    public Choice<SelectWildfireStm32Version> SelectedSelectWildfireStm32Version { get; private set; } = null!;

    internal FireStm32v2Menu()
    {
        this.Comment("M3 Wildfire Configuration");

        if (Symbols.ArchBoardFireStm32.Value)
        {
            SelectedSelectWildfireStm32Version = this.Choice<SelectWildfireStm32Version>(choice =>
            {
                choice.Prompt("Select Wildfire STM32 version");
                choice.Default(SelectWildfireStm32Version.Stm32v2);
                choice.Help("This port has logic differences to support either the Version 2 or\nVersion 3 of the Wildfire board.");

                choice.Option(SelectWildfireStm32Version.Stm32v2, "ARCH_BOARD_FIRE_STM32V2", "Wildfire STM32v2")
                    .Help("Selects the M3 Wildfire version 2.");

                choice.Option(SelectWildfireStm32Version.Stm32v3, "ARCH_BOARD_FIRE_STM32V3", "Wildfire STM32v3")
                    .Help("Selects the M3 Wildfire version 3.");
            });
        }
    }
}
