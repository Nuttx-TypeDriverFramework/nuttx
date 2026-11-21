using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.BG431bEsc1;

internal sealed class BG431bEsc1Menu : Menu
{
    public enum PllClockSource { Hsi, Hse }
    public Choice<PllClockSource> SelectedPllClockSource { get; private set; } = null!;
    public Config<bool> BoardStm32Bg431besc1FocVbus { get; private set; } = null!;
    public Config<bool> BoardStm32Bg431besc1FocPot { get; private set; } = null!;
    public Config<bool> BoardStm32Bg431besc1Canterm { get; private set; } = null!;

    internal BG431bEsc1Menu()
    {
        if (Symbols.ArchBoardBG431bEsc1.Value)
        {
            SelectedPllClockSource = this.Choice<PllClockSource>(choice =>
            {
                choice.Prompt("PLL clock source");
                choice.Default(PllClockSource.Hsi);

                choice.Option(PllClockSource.Hsi, "BOARD_STM32_BG431BESC1_USE_HSI", "HSI");

                choice.Option(PllClockSource.Hse, "BOARD_STM32_BG431BESC1_USE_HSE", "HSE");
            });

            if (Symbols.Stm32Foc.Value)
            {
                BoardStm32Bg431besc1FocVbus = this.Config<bool>("BOARD_STM32_BG431BESC1_FOC_VBUS")
                    .Prompt("B-G431B-ESC1 board VBUS sense")
                    .Default(false);

                BoardStm32Bg431besc1FocPot = this.Config<bool>("BOARD_STM32_BG431BESC1_FOC_POT")
                    .Prompt("B-G431B-ESC1 board POT support")
                    .Default(false);
            }

            BoardStm32Bg431besc1Canterm = this.Config<bool>("BOARD_STM32_BG431BESC1_CANTERM")
                .Prompt("B-G431B-ESC1 use on-board CAN terminator resistor")
                .Default(true);
        }
    }
}
