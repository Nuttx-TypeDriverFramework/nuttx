using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32h5;

internal sealed class Stm32h5Menu : Menu
{
    public enum Stm32H5ChipSelection { Stm32h563zi }
    public Config<bool> Stm32H5Peripherals { get; private set; } = null!;
    public Choice<Stm32H5ChipSelection> SelectedStm32H5ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32h5xxxx { get; private set; } = null!;
    public Config<bool> Stm32Stm32h56xxx { get; private set; } = null!;
    public Config<bool> Stm32Stm32h563xx { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigK { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigT { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigC { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigR { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigJ { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigM { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigV { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigQ { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigZ { get; private set; } = null!;
    public Config<bool> Stm32h5IoConfigA { get; private set; } = null!;

    internal Stm32h5Menu()
    {
        if (Symbols.ArchChipStm32h5.Value)
        {
            this.Comment("STM32H5 Configuration Options");

            Stm32H5Peripherals = this.Config<bool>("STM32_H5_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32H5Peripherals.Value)
            {
                Symbols.Stm32HaveDma1.Value = true;
                Symbols.Stm32HaveDma2.Value = true;
                Symbols.Stm32HaveI2c1.Value = true;
                Symbols.Stm32HaveI2c2.Value = true;
                Symbols.Stm32HaveI2c3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSpi2.Value = true;
                Symbols.Stm32HaveSpi3.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveDts.Value = true;
                Symbols.Stm32HaveQspi1.Value = true;
                Symbols.Stm32HaveUsbfsMode.Value = true;
                Symbols.Stm32HaveUsbdrdHost.Value = true;
                Symbols.Stm32HaveAdcH5.Value = true;
                Symbols.Stm32HaveUsartH5.Value = true;
                Symbols.Stm32HaveI2cH5.Value = true;
            }

            if (Symbols.ArchChipStm32h5.Value)
            {
                SelectedStm32H5ChipSelection = this.Choice<Stm32H5ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 H5 Chip Selection");
                    choice.Default(Stm32H5ChipSelection.Stm32h563zi);

                    choice.Option(Stm32H5ChipSelection.Stm32h563zi, "ARCH_CHIP_STM32H563ZI", "STM32H563ZI")
                        .Help("STM32 H5 Cortex M33, 512 Kb FLASH, 256 Kb SRAM");
                    if (choice.Is(Stm32H5ChipSelection.Stm32h563zi))
                    {
                        Symbols.ArchCortexm33.Value = true;
                        Symbols.Stm32Stm32h5xxxx.Value = true;
                        Symbols.Stm32Stm32h56xxx.Value = true;
                        Symbols.Stm32Stm32h563xx.Value = true;
                        Symbols.Stm32Stm32h5x3xx.Raw = "y";
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32h5IoConfigZ.Value = true;
                    }
                });
            }

            Stm32Stm32h5xxxx = this.Config<bool>("STM32_STM32H5XXXX")
                .Default(false);
            if (Symbols.Stm32Stm32h5xxxx.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveIcache.Value = true;
            }

            Stm32Stm32h56xxx = this.Config<bool>("STM32_STM32H56XXX")
                .Default(false);
            if (Symbols.Stm32Stm32h56xxx.Value)
            {
                Symbols.Stm32HaveCordic.Value = true;
                Symbols.Stm32HaveFdcan1.Value = true;
                Symbols.Stm32HaveFdcan2.Value = true;
                Symbols.Stm32HaveIpCordicM3m4V1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveUsart6.Value = true;
                Symbols.Stm32HaveUart7.Value = true;
                Symbols.Stm32HaveUart8.Value = true;
                Symbols.Stm32HaveUart9.Value = true;
                Symbols.Stm32HaveUsart10.Value = true;
                Symbols.Stm32HaveUsart11.Value = true;
                Symbols.Stm32HaveUart12.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
                Symbols.Stm32HaveSpi5.Value = true;
                Symbols.Stm32HaveSpi6.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveUsbfs.Value = true;
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveIcacheRemap.Raw = "y";
            }

            Stm32Stm32h563xx = this.Config<bool>("STM32_STM32H563XX")
                .Default(false);
            if (Symbols.Stm32Stm32h563xx.Value)
            {
                Symbols.Stm32HaveEthernet.Value = true;
            }

            Stm32h5IoConfigK = this.Config<bool>("STM32H5_IO_CONFIG_K")
                .Default(false);

            Stm32h5IoConfigT = this.Config<bool>("STM32H5_IO_CONFIG_T")
                .Default(false);

            Stm32h5IoConfigC = this.Config<bool>("STM32H5_IO_CONFIG_C")
                .Default(false);

            Stm32h5IoConfigR = this.Config<bool>("STM32H5_IO_CONFIG_R")
                .Default(false);

            Stm32h5IoConfigJ = this.Config<bool>("STM32H5_IO_CONFIG_J")
                .Default(false);

            Stm32h5IoConfigM = this.Config<bool>("STM32H5_IO_CONFIG_M")
                .Default(false);

            Stm32h5IoConfigV = this.Config<bool>("STM32H5_IO_CONFIG_V")
                .Default(false);

            Stm32h5IoConfigQ = this.Config<bool>("STM32H5_IO_CONFIG_Q")
                .Default(false);

            Stm32h5IoConfigZ = this.Config<bool>("STM32H5_IO_CONFIG_Z")
                .Default(false);

            Stm32h5IoConfigA = this.Config<bool>("STM32H5_IO_CONFIG_A")
                .Default(false);

            this.Comment("STM32H5 SRAM2 Options");
        }
    }
}
