using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32u5;

internal sealed class Stm32u5Menu : Menu
{
    public enum Stm32U5ChipSelection { Stm32u585ai, Stm32u5a5zjt }
    public Config<bool> Stm32U5Peripherals { get; private set; } = null!;
    public Choice<Stm32U5ChipSelection> SelectedStm32U5ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32u5a5xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32u585xx { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigK { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigT { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigC { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigR { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigJ { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigM { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigV { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigQ { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigZ { get; private set; } = null!;
    public Config<bool> Stm32u5IoConfigA { get; private set; } = null!;

    internal Stm32u5Menu()
    {
        if (Symbols.ArchChipStm32u5.Value)
        {
            this.Comment("STM32U5 Configuration Options");

            Stm32U5Peripherals = this.Config<bool>("STM32_U5_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32U5Peripherals.Value)
            {
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveCrs.Value = true;
                Symbols.Stm32HaveDac1.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveFmac.Value = true;
                Symbols.Stm32HaveFsmc.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveI2c1.Value = true;
                Symbols.Stm32HaveI2c2.Value = true;
                Symbols.Stm32HaveI2c3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveLptim3.Value = true;
                Symbols.Stm32HaveLptim4.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                if (Symbols.Stm32Stm32u535xx.Raw | Symbols.ConfigStm32Stm32u545xx.Raw | Symbols.Stm32Stm32u575xx.Raw | Symbols.Stm32Stm32u585xx.Raw)
                {
                    Symbols.Stm32HaveOtgfs.Value = true;
                }
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                Symbols.Stm32HaveSai2.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveSdmmc2.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSpi2.Value = true;
                Symbols.Stm32HaveSpi3.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveTsc.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveGpadma1.Value = true;
                Symbols.Stm32HaveMdf1.Value = true;
                Symbols.Stm32HaveFlash.Value = true;
                Symbols.Stm32HaveRamcfg.Value = true;
                Symbols.Stm32HaveGtzc1.Value = true;
                Symbols.Stm32HaveGtzc2.Value = true;
                Symbols.Stm32HaveDcache1.Value = true;
                Symbols.Stm32HaveSram1.Value = true;
                Symbols.Stm32HaveSram2.Value = true;
                Symbols.Stm32HaveSram3.Value = true;
                Symbols.Stm32HaveSram5.Value = true;
                Symbols.Stm32HaveDcmiPssi.Value = true;
                Symbols.Stm32HavePka.Value = true;
                Symbols.Stm32HaveSaes.Value = true;
                Symbols.Stm32HaveOctospim.Value = true;
                Symbols.Stm32HaveOtfdec1.Value = true;
                Symbols.Stm32HaveOtfdec2.Value = true;
                Symbols.Stm32HaveOctospi1.Value = true;
                Symbols.Stm32HaveOctospi2.Value = true;
                Symbols.Stm32HaveLpgpio1.Value = true;
                Symbols.Stm32HaveLpdma1.Value = true;
                Symbols.Stm32HaveAdf1.Value = true;
                Symbols.Stm32HaveUcpd1.Value = true;
                Symbols.Stm32HaveVref.Value = true;
                Symbols.Stm32HaveRtcapb.Value = true;
                Symbols.Stm32HaveRtcMagic.Value = true;
                Symbols.Stm32HaveCrc.Value = true;
                Symbols.Stm32HavePwr.Value = true;
                Symbols.Stm32HaveBkpsram.Value = true;
                Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            }

            if (Symbols.ArchChipStm32u5.Value)
            {
                SelectedStm32U5ChipSelection = this.Choice<Stm32U5ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 U5 Chip Selection");
                    choice.Default(Stm32U5ChipSelection.Stm32u585ai);

                    choice.Option(Stm32U5ChipSelection.Stm32u585ai, "ARCH_CHIP_STM32U585AI", "STM32U585AI")
                        .Help("STM32 U5 Cortex M33, 2048 Kb FLASH, 768 Kb SRAM");
                    if (choice.Is(Stm32U5ChipSelection.Stm32u585ai))
                    {
                        Symbols.Stm32Stm32u585xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32u5IoConfigA.Value = true;
                    }

                    choice.Option(Stm32U5ChipSelection.Stm32u5a5zjt, "ARCH_CHIP_STM32U5A5ZJT", "STM32U5A5ZJT")
                        .Help("STM32 U5 Cortex M33, 4096 Kb FLASH, 2500 Kb SRAM, tqfp144");
                    if (choice.Is(Stm32U5ChipSelection.Stm32u5a5zjt))
                    {
                        Symbols.Stm32Stm32u5a5xx.Value = true;
                        Symbols.Stm32u5IoConfigA.Value = true;
                    }
                });
            }

            Stm32Stm32u5a5xx = this.Config<bool>("STM32_STM32U5A5XX")
                .Default(false);
            if (Symbols.Stm32Stm32u5a5xx.Value)
            {
                Symbols.Stm32HaveOtghs.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveCordic.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
                Symbols.Stm32HaveIpCordicM3m4V1.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveFdcan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveI2c5.Value = true;
                Symbols.Stm32HaveI2c6.Value = true;
            }

            Stm32Stm32u585xx = this.Config<bool>("STM32_STM32U585XX")
                .Default(false);
            if (Symbols.Stm32Stm32u585xx.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveCordic.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
                Symbols.Stm32HaveIpCordicM3m4V1.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveFdcan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
            }

            Stm32u5IoConfigK = this.Config<bool>("STM32U5_IO_CONFIG_K")
                .Default(false);

            Stm32u5IoConfigT = this.Config<bool>("STM32U5_IO_CONFIG_T")
                .Default(false);

            Stm32u5IoConfigC = this.Config<bool>("STM32U5_IO_CONFIG_C")
                .Default(false);

            Stm32u5IoConfigR = this.Config<bool>("STM32U5_IO_CONFIG_R")
                .Default(false);

            Stm32u5IoConfigJ = this.Config<bool>("STM32U5_IO_CONFIG_J")
                .Default(false);

            Stm32u5IoConfigM = this.Config<bool>("STM32U5_IO_CONFIG_M")
                .Default(false);

            Stm32u5IoConfigV = this.Config<bool>("STM32U5_IO_CONFIG_V")
                .Default(false);

            Stm32u5IoConfigQ = this.Config<bool>("STM32U5_IO_CONFIG_Q")
                .Default(false);

            Stm32u5IoConfigZ = this.Config<bool>("STM32U5_IO_CONFIG_Z")
                .Default(false);

            Stm32u5IoConfigA = this.Config<bool>("STM32U5_IO_CONFIG_A")
                .Default(false);
        }
    }
}
