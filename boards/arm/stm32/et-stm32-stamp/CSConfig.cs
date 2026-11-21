using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.EtStm32Stamp;

internal sealed class EtStm32StampMenu : Menu
{
    public enum SelectBoardType { Stamp }
    public Choice<SelectBoardType> SelectedSelectBoardType { get; private set; } = null!;

    internal EtStm32StampMenu()
    {
        if (Symbols.ArchBoardEtStm32Stamp.Value)
        {
            SelectedSelectBoardType = this.Choice<SelectBoardType>(choice =>
            {
                choice.Prompt("Select board type");
                choice.Default(SelectBoardType.Stamp, when: static () => Symbols.ArchChipStm32f103re.Value);
                choice.Help("Select the board hosting the architecture.  You must first select the\nexact MCU part number, then the boards supporting that part will\nbe available for selection.  Use ARCH_BOARD_CUSTOM to create a new\nboard configuration.");

                if (Symbols.ArchChipStm32f103re.Value)
                {
                    choice.Option(SelectBoardType.Stamp, "ET_STM32_STAMP", "ET-STM32 Stamp")
                        .Help("This version is the standard ET-STM32 Stamp board from Futurlec, with\nthe STM32F103RET6 microcontroller.");
                }
            });
        }
    }
}
