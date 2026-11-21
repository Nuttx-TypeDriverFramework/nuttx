using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32l4;

internal sealed class Stm32l4Menu : Menu
{
    public enum Stm32L4ChipSelection { Stm32l412kb, Stm32l432kb, Stm32l432kc, Stm32l433cb, Stm32l433cc, Stm32l433rb, Stm32l433rc, Stm32l433vc, Stm32l442kc, Stm32l443cc, Stm32l443rc, Stm32l443vc, Stm32l451cc, Stm32l451ce, Stm32l451rc, Stm32l451re, Stm32l451vc, Stm32l451ve, Stm32l452cc, Stm32l452ce, Stm32l452rc, Stm32l452re, Stm32l452vc, Stm32l452ve, Stm32l462ce, Stm32l462re, Stm32l462ve, Stm32l475rg, Stm32l475re, Stm32l475rc, Stm32l475vg, Stm32l475ve, Stm32l475vc, Stm32l476jg, Stm32l476je, Stm32l476rg, Stm32l476re, Stm32l486rg, Stm32l486jg, Stm32l486vg, Stm32l486qg, Stm32l486zg, Stm32l496re, Stm32l496rg, Stm32l496ve, Stm32l496vg, Stm32l496ze, Stm32l496zg, Stm32l496ag, Stm32l4a6rg, Stm32l4a6vg, Stm32l4a6qg, Stm32l4a6zg, Stm32l4a6ag, Stm32l4r5vg, Stm32l4r5qg, Stm32l4r5zg, Stm32l4r5ag, Stm32l4r5vi, Stm32l4r5qi, Stm32l4r5zi, Stm32l4r5ai, Stm32l4r9vg, Stm32l4r9zg, Stm32l4r9ag, Stm32l4r9vi, Stm32l4r9zi, Stm32l4r9ai }
    public Config<bool> Stm32L4Peripherals { get; private set; } = null!;
    public Choice<Stm32L4ChipSelection> SelectedStm32L4ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4x1 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4x2 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4x3 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4x5 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4x6 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4xr { get; private set; } = null!;
    public Config<bool> Stm32Stm32l412xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l422xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l431xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l432xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l433xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l442xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l443xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l451xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l452xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l462xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l471xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l475xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l476xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l486xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l496xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4a6xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4r5xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4s5xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4r7xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4s7xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4r9xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32l4s9xx { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigK { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigT { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigC { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigR { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigJ { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigM { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigV { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigQ { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigZ { get; private set; } = null!;
    public Config<bool> Stm32l4IoConfigA { get; private set; } = null!;

    internal Stm32l4Menu()
    {
        if (Symbols.ArchChipStm32l4.Value)
        {
            this.Comment("STM32L4 Configuration Options");

            Stm32L4Peripherals = this.Config<bool>("STM32_L4_PERIPHERALS")
                .Default(static () => Symbols.ArchChipStm32l4.Value);
            if (Symbols.Stm32L4Peripherals.Value)
            {
                Symbols.Stm32HaveDac1.Value = true;
                Symbols.Stm32HaveDma1.Value = true;
                Symbols.Stm32HaveDma2.Value = true;
                Symbols.Stm32HaveI2c1.Value = true;
                if (!(Symbols.Stm32Stm32l432xx.Value || Symbols.Stm32Stm32l442xx.Value))
                {
                    Symbols.Stm32HaveI2c2.Value = true;
                }
                Symbols.Stm32HaveI2c3.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveRng.Value = true;
                Symbols.Stm32HaveRtcSubseconds.Value = true;
                Symbols.Stm32HaveRtcMagic.Value = true;
                Symbols.Stm32HaveRtc.Value = true;
                Symbols.Stm32HaveCrc.Value = true;
                Symbols.Stm32HavePwr.Value = true;
                Symbols.Stm32HaveBkpsram.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                if (!(Symbols.Stm32Stm32l432xx.Value || Symbols.Stm32Stm32l442xx.Value))
                {
                    Symbols.Stm32HaveSpi2.Value = true;
                }
                Symbols.Stm32HaveSpi3.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveTsc.Value = true;
                Symbols.Stm32HaveSwpmi.Value = true;
                Symbols.Stm32HaveFirewall.Value = true;
                Symbols.Stm32HaveLptimChannel.Value = true;
                Symbols.Stm32HaveTimAdcChannel.Value = true;
                Symbols.Stm32HaveAdcL4.Value = true;
                Symbols.Stm32HaveDacLlOps.Value = true;
                Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            }

            if (Symbols.ArchChipStm32l4.Value)
            {
                SelectedStm32L4ChipSelection = this.Choice<Stm32L4ChipSelection>(choice =>
                {
                    choice.Prompt("STM32 L4 Chip Selection");
                    choice.Default(Stm32L4ChipSelection.Stm32l476rg);

                    choice.Option(Stm32L4ChipSelection.Stm32l412kb, "ARCH_CHIP_STM32L412KB", "STM32L412KB")
                        .Help("STM32 L4 Cortex M4, 128 Kb FLASH, 40 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l412kb))
                    {
                        Symbols.Stm32Stm32l412xx.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                        Symbols.Stm32l4IoConfigK.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l432kb, "ARCH_CHIP_STM32L432KB", "STM32L432KB")
                        .Help("STM32 L4 Cortex M4, 128 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l432kb))
                    {
                        Symbols.Stm32Stm32l432xx.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                        Symbols.Stm32l4IoConfigK.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l432kc, "ARCH_CHIP_STM32L432KC", "STM32L432KC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l432kc))
                    {
                        Symbols.Stm32Stm32l432xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigK.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l433cb, "ARCH_CHIP_STM32L433CB", "STM32L433CB")
                        .Help("STM32 L4 Cortex M4, 128 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l433cb))
                    {
                        Symbols.Stm32Stm32l433xx.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l433cc, "ARCH_CHIP_STM32L433CC", "STM32L433CC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l433cc))
                    {
                        Symbols.Stm32Stm32l433xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l433rb, "ARCH_CHIP_STM32L433RB", "STM32L433RB")
                        .Help("STM32 L4 Cortex M4, 128 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l433rb))
                    {
                        Symbols.Stm32Stm32l433xx.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l433rc, "ARCH_CHIP_STM32L433RC", "STM32L433RC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l433rc))
                    {
                        Symbols.Stm32Stm32l433xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l433vc, "ARCH_CHIP_STM32L433VC", "STM32L433VC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l433vc))
                    {
                        Symbols.Stm32Stm32l433xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l442kc, "ARCH_CHIP_STM32L442KC", "STM32L442KC")
                        .Help("STM32 L4 Cortex M4, AES, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l442kc))
                    {
                        Symbols.Stm32Stm32l442xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigK.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l443cc, "ARCH_CHIP_STM32L443CC", "STM32L443CC")
                        .Help("STM32 L4 Cortex M4, AES, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l443cc))
                    {
                        Symbols.Stm32Stm32l443xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l443rc, "ARCH_CHIP_STM32L443RC", "STM32L443RC")
                        .Help("STM32 L4 Cortex M4, AES, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l443rc))
                    {
                        Symbols.Stm32Stm32l443xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l443vc, "ARCH_CHIP_STM32L443VC", "STM32L443VC")
                        .Help("STM32 L4 Cortex M4, AES, 256 Kb FLASH, 64 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l443vc))
                    {
                        Symbols.Stm32Stm32l443xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451cc, "ARCH_CHIP_STM32L451CC", "STM32L451CC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451cc))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451ce, "ARCH_CHIP_STM32L451CE", "STM32L451CE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451ce))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451rc, "ARCH_CHIP_STM32L451RC", "STM32L451RC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451rc))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451re, "ARCH_CHIP_STM32L451RE", "STM32L451RE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451re))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451vc, "ARCH_CHIP_STM32L451VC", "STM32L451VC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451vc))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l451ve, "ARCH_CHIP_STM32L451VE", "STM32L451VE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l451ve))
                    {
                        Symbols.Stm32Stm32l451xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452cc, "ARCH_CHIP_STM32L452CC", "STM32L452CC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452cc))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452ce, "ARCH_CHIP_STM32L452CE", "STM32L452CE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452ce))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452rc, "ARCH_CHIP_STM32L452RC", "STM32L452RC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452rc))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452re, "ARCH_CHIP_STM32L452RE", "STM32L452RE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452re))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452vc, "ARCH_CHIP_STM32L452VC", "STM32L452VC")
                        .Help("STM32 L4 Cortex M4, 256 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452vc))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l452ve, "ARCH_CHIP_STM32L452VE", "STM32L452VE")
                        .Help("STM32 L4 Cortex M4, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l452ve))
                    {
                        Symbols.Stm32Stm32l452xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l462ce, "ARCH_CHIP_STM32L462CE", "STM32L462CE")
                        .Help("STM32 L4 Cortex M4, USB FS, AES, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l462ce))
                    {
                        Symbols.Stm32Stm32l462xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigC.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l462re, "ARCH_CHIP_STM32L462RE", "STM32L462RE")
                        .Help("STM32 L4 Cortex M4, USB FS, AES, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l462re))
                    {
                        Symbols.Stm32Stm32l462xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l462ve, "ARCH_CHIP_STM32L462VE", "STM32L462VE")
                        .Help("STM32 L4 Cortex M4, USB FS, AES, 512 Kb FLASH, 128+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l462ve))
                    {
                        Symbols.Stm32Stm32l462xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475rg, "ARCH_CHIP_STM32L475RG", "STM32L475RG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 96+32 Kb SRAM, LQFP100");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475rg))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475re, "ARCH_CHIP_STM32L475RE", "STM32L475RE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 96+32 Kb SRAM, LQFP100");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475re))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475rc, "ARCH_CHIP_STM32L475RC", "STM32L475RC")
                        .Help("STM32 L4 Cortex M4, 256Kb FLASH, 96+32 Kb SRAM, LQFP100");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475rc))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475vg, "ARCH_CHIP_STM32L475VG", "STM32L475VG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 96+32 Kb SRAM, LQFP64");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475vg))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475ve, "ARCH_CHIP_STM32L475VE", "STM32L475VE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 96+32 Kb SRAM, LQFP64");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475ve))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l475vc, "ARCH_CHIP_STM32L475VC", "STM32L475VC")
                        .Help("STM32 L4 Cortex M4, 256Kb FLASH, 96+32 Kb SRAM, LQFP64");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l475vc))
                    {
                        Symbols.Stm32Stm32l475xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l476jg, "ARCH_CHIP_STM32L476JG", "STM32L476JG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l476jg))
                    {
                        Symbols.Stm32Stm32l476xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigJ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l476je, "ARCH_CHIP_STM32L476JE", "STM32L476JE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l476je))
                    {
                        Symbols.Stm32Stm32l476xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigJ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l476rg, "ARCH_CHIP_STM32L476RG", "STM32L476RG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l476rg))
                    {
                        Symbols.Stm32Stm32l476xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l476re, "ARCH_CHIP_STM32L476RE", "STM32L476RE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l476re))
                    {
                        Symbols.Stm32Stm32l476xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l486rg, "ARCH_CHIP_STM32L486RG", "STM32L486RG")
                        .Help("STM32 L4 Cortex M4, AES, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l486rg))
                    {
                        Symbols.Stm32Stm32l486xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l486jg, "ARCH_CHIP_STM32L486JG", "STM32L486JG")
                        .Help("STM32 L4 Cortex M4, AES, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l486jg))
                    {
                        Symbols.Stm32Stm32l486xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigJ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l486vg, "ARCH_CHIP_STM32L486VG", "STM32L486VG")
                        .Help("STM32 L4 Cortex M4, AES, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l486vg))
                    {
                        Symbols.Stm32Stm32l486xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l486qg, "ARCH_CHIP_STM32L486QG", "STM32L486QG")
                        .Help("STM32 L4 Cortex M4, AES, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l486qg))
                    {
                        Symbols.Stm32Stm32l486xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigQ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l486zg, "ARCH_CHIP_STM32L486ZG", "STM32L486ZG")
                        .Help("STM32 L4 Cortex M4, AES, 1024Kb FLASH, 96+32 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l486zg))
                    {
                        Symbols.Stm32Stm32l486xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496re, "ARCH_CHIP_STM32L496RE", "STM32L496RE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496re))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496rg, "ARCH_CHIP_STM32L496RG", "STM32L496RG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496rg))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496ve, "ARCH_CHIP_STM32L496VE", "STM32L496VE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496ve))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496vg, "ARCH_CHIP_STM32L496VG", "STM32L496VG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496vg))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496ze, "ARCH_CHIP_STM32L496ZE", "STM32L496ZE")
                        .Help("STM32 L4 Cortex M4, 512Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496ze))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496zg, "ARCH_CHIP_STM32L496ZG", "STM32L496ZG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496zg))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l496ag, "ARCH_CHIP_STM32L496AG", "STM32L496AG")
                        .Help("STM32 L4 Cortex M4, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l496ag))
                    {
                        Symbols.Stm32Stm32l496xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4a6rg, "ARCH_CHIP_STM32L4A6RG", "STM32L4A6RG")
                        .Help("STM32 L4 Cortex M4, AES, HASH, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4a6rg))
                    {
                        Symbols.Stm32Stm32l4a6xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigR.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4a6vg, "ARCH_CHIP_STM32L4A6VG", "STM32L4A6VG")
                        .Help("STM32 L4 Cortex M4, AES, HASH, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4a6vg))
                    {
                        Symbols.Stm32Stm32l4a6xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4a6qg, "ARCH_CHIP_STM32L4A6QG", "STM32L4A6QG")
                        .Help("STM32 L4 Cortex M4, AES, HASH, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4a6qg))
                    {
                        Symbols.Stm32Stm32l4a6xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigQ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4a6zg, "ARCH_CHIP_STM32L4A6ZG", "STM32L4A6ZG")
                        .Help("STM32 L4 Cortex M4, AES, HASH, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4a6zg))
                    {
                        Symbols.Stm32Stm32l4a6xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4a6ag, "ARCH_CHIP_STM32L4A6AG", "STM32L4A6AG")
                        .Help("STM32 L4 Cortex M4, AES, HASH, 1024Kb FLASH, 320 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4a6ag))
                    {
                        Symbols.Stm32Stm32l4a6xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5vg, "ARCH_CHIP_STM32L4R5VG", "STM32L4R5VG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5vg))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5qg, "ARCH_CHIP_STM32L4R5QG", "STM32L4R5QG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5qg))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigQ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5zg, "ARCH_CHIP_STM32L4R5ZG", "STM32L4R5ZG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5zg))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5ag, "ARCH_CHIP_STM32L4R5AG", "STM32L4R5AG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5ag))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5vi, "ARCH_CHIP_STM32L4R5VI", "STM32L4R5VI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5vi))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5qi, "ARCH_CHIP_STM32L4R5QI", "STM32L4R5QI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5qi))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigQ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5zi, "ARCH_CHIP_STM32L4R5ZI", "STM32L4R5ZI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5zi))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r5ai, "ARCH_CHIP_STM32L4R5AI", "STM32L4R5AI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r5ai))
                    {
                        Symbols.Stm32Stm32l4r5xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9vg, "ARCH_CHIP_STM32L4R9VG", "STM32L4R9VG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9vg))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9zg, "ARCH_CHIP_STM32L4R9ZG", "STM32L4R9ZG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9zg))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9ag, "ARCH_CHIP_STM32L4R9AG", "STM32L4R9AG")
                        .Help("STM32 L4+ Cortex M4, 1024Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9ag))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigG.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9vi, "ARCH_CHIP_STM32L4R9VI", "STM32L4R9VI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9vi))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigV.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9zi, "ARCH_CHIP_STM32L4R9ZI", "STM32L4R9ZI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9zi))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigZ.Value = true;
                    }

                    choice.Option(Stm32L4ChipSelection.Stm32l4r9ai, "ARCH_CHIP_STM32L4R9AI", "STM32L4R9AI")
                        .Help("STM32 L4+ Cortex M4, 2048Kb FLASH, 640 Kb SRAM");
                    if (choice.Is(Stm32L4ChipSelection.Stm32l4r9ai))
                    {
                        Symbols.Stm32Stm32l4r9xx.Value = true;
                        Symbols.Stm32FlashConfigI.Value = true;
                        Symbols.Stm32l4IoConfigA.Value = true;
                    }
                });
            }

            Stm32Stm32l4x1 = this.Config<bool>("STM32_STM32L4X1")
                .Default(false);
            if (Symbols.Stm32Stm32l4x1.Value)
            {
                Symbols.Stm32Stm32l4x3.Value = true;
            }

            Stm32Stm32l4x2 = this.Config<bool>("STM32_STM32L4X2")
                .Default(false);
            if (Symbols.Stm32Stm32l4x2.Value)
            {
                Symbols.Stm32Stm32l4x3.Value = true;
                Symbols.Stm32HaveUsbfs.Value = true;
            }

            Stm32Stm32l4x3 = this.Config<bool>("STM32_STM32L4X3")
                .Default(false);
            if (Symbols.Stm32Stm32l4x3.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                if (!(Symbols.Stm32Stm32l432xx.Value || Symbols.Stm32Stm32l442xx.Value))
                {
                    Symbols.Stm32HaveUsart3.Value = true;
                }
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveLptim2.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                if (!(Stm32Stm32l4x1.Value || Stm32Stm32l4x2.Value))
                {
                    Symbols.Stm32HaveLcd.Value = true;
                }
                Symbols.Stm32HaveHsi48.Value = true;
            }

            Stm32Stm32l4x5 = this.Config<bool>("STM32_STM32L4X5")
                .Default(false);
            if (Symbols.Stm32Stm32l4x5.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveAdc2.Value = true;
                Symbols.Stm32HaveAdc3.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveFsmc.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveLptim2.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                Symbols.Stm32HaveSai2.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveOtgfs.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveQspi.Value = true;
            }

            Stm32Stm32l4x6 = this.Config<bool>("STM32_STM32L4X6")
                .Default(false);
            if (Symbols.Stm32Stm32l4x6.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveAdc2.Value = true;
                Symbols.Stm32HaveAdc3.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveFsmc.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveLptim2.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                Symbols.Stm32HaveSai2.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveOtgfs.Value = true;
                Symbols.Stm32HaveLcd.Value = true;
                Symbols.Stm32HaveQspi.Value = true;
            }

            Stm32Stm32l4xr = this.Config<bool>("STM32_STM32L4XR")
                .Default(false);
            if (Symbols.Stm32Stm32l4xr.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveLpuart1.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveFsmc.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveTim4.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim8.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                Symbols.Stm32HaveLptim1.Value = true;
                Symbols.Stm32HaveLptim2.Value = true;
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveSai1.Value = true;
                Symbols.Stm32HaveSai2.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveOtgfs.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveHsi48.Value = true;
                Symbols.Stm32HaveDmamux.Value = true;
            }

            Stm32Stm32l412xx = this.Config<bool>("STM32_STM32L412XX")
                .Default(false);
            if (Symbols.Stm32Stm32l412xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveAdc2.Value = true;
            }

            Stm32Stm32l422xx = this.Config<bool>("STM32_STM32L422XX")
                .Default(false);
            if (Symbols.Stm32Stm32l422xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveAdc2.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l431xx = this.Config<bool>("STM32_STM32L431XX")
                .Default(false);
            if (Symbols.Stm32Stm32l431xx.Value)
            {
                Symbols.Stm32Stm32l4x1.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                if (Symbols.Stm32l4IoConfigV.Value || Symbols.Stm32l4IoConfigR.Value)
                {
                    Symbols.Stm32HaveSdmmc1.Value = true;
                }
            }

            Stm32Stm32l432xx = this.Config<bool>("STM32_STM32L432XX")
                .Default(false);
            if (Symbols.Stm32Stm32l432xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
            }

            Stm32Stm32l433xx = this.Config<bool>("STM32_STM32L433XX")
                .Default(false);
            if (Symbols.Stm32Stm32l433xx.Value)
            {
                Symbols.Stm32Stm32l4x3.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
            }

            Stm32Stm32l442xx = this.Config<bool>("STM32_STM32L442XX")
                .Default(false);
            if (Symbols.Stm32Stm32l442xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l443xx = this.Config<bool>("STM32_STM32L443XX")
                .Default(false);
            if (Symbols.Stm32Stm32l443xx.Value)
            {
                Symbols.Stm32Stm32l4x3.Value = true;
                Symbols.Stm32HaveDac2.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l451xx = this.Config<bool>("STM32_STM32L451XX")
                .Default(false);
            if (Symbols.Stm32Stm32l451xx.Value)
            {
                Symbols.Stm32Stm32l4x1.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                if (!Symbols.Stm32l4IoConfigC.Value)
                {
                    Symbols.Stm32HaveSdmmc1.Value = true;
                }
                Symbols.Stm32HaveDfsdm1.Value = true;
            }

            Stm32Stm32l452xx = this.Config<bool>("STM32_STM32L452XX")
                .Default(false);
            if (Symbols.Stm32Stm32l452xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
            }

            Stm32Stm32l462xx = this.Config<bool>("STM32_STM32L462XX")
                .Default(false);
            if (Symbols.Stm32Stm32l462xx.Value)
            {
                Symbols.Stm32Stm32l4x2.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveTim3.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveSdmmc1.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l471xx = this.Config<bool>("STM32_STM32L471XX")
                .Default(false);
            if (Symbols.Stm32Stm32l471xx.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim2.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
            }

            Stm32Stm32l475xx = this.Config<bool>("STM32_STM32L475XX")
                .Default(false);
            if (Symbols.Stm32Stm32l475xx.Value)
            {
                Symbols.Stm32Stm32l4x5.Value = true;
            }

            Stm32Stm32l476xx = this.Config<bool>("STM32_STM32L476XX")
                .Default(false);
            if (Symbols.Stm32Stm32l476xx.Value)
            {
                Symbols.Stm32Stm32l4x6.Value = true;
            }

            Stm32Stm32l486xx = this.Config<bool>("STM32_STM32L486XX")
                .Default(false);
            if (Symbols.Stm32Stm32l486xx.Value)
            {
                Symbols.Stm32Stm32l4x6.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l496xx = this.Config<bool>("STM32_STM32L496XX")
                .Default(false);
            if (Symbols.Stm32Stm32l496xx.Value)
            {
                Symbols.Stm32Stm32l4x6.Value = true;
                Symbols.Stm32Adc2HaveOutputDfsdm.Value = true;
                Symbols.Stm32Adc3HaveOutputDfsdm.Value = true;
                Symbols.Stm32HaveI2c4.Value = true;
                Symbols.Stm32HaveCan2.Value = true;
                Symbols.Stm32HaveDcmi.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveDfsdm1.Value = true;
                Symbols.Stm32HaveHsi48.Value = true;
            }

            Stm32Stm32l4a6xx = this.Config<bool>("STM32_STM32L4A6XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4a6xx.Value)
            {
                Symbols.Stm32Stm32l496xx.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l4r5xx = this.Config<bool>("STM32_STM32L4R5XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4r5xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
            }

            Stm32Stm32l4s5xx = this.Config<bool>("STM32_STM32L4S5XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4s5xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l4r7xx = this.Config<bool>("STM32_STM32L4R7XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4r7xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
            }

            Stm32Stm32l4s7xx = this.Config<bool>("STM32_STM32L4S7XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4s7xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32Stm32l4r9xx = this.Config<bool>("STM32_STM32L4R9XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4r9xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
            }

            Stm32Stm32l4s9xx = this.Config<bool>("STM32_STM32L4S9XX")
                .Default(false);
            if (Symbols.Stm32Stm32l4s9xx.Value)
            {
                Symbols.Stm32Stm32l4xr.Value = true;
                Symbols.Stm32HaveDma2d.Value = true;
                Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
                Symbols.Stm32HaveLtdc.Value = true;
                Symbols.Stm32HaveAes.Value = true;
                Symbols.Stm32HaveHash.Value = true;
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }

            Stm32l4IoConfigK = this.Config<bool>("STM32L4_IO_CONFIG_K")
                .Default(false);

            Stm32l4IoConfigT = this.Config<bool>("STM32L4_IO_CONFIG_T")
                .Default(false);

            Stm32l4IoConfigC = this.Config<bool>("STM32L4_IO_CONFIG_C")
                .Default(false);

            Stm32l4IoConfigR = this.Config<bool>("STM32L4_IO_CONFIG_R")
                .Default(false);

            Stm32l4IoConfigJ = this.Config<bool>("STM32L4_IO_CONFIG_J")
                .Default(false);

            Stm32l4IoConfigM = this.Config<bool>("STM32L4_IO_CONFIG_M")
                .Default(false);

            Stm32l4IoConfigV = this.Config<bool>("STM32L4_IO_CONFIG_V")
                .Default(false);

            Stm32l4IoConfigQ = this.Config<bool>("STM32L4_IO_CONFIG_Q")
                .Default(false);

            Stm32l4IoConfigZ = this.Config<bool>("STM32L4_IO_CONFIG_Z")
                .Default(false);

            Stm32l4IoConfigA = this.Config<bool>("STM32L4_IO_CONFIG_A")
                .Default(false);

            this.Comment("STM32L4 SRAM2 and SRAM3 Options");
        }
    }
}
