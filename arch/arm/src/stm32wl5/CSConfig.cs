using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32wl5;

internal sealed class Stm32wl5Menu : Menu
{
    public enum Stm32Wl5ChipSelection { Cpu1, Cpu2 }
    public Config<bool> Stm32Wl5Peripherals { get; private set; } = null!;
    public Choice<Stm32Wl5ChipSelection> SelectedStm32Wl5ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32wl5xxx { get; private set; } = null!;
    public Config<bool> Stm32Stm32wl5xxxCpu1 { get; private set; } = null!;

    internal Stm32wl5Menu()
    {
        if (Symbols.ArchChipStm32wl5.Value)
        {
            this.Comment("STM32WL5 Configuration Options");

            Stm32Wl5Peripherals = this.Config<bool>("STM32_WL5_PERIPHERALS")
                .Default(static () => Symbols.ArchChipStm32wl5.Value);
            if (Symbols.Stm32Wl5Peripherals.Value)
            {
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveIpcc.Value = true;
            }

            if (Symbols.ArchChipStm32wl5.Value)
            {
                SelectedStm32Wl5ChipSelection = this.Choice<Stm32Wl5ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 WL5 Chip Selection");
                    choice.Default(Stm32Wl5ChipSelection.Cpu1);

                    choice.Option(Stm32Wl5ChipSelection.Cpu1, "ARCH_CHIP_STM32WL55JC_CPU1", "STM32WL55JC (cpu1)")
                        .Help("STM32 WL5 Cortex M4 (cpu1), 256kiB FLASH, 64kiB SRAM");
                    if (choice.Is(Stm32Wl5ChipSelection.Cpu1))
                    {
                        Symbols.Stm32Stm32wl5xxxCpu1.Value = true;
                        Symbols.Stm32Stm32wl5xxx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }

                    choice.Option(Stm32Wl5ChipSelection.Cpu2, "ARCH_CHIP_STM32WL55JC_CPU2", "STM32WL55JC (cpu2)")
                        .Help("STM32 WL5 Cortex M0 (cpu2), 256kiB FLASH, 64kiB SRAM");
                    if (choice.Is(Stm32Wl5ChipSelection.Cpu2))
                    {
                        Symbols.Stm32Stm32wl5xxxCpu2.Raw = "y";
                        Symbols.Stm32Stm32wl5xxx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                });
            }

            Stm32Stm32wl5xxx = this.Config<bool>("STM32_STM32WL5XXX");

            Stm32Stm32wl5xxxCpu1 = this.Config<bool>("STM32_STM32WL5XXX_CPU1")
                .Default(true);
            if (Symbols.Stm32Stm32wl5xxxCpu1.Value)
            {
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSpi2s2.Value = true;
            }
        }
    }
}
