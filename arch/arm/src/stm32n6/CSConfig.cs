using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32n6;

internal sealed class Stm32n6Menu : Menu
{
    public enum Stm32N6ChipSelection { Stm32n657x0 }
    public Config<bool> Stm32N6Peripherals { get; private set; } = null!;
    public Config<bool> Stm32Stm32n6xxxx { get; private set; } = null!;
    public Choice<Stm32N6ChipSelection> SelectedStm32N6ChipSelection { get; private set; } = null!;

    internal Stm32n6Menu()
    {
        if (Symbols.ArchChipStm32n6.Value)
        {
            this.Comment("STM32N6 Configuration Options");

            Stm32N6Peripherals = this.Config<bool>("STM32_N6_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32N6Peripherals.Value)
            {
                Symbols.Stm32HaveUsart1.Value = true;
            }

            Stm32Stm32n6xxxx = this.Config<bool>("STM32_STM32N6XXXX")
                .Default(true);

            if (Symbols.ArchChipStm32n6.Value)
            {
                SelectedStm32N6ChipSelection = this.Choice<Stm32N6ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 N6 Chip Selection");
                    choice.Default(Stm32N6ChipSelection.Stm32n657x0);

                    choice.Option(Stm32N6ChipSelection.Stm32n657x0, "ARCH_CHIP_STM32N657X0", "STM32N657X0");
                    if (choice.Is(Stm32N6ChipSelection.Stm32n657x0))
                    {
                        Symbols.Stm32Stm32n6xxxx.Value = true;
                    }
                });
            }
        }
    }
}
