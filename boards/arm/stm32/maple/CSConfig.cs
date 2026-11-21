using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Maple;

internal sealed class MapleMenu : Menu
{
    public enum SelectBoardType { Standard, Mini }
    public Choice<SelectBoardType> SelectedSelectBoardType { get; private set; } = null!;

    internal MapleMenu()
    {
        if (Symbols.ArchBoardMaple.Value)
        {
            SelectedSelectBoardType = this.Choice<SelectBoardType>(choice =>
            {
                choice.Prompt("Select board type");
                choice.Default(SelectBoardType.Standard, when: static () => Symbols.ArchChipStm32f103rb.Value);
                choice.Default(SelectBoardType.Mini, when: static () => Symbols.ArchChipStm32f103cb.Value);
                choice.Help("Select the board hosting the architecture.  You must first select the\nexact MCU part number, then the boards supporting that part will\nbe available for selection.  Use ARCH_BOARD_CUSTOM to create a new\nboard configuration.");

                if (Symbols.ArchChipStm32f103rb.Value)
                {
                    choice.Option(SelectBoardType.Standard, "MAPLE_STANDARD", "Maple")
                        .Help("This version is the standard maple board, with STM32F103RBT6.");
                }

                if (Symbols.ArchChipStm32f103cb.Value)
                {
                    choice.Option(SelectBoardType.Mini, "MAPLE_MINI", "Maple Mini")
                        .Help("This version is a mini layout of the normal one, with STM32F103CBT6.\nIt has different bootloader, memory size, and pin layout.");
                }
            });
        }
    }
}
