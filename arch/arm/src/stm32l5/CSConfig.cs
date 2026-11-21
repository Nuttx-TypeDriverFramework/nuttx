using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32l5;

internal sealed class Stm32l5Menu : Menu
{
    public enum Stm32L5ChipSelection { Stm32l552ze, Stm32l562qe }
    public Config<bool> Stm32L5Peripherals { get; private set; } = null!;
    public Choice<Stm32L5ChipSelection> SelectedStm32L5ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32l562xx { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigK { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigT { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigC { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigR { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigJ { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigM { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigV { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigQ { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigZ { get; private set; } = null!;
    public Config<bool> Stm32l5IoConfigA { get; private set; } = null!;

    internal Stm32l5Menu()
    {
        if (Symbols.ArchChipStm32l5.Value)
        {
            this.Comment("STM32L5 Configuration Options");

            Stm32L5Peripherals = this.Config<bool>("STM32_L5_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32L5Peripherals.Value)
            {
                Symbols.Stm32HaveRtcSubseconds.Value = true;
                Symbols.Stm32HaveRtcMagic.Value = true;
                Symbols.Stm32HaveRtc.Value = true;
                Symbols.Stm32HavePwr.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSpi2.Value = true;
                Symbols.Stm32HaveSpi3.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
            }

            if (Symbols.ArchChipStm32l5.Value)
            {
                SelectedStm32L5ChipSelection = this.Choice<Stm32L5ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 L5 Chip Selection");
                    choice.Default(Stm32L5ChipSelection.Stm32l552ze);

                    choice.Option(Stm32L5ChipSelection.Stm32l552ze, "ARCH_CHIP_STM32L552ZE", "STM32L552ZE")
                        .Help("STM32 L5 Cortex M33, 512 Kb FLASH, 256 Kb SRAM");
                    if (choice.Is(Stm32L5ChipSelection.Stm32l552ze))
                    {
                        Symbols.Stm32Stm32l562xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l5IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L5ChipSelection.Stm32l562qe, "ARCH_CHIP_STM32L562QE", "STM32L562QE")
                        .Help("STM32 L5 Cortex M33, 512 Kb FLASH, 256 Kb SRAM");
                    if (choice.Is(Stm32L5ChipSelection.Stm32l562qe))
                    {
                        Symbols.Stm32Stm32l562xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l5IoConfigQ.Value = true;
                    }
                });
            }

            Stm32Stm32l562xx = this.Config<bool>("STM32_STM32L562XX")
                .Default(false);
            if (Symbols.Stm32Stm32l562xx.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
            }

            Stm32l5IoConfigK = this.Config<bool>("STM32L5_IO_CONFIG_K")
                .Default(false);

            Stm32l5IoConfigT = this.Config<bool>("STM32L5_IO_CONFIG_T")
                .Default(false);

            Stm32l5IoConfigC = this.Config<bool>("STM32L5_IO_CONFIG_C")
                .Default(false);

            Stm32l5IoConfigR = this.Config<bool>("STM32L5_IO_CONFIG_R")
                .Default(false);

            Stm32l5IoConfigJ = this.Config<bool>("STM32L5_IO_CONFIG_J")
                .Default(false);

            Stm32l5IoConfigM = this.Config<bool>("STM32L5_IO_CONFIG_M")
                .Default(false);

            Stm32l5IoConfigV = this.Config<bool>("STM32L5_IO_CONFIG_V")
                .Default(false);

            Stm32l5IoConfigQ = this.Config<bool>("STM32L5_IO_CONFIG_Q")
                .Default(false);

            Stm32l5IoConfigZ = this.Config<bool>("STM32L5_IO_CONFIG_Z")
                .Default(false);

            Stm32l5IoConfigA = this.Config<bool>("STM32L5_IO_CONFIG_A")
                .Default(false);
        }
    }
}
