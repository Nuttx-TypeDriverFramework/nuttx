using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32wb;

internal sealed class Stm32wbMenu : Menu
{
    public enum Stm32WbChipSelection { Stm32wb10cc, Stm32wb15cc, Stm32wb30ce, Stm32wb50cg, Stm32wb35cc, Stm32wb35ce, Stm32wb55cc, Stm32wb55rc, Stm32wb55vc, Stm32wb55ce, Stm32wb55re, Stm32wb55ve, Stm32wb55vy, Stm32wb55cg, Stm32wb55rg, Stm32wb55vg }
    public Config<bool> Stm32WbPeripherals { get; private set; } = null!;
    public Choice<Stm32WbChipSelection> SelectedStm32WbChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb10 { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb15 { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb30 { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb50 { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb35 { get; private set; } = null!;
    public Config<bool> Stm32Stm32wb55 { get; private set; } = null!;
    public Config<bool> Stm32wbIoConfigC { get; private set; } = null!;
    public Config<bool> Stm32wbIoConfigC48e { get; private set; } = null!;
    public Config<bool> Stm32wbIoConfigC49 { get; private set; } = null!;
    public Config<bool> Stm32wbIoConfigR { get; private set; } = null!;
    public Config<bool> Stm32wbIoConfigV { get; private set; } = null!;

    internal Stm32wbMenu()
    {
        if (Symbols.ArchChipStm32wb.Value)
        {
            this.Comment("STM32WB Configuration Options");

            Stm32WbPeripherals = this.Config<bool>("STM32_WB_PERIPHERALS")
                .Default(static () => Symbols.ArchChipStm32wb.Value);
            if (Symbols.Stm32WbPeripherals.Value)
            {
                Symbols.Stm32HaveBle.Value = true;
                Symbols.Stm32HaveDma1.Value = true;
                Symbols.Stm32HaveMbox.Value = true;
                Symbols.Stm32HaveIpcc.Value = true;
                Symbols.Stm32HaveSram2a.Value = true;
                Symbols.Stm32HaveSram2b.Value = true;
                Symbols.Stm32HaveI2c1.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                if (Symbols.Stm32HaveLpuart.Value)
                {
                    Symbols.Stm32HaveLpuart1.Value = true;
                }
                Symbols.Stm32HaveRtcSubseconds.Value = true;
                Symbols.Stm32HaveRtcMagic.Value = true;
                Symbols.Stm32HaveRtc.Value = true;
                Symbols.Stm32HaveCrc.Value = true;
                Symbols.Stm32HavePwr.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
            }

            if (Symbols.ArchChipStm32wb.Value)
            {
                SelectedStm32WbChipSelection = this.Choice<Stm32WbChipSelection>(choice =>
                {
                    choice.Prompt("STM32 WB Chip Selection");
                    choice.Default(Stm32WbChipSelection.Stm32wb55rg);

                    choice.Option(Stm32WbChipSelection.Stm32wb10cc, "ARCH_CHIP_STM32WB10CC", "STM32WB10CC")
                        .Help("STM32 WB Cortex M4, 320 Kb FLASH, 12+32+4 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb10cc))
                    {
                        Symbols.Stm32Stm32wb10.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigC320.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb15cc, "ARCH_CHIP_STM32WB15CC", "STM32WB15CC")
                        .Help("STM32 WB Cortex M4, 320 Kb FLASH, 12+32+4 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb15cc))
                    {
                        Symbols.Stm32Stm32wb15.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigC320.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb30ce, "ARCH_CHIP_STM32WB30CE", "STM32WB30CE")
                        .Help("STM32 WB Cortex M4, 512 Kb FLASH, 32+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb30ce))
                    {
                        Symbols.Stm32Stm32wb30.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb50cg, "ARCH_CHIP_STM32WB50CG", "STM32WB50CG")
                        .Help("STM32 WB Cortex M4, 1024 Kb FLASH, 64+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb50cg))
                    {
                        Symbols.Stm32Stm32wb50.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb35cc, "ARCH_CHIP_STM32WB35CC", "STM32WB35CC")
                        .Help("STM32 WB Cortex M4, 256 Kb FLASH, 32+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb35cc))
                    {
                        Symbols.Stm32Stm32wb35.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb35ce, "ARCH_CHIP_STM32WB35CE", "STM32WB35CE")
                        .Help("STM32 WB Cortex M4, 512 Kb FLASH, 32+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb35ce))
                    {
                        Symbols.Stm32Stm32wb35.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55cc, "ARCH_CHIP_STM32WB55CC", "STM32WB55CC")
                        .Help("STM32 WB Cortex M4, 256 Kb FLASH, 64+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55cc))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55rc, "ARCH_CHIP_STM32WB55RC", "STM32WB55RC")
                        .Help("STM32 WB Cortex M4, 256 Kb FLASH, 64+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55rc))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigR.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55vc, "ARCH_CHIP_STM32WB55VC", "STM32WB55VC")
                        .Help("STM32 WB Cortex M4, 256 Kb FLASH, 64+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55vc))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigV.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55ce, "ARCH_CHIP_STM32WB55CE", "STM32WB55CE")
                        .Help("STM32 WB Cortex M4, 512 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55ce))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55re, "ARCH_CHIP_STM32WB55RE", "STM32WB55RE")
                        .Help("STM32 WB Cortex M4, 512 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55re))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigR.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55ve, "ARCH_CHIP_STM32WB55VE", "STM32WB55VE")
                        .Help("STM32 WB Cortex M4, 512 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55ve))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigV.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55vy, "ARCH_CHIP_STM32WB55VY", "STM32WB55VY")
                        .Help("STM32 WB Cortex M4, 640 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55vy))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigV.Value = true;
                        Symbols.Stm32FlashConfigY.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55cg, "ARCH_CHIP_STM32WB55CG", "STM32WB55CG")
                        .Help("STM32 WB Cortex M4, 1024 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55cg))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigC.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55rg, "ARCH_CHIP_STM32WB55RG", "STM32WB55RG")
                        .Help("STM32 WB Cortex M4, 1024 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55rg))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigR.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                    }

                    choice.Option(Stm32WbChipSelection.Stm32wb55vg, "ARCH_CHIP_STM32WB55VG", "STM32WB55VG")
                        .Help("STM32 WB Cortex M4, 1024 Kb FLASH, 192+32+32 Kb SRAM");
                    if (choice.Is(Stm32WbChipSelection.Stm32wb55vg))
                    {
                        Symbols.Stm32Stm32wb55.Value = true;
                        Symbols.Stm32wbIoConfigV.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                    }
                });
            }

            Stm32Stm32wb10 = this.Config<bool>("STM32_STM32WB10")
                .Default(false);
            if (Symbols.Stm32Stm32wb10.Value)
            {
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTsc.Value = true;
            }

            Stm32Stm32wb15 = this.Config<bool>("STM32_STM32WB15")
                .Default(false);
            if (Symbols.Stm32Stm32wb15.Value)
            {
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTsc.Value = true;
                Symbols.Stm32HaveLpuart.Value = true;
                if (!Symbols.ArchChipStm32wb15ccuxe.Raw)
                {
                    Symbols.Stm32HaveSmps.Value = true;
                }
            }

            Stm32Stm32wb30 = this.Config<bool>("STM32_STM32WB30")
                .Default(false);
            if (Symbols.Stm32Stm32wb30.Value)
            {
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
            }

            Stm32Stm32wb50 = this.Config<bool>("STM32_STM32WB50")
                .Default(false);
            if (Symbols.Stm32Stm32wb50.Value)
            {
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
            }

            Stm32Stm32wb35 = this.Config<bool>("STM32_STM32WB35")
                .Default(false);
            if (Symbols.Stm32Stm32wb35.Value)
            {
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveDma2.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveI2c3.Value = true;
                Symbols.Stm32HaveQspi.Value = true;
                Symbols.Stm32HaveUsb.Value = true;
                Symbols.Stm32HaveSai.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveSmps.Value = true;
            }

            Stm32Stm32wb55 = this.Config<bool>("STM32_STM32WB55")
                .Default(false);
            if (Symbols.Stm32Stm32wb55.Value)
            {
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveDma2.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveI2c3.Value = true;
                if (Symbols.Stm32wbIoConfigR.Value || Symbols.Stm32wbIoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi2.Value = true;
                }
                Symbols.Stm32HaveQspi.Value = true;
                Symbols.Stm32HaveUsb.Value = true;
                Symbols.Stm32HaveSai.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveLpuart.Value = true;
                if (Symbols.Stm32wbIoConfigR.Value || Symbols.Stm32wbIoConfigV.Value)
                {
                    Symbols.Stm32HaveTsc.Value = true;
                }
                Symbols.Stm32HaveLcd.Value = true;
                Symbols.Stm32HaveSmps.Value = true;
            }

            Stm32wbIoConfigC = this.Config<bool>("STM32WB_IO_CONFIG_C")
                .Default(false);
            if (Symbols.Stm32wbIoConfigC.Value)
            {
                Symbols.Stm32GpioHavePorte.Value = true;
            }

            Stm32wbIoConfigC48e = this.Config<bool>("STM32WB_IO_CONFIG_C_48E")
                .Default(false);
            if (Symbols.Stm32wbIoConfigC48E.Value)
            {
                Symbols.Stm32GpioHavePorte.Value = true;
            }

            Stm32wbIoConfigC49 = this.Config<bool>("STM32WB_IO_CONFIG_C_49")
                .Default(false);

            Stm32wbIoConfigR = this.Config<bool>("STM32WB_IO_CONFIG_R")
                .Default(false);
            if (Symbols.Stm32wbIoConfigR.Value)
            {
                Symbols.Stm32GpioHavePortd.Value = true;
                Symbols.Stm32GpioHavePorte.Value = true;
            }

            Stm32wbIoConfigV = this.Config<bool>("STM32WB_IO_CONFIG_V")
                .Default(false);
            if (Symbols.Stm32wbIoConfigV.Value)
            {
                Symbols.Stm32GpioHavePortd.Value = true;
                Symbols.Stm32GpioHavePorte.Value = true;
            }
        }
    }
}
