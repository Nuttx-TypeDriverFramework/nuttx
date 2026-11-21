using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32f7;

internal sealed class Stm32f7Menu : Menu
{
    public enum Stm32F7ChipSelection { Stm32f722rc, Stm32f722re, Stm32f722vc, Stm32f722ve, Stm32f722zc, Stm32f722ze, Stm32f722ic, Stm32f722ie, Stm32f723rc, Stm32f723re, Stm32f723vc, Stm32f723ve, Stm32f723zc, Stm32f723ze, Stm32f723ic, Stm32f723ie, Stm32f745vg, Stm32f745ve, Stm32f745ig, Stm32f745ie, Stm32f745ze, Stm32f745zg, Stm32f746bg, Stm32f746vg, Stm32f746ve, Stm32f746be, Stm32f746zg, Stm32f746ie, Stm32f746ng, Stm32f746ne, Stm32f746ze, Stm32f746ig, Stm32f756ng, Stm32f756bg, Stm32f756ig, Stm32f756vg, Stm32f756zg, Stm32f765ni, Stm32f765vi, Stm32f765vg, Stm32f765bi, Stm32f765ng, Stm32f765zg, Stm32f765zi, Stm32f765ig, Stm32f765bg, Stm32f765ii, Stm32f767ng, Stm32f767ig, Stm32f767vg, Stm32f767zg, Stm32f767ni, Stm32f767vi, Stm32f767bg, Stm32f767zi, Stm32f767ii, Stm32f769bi, Stm32f769ii, Stm32f769bg, Stm32f769ni, Stm32f769ai, Stm32f769ng, Stm32f769ig, Stm32f777zi, Stm32f777vi, Stm32f777ni, Stm32f777bi, Stm32f777ii, Stm32f778ai, Stm32f779ii, Stm32f779ni, Stm32f779bi, Stm32f779ai }
    public Config<bool> Stm32F7Peripherals { get; private set; } = null!;
    public Choice<Stm32F7ChipSelection> SelectedStm32F7ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32f72xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f73xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f74xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f75xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f76xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f77xx { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigR { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigV { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigI { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigZ { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigN { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigB { get; private set; } = null!;
    public Config<bool> Stm32f7IoConfigA { get; private set; } = null!;
    public Config<bool> Stm32Stm32f722xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f723xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f745xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f746xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f756xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f765xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f767xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f768xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f768ax { get; private set; } = null!;
    public Config<bool> Stm32Stm32f769xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f769ax { get; private set; } = null!;
    public Config<bool> Stm32Stm32f777xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f778xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f778ax { get; private set; } = null!;
    public Config<bool> Stm32Stm32f779xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f779ax { get; private set; } = null!;

    internal Stm32f7Menu()
    {
        if (Symbols.ArchChipStm32f7.Value)
        {
            this.Comment("STM32 F7 Configuration Options");

            Stm32F7Peripherals = this.Config<bool>("STM32_F7_PERIPHERALS")
                .Default(static () => Symbols.ArchChipStm32f7.Value);
            if (Symbols.Stm32F7Peripherals.Value)
            {
                Symbols.Stm32HaveAdc1.Value = true;
                Symbols.Stm32HaveAdc2.Value = true;
                Symbols.Stm32HaveAdc3.Value = true;
                Symbols.Stm32HaveCommonFoc.Value = true;
                Symbols.Stm32HaveDac1.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveDma1.Value = true;
                Symbols.Stm32HaveDma2.Value = true;
                if (Symbols.Stm32HaveEthrnet.Value)
                {
                    Symbols.Stm32HaveEthernet.Value = true;
                }
                Symbols.Stm32HaveI2c1.Value = true;
                Symbols.Stm32HaveI2c2.Value = true;
                Symbols.Stm32HaveI2c3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                if (!Symbols.Stm32Spi3.Value)
                {
                    Symbols.Stm32HaveI2s3.Value = true;
                }
                Symbols.Stm32HaveIocompensation.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveCec.Value = true;
                Symbols.Stm32HaveOtgfs.Value = true;
                Symbols.Stm32HaveRtcSubseconds.Value = true;
                Symbols.Stm32HaveRtcMagic.Value = true;
                Symbols.Stm32HaveRtc.Value = true;
                Symbols.Stm32HaveCrc.Value = true;
                Symbols.Stm32HavePwr.Value = true;
                Symbols.Stm32HaveBkpsram.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSpi2.Value = true;
                Symbols.Stm32HaveSpi3.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveUart7.Value = true;
                Symbols.Stm32HaveUart8.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUsart6.Value = true;
                Symbols.Stm32HaveFlashArtAccelerator.Value = true;
                Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            }

            if (Symbols.ArchChipStm32f7.Value)
            {
                SelectedStm32F7ChipSelection = this.Choice<Stm32F7ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 F7 Chip Selection");
                    choice.Default(Stm32F7ChipSelection.Stm32f746ng);

                    choice.Option(Stm32F7ChipSelection.Stm32f722rc, "ARCH_CHIP_STM32F722RC", "STM32F722RC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722rc))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigR.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722re, "ARCH_CHIP_STM32F722RE", "STM32F722RE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722re))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigR.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722vc, "ARCH_CHIP_STM32F722VC", "STM32F722VC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722vc))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722ve, "ARCH_CHIP_STM32F722VE", "STM32F722VE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722ve))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722zc, "ARCH_CHIP_STM32F722ZC", "STM32F722ZC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722zc))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722ze, "ARCH_CHIP_STM32F722ZE", "STM32F722ZE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722ze))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722ic, "ARCH_CHIP_STM32F722IC", "STM32F722IC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722ic))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f722ie, "ARCH_CHIP_STM32F722IE", "STM32F722IE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f722ie))
                    {
                        Symbols.Stm32Stm32f722xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723rc, "ARCH_CHIP_STM32F723RC", "STM32F723RC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723rc))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigR.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723re, "ARCH_CHIP_STM32F723RE", "STM32F723RE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723re))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigR.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723vc, "ARCH_CHIP_STM32F723VC", "STM32F723VC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723vc))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723ve, "ARCH_CHIP_STM32F723VE", "STM32F723VE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723ve))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723zc, "ARCH_CHIP_STM32F723ZC", "STM32F723ZC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723zc))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723ze, "ARCH_CHIP_STM32F723ZE", "STM32F723ZE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723ze))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723ic, "ARCH_CHIP_STM32F723IC", "STM32F723IC")
                        .Help("STM32 F7 Cortex M7, 256 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723ic))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f723ie, "ARCH_CHIP_STM32F723IE", "STM32F723IE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 256K (176+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f723ie))
                    {
                        Symbols.Stm32Stm32f723xx.Value = true;
                        Symbols.Stm32HaveInternalUlpi.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745vg, "ARCH_CHIP_STM32F745VG", "STM32F745VG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745vg))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745ve, "ARCH_CHIP_STM32F745VE", "STM32F745VE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745ve))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745ig, "ARCH_CHIP_STM32F745IG", "STM32F745IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745ig))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745ie, "ARCH_CHIP_STM32F745IE", "STM32F745IE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745ie))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745ze, "ARCH_CHIP_STM32F745ZE", "STM32F745ZE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745ze))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f745zg, "ARCH_CHIP_STM32F745ZG", "STM32F745ZG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f745zg))
                    {
                        Symbols.Stm32Stm32f745xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746bg, "ARCH_CHIP_STM32F746BG", "STM32F746BG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746bg))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746vg, "ARCH_CHIP_STM32F746VG", "STM32F746VG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746vg))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ve, "ARCH_CHIP_STM32F746VE", "STM32F746VE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ve))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746be, "ARCH_CHIP_STM32F746BE", "STM32F746BE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746be))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746zg, "ARCH_CHIP_STM32F746ZG", "STM32F746ZG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746zg))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ie, "ARCH_CHIP_STM32F746IE", "STM32F746IE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ie))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ng, "ARCH_CHIP_STM32F746NG", "STM32F746NG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ng))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ne, "ARCH_CHIP_STM32F746NE", "STM32F746NE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ne))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ze, "ARCH_CHIP_STM32F746ZE", "STM32F746ZE")
                        .Help("STM32 F7 Cortex M7, 512 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ze))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f746ig, "ARCH_CHIP_STM32F746IG", "STM32F746IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f746ig))
                    {
                        Symbols.Stm32Stm32f746xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f756ng, "ARCH_CHIP_STM32F756NG", "STM32F756NG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f756ng))
                    {
                        Symbols.Stm32Stm32f756xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f756bg, "ARCH_CHIP_STM32F756BG", "STM32F756BG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f756bg))
                    {
                        Symbols.Stm32Stm32f756xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f756ig, "ARCH_CHIP_STM32F756IG", "STM32F756IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f756ig))
                    {
                        Symbols.Stm32Stm32f756xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f756vg, "ARCH_CHIP_STM32F756VG", "STM32F756VG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f756vg))
                    {
                        Symbols.Stm32Stm32f756xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f756zg, "ARCH_CHIP_STM32F756ZG", "STM32F756ZG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 320K (240+16+64) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f756zg))
                    {
                        Symbols.Stm32Stm32f756xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765ni, "ARCH_CHIP_STM32F765NI", "STM32F765NI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765ni))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765vi, "ARCH_CHIP_STM32F765VI", "STM32F765VI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765vi))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765vg, "ARCH_CHIP_STM32F765VG", "STM32F765VG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765vg))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765bi, "ARCH_CHIP_STM32F765BI", "STM32F765BI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765bi))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765ng, "ARCH_CHIP_STM32F765NG", "STM32F765NG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765ng))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765zg, "ARCH_CHIP_STM32F765ZG", "STM32F765ZG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765zg))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765zi, "ARCH_CHIP_STM32F765ZI", "STM32F765ZI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765zi))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765ig, "ARCH_CHIP_STM32F765IG", "STM32F765IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765ig))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765bg, "ARCH_CHIP_STM32F765BG", "STM32F765BG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765bg))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f765ii, "ARCH_CHIP_STM32F765II", "STM32F765II")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f765ii))
                    {
                        Symbols.Stm32Stm32f765xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767ng, "ARCH_CHIP_STM32F767NG", "STM32F767NG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767ng))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767ig, "ARCH_CHIP_STM32F767IG", "STM32F767IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767ig))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767vg, "ARCH_CHIP_STM32F767VG", "STM32F767VG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767vg))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767zg, "ARCH_CHIP_STM32F767ZG", "STM32F767ZG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767zg))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767ni, "ARCH_CHIP_STM32F767NI", "STM32F767NI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767ni))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767vi, "ARCH_CHIP_STM32F767VI", "STM32F767VI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767vi))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767bg, "ARCH_CHIP_STM32F767BG", "STM32F767BG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767bg))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767zi, "ARCH_CHIP_STM32F767ZI", "STM32F767ZI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767zi))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f767ii, "ARCH_CHIP_STM32F767II", "STM32F767II")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f767ii))
                    {
                        Symbols.Stm32Stm32f767xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769bi, "ARCH_CHIP_STM32F769BI", "STM32F769BI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769bi))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769ii, "ARCH_CHIP_STM32F769II", "STM32F769II")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769ii))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769bg, "ARCH_CHIP_STM32F769BG", "STM32F769BG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769bg))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769ni, "ARCH_CHIP_STM32F769NI", "STM32F769NI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769ni))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769ai, "ARCH_CHIP_STM32F769AI", "STM32F769AI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769ai))
                    {
                        Symbols.Stm32Stm32f769ax.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigA.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769ng, "ARCH_CHIP_STM32F769NG", "STM32F769NG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769ng))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f769ig, "ARCH_CHIP_STM32F769IG", "STM32F769IG")
                        .Help("STM32 F7 Cortex M7, 1024 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f769ig))
                    {
                        Symbols.Stm32Stm32f769xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f777zi, "ARCH_CHIP_STM32F777ZI", "STM32F777ZI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f777zi))
                    {
                        Symbols.Stm32Stm32f777xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f777vi, "ARCH_CHIP_STM32F777VI", "STM32F777VI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f777vi))
                    {
                        Symbols.Stm32Stm32f777xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigV.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f777ni, "ARCH_CHIP_STM32F777NI", "STM32F777NI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f777ni))
                    {
                        Symbols.Stm32Stm32f777xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f777bi, "ARCH_CHIP_STM32F777BI", "STM32F777BI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f777bi))
                    {
                        Symbols.Stm32Stm32f777xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f777ii, "ARCH_CHIP_STM32F777II", "STM32F777II")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f777ii))
                    {
                        Symbols.Stm32Stm32f777xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f778ai, "ARCH_CHIP_STM32F778AI", "STM32F778AI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f778ai))
                    {
                        Symbols.Stm32Stm32f778ax.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigA.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f779ii, "ARCH_CHIP_STM32F779II", "STM32F779II")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f779ii))
                    {
                        Symbols.Stm32Stm32f779xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigI.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f779ni, "ARCH_CHIP_STM32F779NI", "STM32F779NI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f779ni))
                    {
                        Symbols.Stm32Stm32f779xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigN.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f779bi, "ARCH_CHIP_STM32F779BI", "STM32F779BI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f779bi))
                    {
                        Symbols.Stm32Stm32f779xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigB.Value = true;
                    }

                    choice.Option(Stm32F7ChipSelection.Stm32f779ai, "ARCH_CHIP_STM32F779AI", "STM32F779AI")
                        .Help("STM32 F7 Cortex M7, 2048 FLASH, 512K (368+16+128) Kb SRAM");
                    if (choice.Is(Stm32F7ChipSelection.Stm32f779ai))
                    {
                        Symbols.Stm32Stm32f779xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32f7IoConfigA.Value = true;
                    }
                });
            }

            Stm32Stm32f72xx = this.Config<bool>("STM32_STM32F72XX")
                .Default(false);
            if (Symbols.Stm32Stm32f72xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32Stm32f73xx = this.Config<bool>("STM32_STM32F73XX")
                .Default(false);
            if (Symbols.Stm32Stm32f73xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32Stm32f74xx = this.Config<bool>("STM32_STM32F74XX")
                .Default(false);
            if (Symbols.Stm32Stm32f74xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32Stm32f75xx = this.Config<bool>("STM32_STM32F75XX")
                .Default(false);
            if (Symbols.Stm32Stm32f75xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32Stm32f76xx = this.Config<bool>("STM32_STM32F76XX")
                .Default(false);
            if (Symbols.Stm32Stm32f76xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32Stm32f77xx = this.Config<bool>("STM32_STM32F77XX")
                .Default(false);
            if (Symbols.Stm32Stm32f77xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim9.Value = true;
                Symbols.Stm32HaveTim10.Value = true;
                Symbols.Stm32HaveTim11.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
            }

            Stm32f7IoConfigR = this.Config<bool>("STM32F7_IO_CONFIG_R")
                .Default(false);

            Stm32f7IoConfigV = this.Config<bool>("STM32F7_IO_CONFIG_V")
                .Default(false);

            Stm32f7IoConfigI = this.Config<bool>("STM32F7_IO_CONFIG_I")
                .Default(false);

            Stm32f7IoConfigZ = this.Config<bool>("STM32F7_IO_CONFIG_Z")
                .Default(false);

            Stm32f7IoConfigN = this.Config<bool>("STM32F7_IO_CONFIG_N")
                .Default(false);

            Stm32f7IoConfigB = this.Config<bool>("STM32F7_IO_CONFIG_B")
                .Default(false);

            Stm32f7IoConfigA = this.Config<bool>("STM32F7_IO_CONFIG_A")
                .Default(false);

            Stm32Stm32f722xx = this.Config<bool>("STM32_STM32F722XX")
                .Default(false);
            if (Symbols.Stm32Stm32f722xx.Value)
            {
                Symbols.Stm32Stm32f72xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigR.Value)
                {
                    Symbols.Stm32HaveSpi4.Value = true;
                }
                if (!(Stm32f7IoConfigR.Value || Stm32f7IoConfigV.Value))
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                if (!Stm32f7IoConfigR.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveExternalUlpi.Value = true;
            }

            Stm32Stm32f723xx = this.Config<bool>("STM32_STM32F723XX")
                .Default(false);
            if (Symbols.Stm32Stm32f723xx.Value)
            {
                Symbols.Stm32Stm32f72xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigR.Value)
                {
                    Symbols.Stm32HaveSpi4.Value = true;
                }
                if (!(Stm32f7IoConfigR.Value || Stm32f7IoConfigV.Value))
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                if (!Stm32f7IoConfigR.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
            }

            Stm32Stm32f745xx = this.Config<bool>("STM32_STM32F745XX")
                .Default(false);
            if (Symbols.Stm32Stm32f745xx.Value)
            {
                Symbols.Stm32Stm32f74xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f746xx = this.Config<bool>("STM32_STM32F746XX")
                .Default(false);
            if (Symbols.Stm32Stm32f746xx.Value)
            {
                Symbols.Stm32Stm32f74xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
                Symbols.Stm32HaveExternalUlpi.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                Symbols.Stm32HaveSai2.Value = true;
            }

            Stm32Stm32f756xx = this.Config<bool>("STM32_STM32F756XX")
                .Default(false);
            if (Symbols.Stm32Stm32f756xx.Value)
            {
                Symbols.Stm32Stm32f75xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f765xx = this.Config<bool>("STM32_STM32F765XX")
                .Default(false);
            if (Symbols.Stm32Stm32f765xx.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f767xx = this.Config<bool>("STM32_STM32F767XX")
                .Default(false);
            if (Symbols.Stm32Stm32f767xx.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f768xx = this.Config<bool>("STM32_STM32F768XX")
                .Default(false);
            if (Symbols.Stm32Stm32f768xx.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f768ax = this.Config<bool>("STM32_STM32F768AX")
                .Default(false);
            if (Symbols.Stm32Stm32f768ax.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveSpi5.Value = true;
                Symbols.Stm32HaveSpi6.Value = true;
                Symbols.Stm32HaveSdmmc2.Value = true;
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDsihost.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f769xx = this.Config<bool>("STM32_STM32F769XX")
                .Default(false);
            if (Symbols.Stm32Stm32f769xx.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f769ax = this.Config<bool>("STM32_STM32F769AX")
                .Default(false);
            if (Symbols.Stm32Stm32f769ax.Value)
            {
                Symbols.Stm32Stm32f76xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveSpi5.Value = true;
                Symbols.Stm32HaveSpi6.Value = true;
                Symbols.Stm32HaveSdmmc2.Value = true;
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDsihost.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f777xx = this.Config<bool>("STM32_STM32F777XX")
                .Default(false);
            if (Symbols.Stm32Stm32f777xx.Value)
            {
                Symbols.Stm32Stm32f77xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f778xx = this.Config<bool>("STM32_STM32F778XX")
                .Default(false);
            if (Symbols.Stm32Stm32f778xx.Value)
            {
                Symbols.Stm32Stm32f77xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDsihost.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f778ax = this.Config<bool>("STM32_STM32F778AX")
                .Default(false);
            if (Symbols.Stm32Stm32f778ax.Value)
            {
                Symbols.Stm32Stm32f77xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveSpi5.Value = true;
                Symbols.Stm32HaveSpi6.Value = true;
                Symbols.Stm32HaveSdmmc2.Value = true;
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDsihost.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f779xx = this.Config<bool>("STM32_STM32F779XX")
                .Default(false);
            if (Symbols.Stm32Stm32f779xx.Value)
            {
                Symbols.Stm32Stm32f77xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveEthrnet.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }

            Stm32Stm32f779ax = this.Config<bool>("STM32_STM32F779AX")
                .Default(false);
            if (Symbols.Stm32Stm32f779ax.Value)
            {
                Symbols.Stm32Stm32f77xx.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.Stm32HaveFmc.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi5.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSpi6.Value = true;
                }
                if (!Stm32f7IoConfigV.Value)
                {
                    Symbols.Stm32HaveSdmmc2.Value = true;
                }
                Symbols.Stm32HaveCan3.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                if (!(Stm32f7IoConfigV.Value || Stm32f7IoConfigZ.Value))
                {
                    Symbols.Stm32HaveDsihost.Value = true;
                }
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveJpeg.Value = true;
                Symbols.Stm32HaveCryp.Value = true;
                Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveSpi4.Value = true;
            }
        }
    }
}
