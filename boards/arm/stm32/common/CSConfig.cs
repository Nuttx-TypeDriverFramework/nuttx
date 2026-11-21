using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> BoardStm32Ihm07m1 { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm07m1Vbus { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm07m1Pot { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm08m1 { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm08m1Vbus { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm08m1Pot { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm16m1 { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm16m1Vbus { get; private set; } = null!;
    public Config<bool> BoardStm32Ihm16m1Pot { get; private set; } = null!;
    public Config<int> BoardStm32Hall3phaseSamples { get; private set; } = null!;

    internal CommonMenu()
    {
        if (Symbols.Stm32Foc.Value)
        {
            BoardStm32Ihm07m1 = this.Config<bool>("BOARD_STM32_IHM07M1", isMenu: true)
                .Prompt("X-NUCLEO-IHM07M1 board support")
                .Default(false)
                .Help("Board based on the L6230 DMOS driver.");

            if (BoardStm32Ihm07m1.Value)
            {
                BoardStm32Ihm07m1Vbus = this.Config<bool>("BOARD_STM32_IHM07M1_VBUS")
                    .Prompt("X-NUCLEO-IHM07M1 board VBUS sense")
                    .Default(false);

                BoardStm32Ihm07m1Pot = this.Config<bool>("BOARD_STM32_IHM07M1_POT")
                    .Prompt("X-NUCLEO-IHM07M1 board POT support")
                    .Default(false);
            }

            BoardStm32Ihm08m1 = this.Config<bool>("BOARD_STM32_IHM08M1", isMenu: true)
                .Prompt("X-NUCLEO-IHM08M1 board support")
                .Default(false)
                .Help("Board based on the discrete L6398 gate drivers and STL220N6F7 POWER MOSFETs.");
            if (Symbols.BoardStm32Ihm08m1.Value)
            {
                Symbols.Stm32FocHasPwmComplementary.Value = true;
            }

            if (BoardStm32Ihm08m1.Value)
            {
                BoardStm32Ihm08m1Vbus = this.Config<bool>("BOARD_STM32_IHM08M1_VBUS")
                    .Prompt("X-NUCLEO-IHM08M1 board VBUS sense")
                    .Default(false);

                BoardStm32Ihm08m1Pot = this.Config<bool>("BOARD_STM32_IHM08M1_POT")
                    .Prompt("X-NUCLEO-IHM08M1 board POT support")
                    .Default(false);
            }

            BoardStm32Ihm16m1 = this.Config<bool>("BOARD_STM32_IHM16M1", isMenu: true)
                .Prompt("X-NUCLEO-IHM16M1 board support")
                .Default(false)
                .Help("Board based on the STSPIN830 three-phase brushless motor driver.");

            if (BoardStm32Ihm16m1.Value)
            {
                BoardStm32Ihm16m1Vbus = this.Config<bool>("BOARD_STM32_IHM16M1_VBUS")
                    .Prompt("X-NUCLEO-IHM16M1 board VBUS sense")
                    .Default(false);

                BoardStm32Ihm16m1Pot = this.Config<bool>("BOARD_STM32_IHM16M1_POT")
                    .Prompt("X-NUCLEO-IHM16M1 board POT support")
                    .Default(false);
            }
        }

        if (Symbols.SensorsHall3phase.Value)
        {
            BoardStm32Hall3phaseSamples = this.Config<int>("BOARD_STM32_HALL3PHASE_SAMPLES")
                .Prompt("3-phase Hall effect sensor number of samples")
                .Default(10);
        }
    }
}
