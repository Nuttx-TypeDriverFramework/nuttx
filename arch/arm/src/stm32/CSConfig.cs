using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32;

internal sealed class Stm32Menu : Menu
{
    public enum Stm32ChipSelection { Stm32l151c6, Stm32l151c8, Stm32l151cb, Stm32l151r6, Stm32l151r8, Stm32l151rb, Stm32l151v6, Stm32l151v8, Stm32l151vb, Stm32l152c6, Stm32l152c8, Stm32l152cb, Stm32l152r6, Stm32l152r8, Stm32l152rb, Stm32l152v6, Stm32l152v8, Stm32l152vb, Stm32l152cc, Stm32l152rc, Stm32l152vc, Stm32l151re, Stm32l152re, Stm32l151ve, Stm32l152ve, Stm32l151qe, Stm32l152qe, Stm32l151ze, Stm32l152ze, Stm32l162zd, Stm32l162ve, Stm32f100c8, Stm32f100cb, Stm32f100r8, Stm32f100rb, Stm32f100rc, Stm32f100rd, Stm32f100re, Stm32f100v8, Stm32f100vb, Stm32f100vc, Stm32f100vd, Stm32f100ve, Stm32f102cb, Stm32f103t8, Stm32f103tb, Stm32f103c4, Stm32f103c8, Stm32f103cb, Stm32f103r8, Stm32f103rb, Stm32f103rc, Stm32f103rd, Stm32f103re, Stm32f103rg, Stm32f103v8, Stm32f103vb, Stm32f103vc, Stm32f103ve, Stm32f103ze, Stm32f105vb, Stm32f105rb, Stm32f107vc, Stm32f205rg, Stm32f207vc, Stm32f207ve, Stm32f207vf, Stm32f207vg, Stm32f207ic, Stm32f207ie, Stm32f207if, Stm32f207ig, Stm32f207zc, Stm32f207ze, Stm32f207zf, Stm32f207zg, Stm32f302k6, Stm32f302k8, Stm32f302c6, Stm32f302c8, Stm32f302r6, Stm32f302r8, Stm32f302cb, Stm32f302cc, Stm32f302rb, Stm32f302rc, Stm32f302vb, Stm32f302vc, Stm32f303k6, Stm32f303k8, Stm32f303c6, Stm32f303c8, Stm32f303cb, Stm32f303cc, Stm32f303rb, Stm32f303rc, Stm32f303rd, Stm32f303re, Stm32f303vb, Stm32f303vc, Stm32f303vd, Stm32f303ve, Stm32f303zd, Stm32f303ze, Stm32f334k4, Stm32f334k6, Stm32f334k8, Stm32f334c4, Stm32f334c6, Stm32f334c8, Stm32f334r4, Stm32f334r6, Stm32f334r8, Stm32f372c8, Stm32f372r8, Stm32f372v8, Stm32f372cb, Stm32f372rb, Stm32f372vb, Stm32f372cc, Stm32f372rc, Stm32f372vc, Stm32f373c8, Stm32f373r8, Stm32f373v8, Stm32f373cb, Stm32f373rb, Stm32f373vb, Stm32f373cc, Stm32f373rc, Stm32f373vc, Stm32f401cb, Stm32f401rb, Stm32f401vb, Stm32f401cc, Stm32f401rc, Stm32f401vc, Stm32f401cd, Stm32f401rd, Stm32f401vd, Stm32f401ce, Stm32f401re, Stm32f401ve, Stm32f410rb, Stm32f411ce, Stm32f411re, Stm32f411ve, Stm32f412ce, Stm32f412zg, Stm32f405rg, Stm32f405vg, Stm32f405zg, Stm32f407ve, Stm32f407vg, Stm32f407ze, Stm32f407zg, Stm32f407ie, Stm32f407ig, Stm32f427v, Stm32f427z, Stm32f427i, Stm32f429v, Stm32f429z, Stm32f429i, Stm32f429b, Stm32f429n, Stm32f446m, Stm32f446r, Stm32f446v, Stm32f446z, Stm32f469a, Stm32f469i, Stm32f469b, Stm32f469n, Stm32g431k, Stm32g431c, Stm32g431r, Stm32g431m, Stm32g431v, Stm32g474c, Stm32g474m, Stm32g474r, Stm32g474q, Stm32g474v }
    public enum Can1AlternatePinMappings { NoRemap, Remap1, Remap2 }
    public enum Tim1AlternatePinMappings { NoRemap, FullRemap, PartialRemap }
    public enum Tim2AlternatePinMappings { NoRemap, FullRemap, PartialRemap1, PartialRemap2 }
    public enum Tim3AlternatePinMappings { NoRemap, FullRemap, PartialRemap }
    public enum Usart3AlternatePinMappings { NoRemap, FullRemap, PartialRemap }
    public Config<bool> Stm32CommonPeripherals { get; private set; } = null!;
    public Choice<Stm32ChipSelection> SelectedStm32ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigDefault { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigZ { get; private set; } = null!;
    public Config<bool> Stm32Stm32l15xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f10xx { get; private set; } = null!;
    public Config<bool> Stm32Connectivityline { get; private set; } = null!;
    public Config<bool> Stm32Performanceline { get; private set; } = null!;
    public Config<bool> Stm32Usbaccessline { get; private set; } = null!;
    public Config<bool> Stm32Mediumplusdensity { get; private set; } = null!;
    public Config<bool> Stm32Highdensity { get; private set; } = null!;
    public Config<bool> Stm32Mediumdensity { get; private set; } = null!;
    public Config<bool> Stm32Lowdensity { get; private set; } = null!;
    public Config<bool> Stm32Stm32f20xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f205 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f207 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f30xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f302 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f303 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f33xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f37xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32f4xxx { get; private set; } = null!;
    public Config<bool> Stm32STM32F401xBC { get; private set; } = null!;
    public Config<bool> Stm32STM32F401xDE { get; private set; } = null!;
    public Config<bool> Stm32Stm32f401 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f410 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f411 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f412 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f405 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f407 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f427 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f429 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f446 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f469 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxx { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4Cat2 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4Cat3 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4Cat4 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxk { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxc { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxr { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxm { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxv { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxp { get; private set; } = null!;
    public Config<bool> Stm32Stm32g4xxq { get; private set; } = null!;
    public Config<bool> Stm32Stm32g43xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32g431k { get; private set; } = null!;
    public Config<bool> Stm32Stm32g431c { get; private set; } = null!;
    public Config<bool> Stm32Stm32g431r { get; private set; } = null!;
    public Config<bool> Stm32Stm32g431m { get; private set; } = null!;
    public Config<bool> Stm32Stm32g431v { get; private set; } = null!;
    public Config<bool> Stm32Stm32g47xx { get; private set; } = null!;
    public Config<bool> Stm32Stm32g474c { get; private set; } = null!;
    public Config<bool> Stm32Stm32g474m { get; private set; } = null!;
    public Config<bool> Stm32Stm32g474r { get; private set; } = null!;
    public Config<bool> Stm32Stm32g474q { get; private set; } = null!;
    public Config<bool> Stm32Stm32g474v { get; private set; } = null!;
    public Config<bool> Stm32Valueline { get; private set; } = null!;
    public Choice<Can1AlternatePinMappings> SelectedCan1AlternatePinMappings { get; private set; } = null!;
    public Config<bool> Stm32Can2Remap { get; private set; } = null!;
    public Config<bool> Stm32CecRemap { get; private set; } = null!;
    public Config<bool> Stm32EthRemap { get; private set; } = null!;
    public Config<bool> Stm32I2c1Remap { get; private set; } = null!;
    public Config<bool> Stm32Spi1Remap { get; private set; } = null!;
    public Config<bool> Stm32Spi3Remap { get; private set; } = null!;
    public Config<bool> Stm32I2s3Remap { get; private set; } = null!;
    public Choice<Tim1AlternatePinMappings> SelectedTim1AlternatePinMappings { get; private set; } = null!;
    public Choice<Tim2AlternatePinMappings> SelectedTim2AlternatePinMappings { get; private set; } = null!;
    public Choice<Tim3AlternatePinMappings> SelectedTim3AlternatePinMappings { get; private set; } = null!;
    public Config<bool> Stm32Tim4Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim9Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim10Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim11Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim12Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim13Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim14Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim15Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim16Remap { get; private set; } = null!;
    public Config<bool> Stm32Tim17Remap { get; private set; } = null!;
    public Config<bool> Stm32Usart1Remap { get; private set; } = null!;
    public Config<bool> Stm32Usart2Remap { get; private set; } = null!;
    public Choice<Usart3AlternatePinMappings> SelectedUsart3AlternatePinMappings { get; private set; } = null!;

    internal Stm32Menu()
    {
        this.Comment("STM32 Configuration Options");

        if (Symbols.ArchChipStm32f1.Value || Symbols.ArchChipStm32f2.Value || Symbols.ArchChipStm32f3.Value || Symbols.ArchChipStm32f4.Value || Symbols.ArchChipStm32g4.Value || Symbols.ArchChipStm32l1.Value)
        {
            Stm32CommonPeripherals = this.Config<bool>("STM32_COMMON_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32CommonPeripherals.Value)
            {
                if (Symbols.Stm32Stm32l15xx.Value || Symbols.Stm32Stm32f33xx.Value || Symbols.Stm32Stm32g4xxx.Value)
                {
                    Symbols.Stm32HaveComp.Value = true;
                }
                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value)
                {
                    Symbols.Stm32HaveDcmi.Value = true;
                }
                if (!Symbols.Stm32Valueline.Value || Symbols.Stm32Valueline.Value && Symbols.Stm32Highdensity.Value)
                {
                    Symbols.Stm32HaveDma2.Value = true;
                }
                if (Symbols.Stm32Stm32f429.Value)
                {
                    Symbols.Stm32HaveDma2d.Value = true;
                }
                if (Symbols.Stm32HaveEthmac.Value)
                {
                    Symbols.Stm32HaveEthernet.Value = true;
                }
                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value)
                {
                    Symbols.Stm32HaveHash.Value = true;
                }
                Symbols.Stm32HaveI2c1.Value = true;
                if (Symbols.Stm32Stm32l15xx.Value)
                {
                    Symbols.Stm32HaveLcd.Value = true;
                }
                Symbols.Stm32HaveSpi1.Value = true;
                if (Symbols.Stm32Stm32l15xx.Value || Symbols.Stm32Stm32f30xx.Value)
                {
                    Symbols.Stm32HaveSyscfg.Value = true;
                }
                if (Symbols.Stm32Stm32f33xx.Value || Symbols.Stm32Stm32f37xx.Value)
                {
                    Symbols.Stm32HaveSyscfg.Value = true;
                }
                if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value)
                {
                    Symbols.Stm32HaveSyscfg.Value = true;
                }
                if (Symbols.Stm32Stm32g4xxx.Value || Symbols.Stm32Connectivityline.Value)
                {
                    Symbols.Stm32HaveSyscfg.Value = true;
                }
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
            }
        }

        if (Symbols.ArchChipStm32f1.Value || Symbols.ArchChipStm32f2.Value || Symbols.ArchChipStm32f3.Value || Symbols.ArchChipStm32f4.Value || Symbols.ArchChipStm32g4.Value || Symbols.ArchChipStm32l1.Value)
        {
            SelectedStm32ChipSelection = this.Choice<Stm32ChipSelection>(choice =>
            {
                choice.Prompt("STM32 Chip Selection");
                choice.Default(Stm32ChipSelection.Stm32f103ze);

                choice.Option(Stm32ChipSelection.Stm32l151c6, "ARCH_CHIP_STM32L151C6", "STM32L151C6")
                    .Help("STM32L 48-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151c6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151c8, "ARCH_CHIP_STM32L151C8", "STM32L151C8")
                    .Help("STM32L 48-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151c8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151cb, "ARCH_CHIP_STM32L151CB", "STM32L151CB")
                    .Help("STM32L 48-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151cb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151r6, "ARCH_CHIP_STM32L151R6", "STM32L151R6")
                    .Help("STM32L 64-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151r6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151r8, "ARCH_CHIP_STM32L151R8", "STM32L151R8")
                    .Help("STM32L 64-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151r8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151rb, "ARCH_CHIP_STM32L151RB", "STM32L151RB")
                    .Help("STM32L 64-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151rb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151v6, "ARCH_CHIP_STM32L151V6", "STM32L151V6")
                    .Help("STM32L 100-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151v6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151v8, "ARCH_CHIP_STM32L151V8", "STM32L151V8")
                    .Help("STM32L 100-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151v8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151vb, "ARCH_CHIP_STM32L151VB", "STM32L151VB")
                    .Help("STM32L 100-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM");
                if (choice.Is(Stm32ChipSelection.Stm32l151vb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152c6, "ARCH_CHIP_STM32L152C6", "STM32L152C6")
                    .Help("STM32L 48-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x18 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152c6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152c8, "ARCH_CHIP_STM32L152C8", "STM32L152C8")
                    .Help("STM32L 48-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x18 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152c8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152cb, "ARCH_CHIP_STM32L152CB", "STM32L152CB")
                    .Help("STM32L 48-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM with\n4x18 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152cb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152r6, "ARCH_CHIP_STM32L152R6", "STM32L152R6")
                    .Help("STM32L 64-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x32/8x28 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152r6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152r8, "ARCH_CHIP_STM32L152R8", "STM32L152R8")
                    .Help("STM32L 64-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x32/8x28 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152r8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152rb, "ARCH_CHIP_STM32L152RB", "STM32L152RB")
                    .Help("STM32L 64-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM with\n4x32/8x28 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152rb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152v6, "ARCH_CHIP_STM32L152V6", "STM32L152V6")
                    .Help("STM32L 100-pin EnergyLite, 32KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152v6))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152v8, "ARCH_CHIP_STM32L152V8", "STM32L152V8")
                    .Help("STM32L 100-pin EnergyLite, 64KB FLASH, 10KB SRAM, 4KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152v8))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152vb, "ARCH_CHIP_STM32L152VB", "STM32L152VB")
                    .Help("STM32L 100-pin EnergyLite, 128KB FLASH, 16KB SRAM, 4KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152vb))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152cc, "ARCH_CHIP_STM32L152CC", "STM32L152CC")
                    .Help("STM32L 48-pin EnergyLite, 256KB FLASH, 32KB SRAM, 8KB EEPROM with\n4x18 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152cc))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Mediumplusdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152rc, "ARCH_CHIP_STM32L152RC", "STM32L152RC")
                    .Help("STM32L 64-pin EnergyLite, 256KB FLASH, 32KB SRAM, 8KB EEPROM with\n4x32/8x28 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152rc))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Mediumplusdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152vc, "ARCH_CHIP_STM32L152VC", "STM32L152VC")
                    .Help("STM32L 100-pin EnergyLite, 256KB FLASH, 32KB SRAM, 8KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l152vc))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Mediumplusdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151re, "ARCH_CHIP_STM32L151RE", "STM32L151RE");
                if (choice.Is(Stm32ChipSelection.Stm32l151re))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152re, "ARCH_CHIP_STM32L152RE", "STM32L152RE");
                if (choice.Is(Stm32ChipSelection.Stm32l152re))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151ve, "ARCH_CHIP_STM32L151VE", "STM32L151VE");
                if (choice.Is(Stm32ChipSelection.Stm32l151ve))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152ve, "ARCH_CHIP_STM32L152VE", "STM32L152VE");
                if (choice.Is(Stm32ChipSelection.Stm32l152ve))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151qe, "ARCH_CHIP_STM32L151QE", "STM32L151QE");
                if (choice.Is(Stm32ChipSelection.Stm32l151qe))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152qe, "ARCH_CHIP_STM32L152QE", "STM32L152QE");
                if (choice.Is(Stm32ChipSelection.Stm32l152qe))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l151ze, "ARCH_CHIP_STM32L151ZE", "STM32L151ZE");
                if (choice.Is(Stm32ChipSelection.Stm32l151ze))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l152ze, "ARCH_CHIP_STM32L152ZE", "STM32L152ZE");
                if (choice.Is(Stm32ChipSelection.Stm32l152ze))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l162zd, "ARCH_CHIP_STM32L162ZD", "STM32L162ZD")
                    .Help("STM32L 144-pin EnergyLite, 384KB FLASH, 48KB SRAM, 12KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l162zd))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveAes.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32l162ve, "ARCH_CHIP_STM32L162VE", "STM32L162VE")
                    .Help("STM32L 100-pin EnergyLite, 512KB FLASH, 80KB SRAM, 16KB EEPROM with\n4x44/8x40 LCD interface");
                if (choice.Is(Stm32ChipSelection.Stm32l162ve))
                {
                    Symbols.Stm32Stm32l15xx.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveAes.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100c8, "ARCH_CHIP_STM32F100C8", "STM32F100C8");
                if (choice.Is(Stm32ChipSelection.Stm32f100c8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100cb, "ARCH_CHIP_STM32F100CB", "STM32F100CB");
                if (choice.Is(Stm32ChipSelection.Stm32f100cb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100r8, "ARCH_CHIP_STM32F100R8", "STM32F100R8");
                if (choice.Is(Stm32ChipSelection.Stm32f100r8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100rb, "ARCH_CHIP_STM32F100RB", "STM32F100RB");
                if (choice.Is(Stm32ChipSelection.Stm32f100rb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100rc, "ARCH_CHIP_STM32F100RC", "STM32F100RC");
                if (choice.Is(Stm32ChipSelection.Stm32f100rc))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100rd, "ARCH_CHIP_STM32F100RD", "STM32F100RD");
                if (choice.Is(Stm32ChipSelection.Stm32f100rd))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100re, "ARCH_CHIP_STM32F100RE", "STM32F100RE");
                if (choice.Is(Stm32ChipSelection.Stm32f100re))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100v8, "ARCH_CHIP_STM32F100V8", "STM32F100V8");
                if (choice.Is(Stm32ChipSelection.Stm32f100v8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100vb, "ARCH_CHIP_STM32F100VB", "STM32F100VB");
                if (choice.Is(Stm32ChipSelection.Stm32f100vb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100vc, "ARCH_CHIP_STM32F100VC", "STM32F100VC");
                if (choice.Is(Stm32ChipSelection.Stm32f100vc))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100vd, "ARCH_CHIP_STM32F100VD", "STM32F100VD");
                if (choice.Is(Stm32ChipSelection.Stm32f100vd))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f100ve, "ARCH_CHIP_STM32F100VE", "STM32F100VE");
                if (choice.Is(Stm32ChipSelection.Stm32f100ve))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Valueline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f102cb, "ARCH_CHIP_STM32F102CB", "STM32F102CB");
                if (choice.Is(Stm32ChipSelection.Stm32f102cb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Usbaccessline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103t8, "ARCH_CHIP_STM32F103T8", "STM32F103T8");
                if (choice.Is(Stm32ChipSelection.Stm32f103t8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103tb, "ARCH_CHIP_STM32F103TB", "STM32F103TB");
                if (choice.Is(Stm32ChipSelection.Stm32f103tb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103c4, "ARCH_CHIP_STM32F103C4", "STM32F103C4");
                if (choice.Is(Stm32ChipSelection.Stm32f103c4))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Lowdensity.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103c8, "ARCH_CHIP_STM32F103C8", "STM32F103C8");
                if (choice.Is(Stm32ChipSelection.Stm32f103c8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103cb, "ARCH_CHIP_STM32F103CB", "STM32F103CB");
                if (choice.Is(Stm32ChipSelection.Stm32f103cb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103r8, "ARCH_CHIP_STM32F103R8", "STM32F103R8");
                if (choice.Is(Stm32ChipSelection.Stm32f103r8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103rb, "ARCH_CHIP_STM32F103RB", "STM32F103RB");
                if (choice.Is(Stm32ChipSelection.Stm32f103rb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103rc, "ARCH_CHIP_STM32F103RC", "STM32F103RC");
                if (choice.Is(Stm32ChipSelection.Stm32f103rc))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103rd, "ARCH_CHIP_STM32F103RD", "STM32F103RD");
                if (choice.Is(Stm32ChipSelection.Stm32f103rd))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103re, "ARCH_CHIP_STM32F103RE", "STM32F103RE");
                if (choice.Is(Stm32ChipSelection.Stm32f103re))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103rg, "ARCH_CHIP_STM32F103RG", "STM32F103RG");
                if (choice.Is(Stm32ChipSelection.Stm32f103rg))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103v8, "ARCH_CHIP_STM32F103V8", "STM32F103V8");
                if (choice.Is(Stm32ChipSelection.Stm32f103v8))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103vb, "ARCH_CHIP_STM32F103VB", "STM32F103VB");
                if (choice.Is(Stm32ChipSelection.Stm32f103vb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Mediumdensity.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103vc, "ARCH_CHIP_STM32F103VC", "STM32F103VC");
                if (choice.Is(Stm32ChipSelection.Stm32f103vc))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103ve, "ARCH_CHIP_STM32F103VE", "STM32F103VE");
                if (choice.Is(Stm32ChipSelection.Stm32f103ve))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f103ze, "ARCH_CHIP_STM32F103ZE", "STM32F103ZE");
                if (choice.Is(Stm32ChipSelection.Stm32f103ze))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Performanceline.Value = true;
                    Symbols.Stm32Highdensity.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f105vb, "ARCH_CHIP_STM32F105VB", "STM32F105VBT7");
                if (choice.Is(Stm32ChipSelection.Stm32f105vb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Connectivityline.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f105rb, "ARCH_CHIP_STM32F105RB", "STM32F105RB");
                if (choice.Is(Stm32ChipSelection.Stm32f105rb))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Connectivityline.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f107vc, "ARCH_CHIP_STM32F107VC", "STM32F107VC");
                if (choice.Is(Stm32ChipSelection.Stm32f107vc))
                {
                    Symbols.Stm32Stm32f10xx.Value = true;
                    Symbols.Stm32Connectivityline.Value = true;
                    Symbols.Stm32HaveDac1.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f205rg, "ARCH_CHIP_STM32F205RG", "STM32F205RG");
                if (choice.Is(Stm32ChipSelection.Stm32f205rg))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f205.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207vc, "ARCH_CHIP_STM32F207VC", "STM32F207VC");
                if (choice.Is(Stm32ChipSelection.Stm32f207vc))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207ve, "ARCH_CHIP_STM32F207VE", "STM32F207VE");
                if (choice.Is(Stm32ChipSelection.Stm32f207ve))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207vf, "ARCH_CHIP_STM32F207VF", "STM32F207VF");
                if (choice.Is(Stm32ChipSelection.Stm32f207vf))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207vg, "ARCH_CHIP_STM32F207VG", "STM32F207VG");
                if (choice.Is(Stm32ChipSelection.Stm32f207vg))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207ic, "ARCH_CHIP_STM32F207IC", "STM32F207IC");
                if (choice.Is(Stm32ChipSelection.Stm32f207ic))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207ie, "ARCH_CHIP_STM32F207IE", "STM32F207IE");
                if (choice.Is(Stm32ChipSelection.Stm32f207ie))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207if, "ARCH_CHIP_STM32F207IF", "STM32F207IF");
                if (choice.Is(Stm32ChipSelection.Stm32f207if))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207ig, "ARCH_CHIP_STM32F207IG", "STM32F207IG");
                if (choice.Is(Stm32ChipSelection.Stm32f207ig))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207zc, "ARCH_CHIP_STM32F207ZC", "STM32F207ZC");
                if (choice.Is(Stm32ChipSelection.Stm32f207zc))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207ze, "ARCH_CHIP_STM32F207ZE", "STM32F207ZE");
                if (choice.Is(Stm32ChipSelection.Stm32f207ze))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207zf, "ARCH_CHIP_STM32F207ZF", "STM32F207ZF");
                if (choice.Is(Stm32ChipSelection.Stm32f207zf))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f207zg, "ARCH_CHIP_STM32F207ZG", "STM32F207ZG");
                if (choice.Is(Stm32ChipSelection.Stm32f207zg))
                {
                    Symbols.Stm32Stm32f20xx.Value = true;
                    Symbols.Stm32Stm32f207.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302k6, "ARCH_CHIP_STM32F302K6", "STM32F302K6");
                if (choice.Is(Stm32ChipSelection.Stm32f302k6))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveI2c3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302k8, "ARCH_CHIP_STM32F302K8", "STM32F302K8");
                if (choice.Is(Stm32ChipSelection.Stm32f302k8))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveI2c3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302c6, "ARCH_CHIP_STM32F302C6", "STM32F302C6");
                if (choice.Is(Stm32ChipSelection.Stm32f302c6))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302c8, "ARCH_CHIP_STM32F302C8", "STM32F302C8");
                if (choice.Is(Stm32ChipSelection.Stm32f302c8))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302r6, "ARCH_CHIP_STM32F302R6", "STM32F302R6");
                if (choice.Is(Stm32ChipSelection.Stm32f302r6))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302r8, "ARCH_CHIP_STM32F302R8", "STM32F302R8");
                if (choice.Is(Stm32ChipSelection.Stm32f302r8))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302cb, "ARCH_CHIP_STM32F302CB", "STM32F302CB");
                if (choice.Is(Stm32ChipSelection.Stm32f302cb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302cc, "ARCH_CHIP_STM32F302CC", "STM32F302CC");
                if (choice.Is(Stm32ChipSelection.Stm32f302cc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302rb, "ARCH_CHIP_STM32F302RB", "STM32F302RB");
                if (choice.Is(Stm32ChipSelection.Stm32f302rb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302rc, "ARCH_CHIP_STM32F302RC", "STM32F302RC");
                if (choice.Is(Stm32ChipSelection.Stm32f302rc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302vb, "ARCH_CHIP_STM32F302VB", "STM32F302VB");
                if (choice.Is(Stm32ChipSelection.Stm32f302vb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f302vc, "ARCH_CHIP_STM32F302VC", "STM32F302VC");
                if (choice.Is(Stm32ChipSelection.Stm32f302vc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f302.Value = true;
                    Symbols.Stm32HaveAdc2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303k6, "ARCH_CHIP_STM32F303K6", "STM32F303K6");
                if (choice.Is(Stm32ChipSelection.Stm32f303k6))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveDac2.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303k8, "ARCH_CHIP_STM32F303K8", "STM32F303K8");
                if (choice.Is(Stm32ChipSelection.Stm32f303k8))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveDac2.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303c6, "ARCH_CHIP_STM32F303C6", "STM32F303C6");
                if (choice.Is(Stm32ChipSelection.Stm32f303c6))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveDac2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303c8, "ARCH_CHIP_STM32F303C8", "STM32F303C8");
                if (choice.Is(Stm32ChipSelection.Stm32f303c8))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveDac2.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303cb, "ARCH_CHIP_STM32F303CB", "STM32F303CB");
                if (choice.Is(Stm32ChipSelection.Stm32f303cb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303cc, "ARCH_CHIP_STM32F303CC", "STM32F303CC");
                if (choice.Is(Stm32ChipSelection.Stm32f303cc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303rb, "ARCH_CHIP_STM32F303RB", "STM32F303RB");
                if (choice.Is(Stm32ChipSelection.Stm32f303rb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303rc, "ARCH_CHIP_STM32F303RC", "STM32F303RC");
                if (choice.Is(Stm32ChipSelection.Stm32f303rc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303rd, "ARCH_CHIP_STM32F303RD", "STM32F303RD");
                if (choice.Is(Stm32ChipSelection.Stm32f303rd))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveI2c3.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveSpi4.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303re, "ARCH_CHIP_STM32F303RE", "STM32F303RE");
                if (choice.Is(Stm32ChipSelection.Stm32f303re))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveI2c3.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveSpi4.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303vb, "ARCH_CHIP_STM32F303VB", "STM32F303VB");
                if (choice.Is(Stm32ChipSelection.Stm32f303vb))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303vc, "ARCH_CHIP_STM32F303VC", "STM32F303VC");
                if (choice.Is(Stm32ChipSelection.Stm32f303vc))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveI2c2.Value = true;
                    Symbols.Stm32HaveSpi2.Value = true;
                    Symbols.Stm32HaveSpi3.Value = true;
                    Symbols.Stm32HaveTim4.Value = true;
                    Symbols.Stm32HaveTim8.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                    Symbols.Stm32HaveUart4.Value = true;
                    Symbols.Stm32HaveUart5.Value = true;
                    Symbols.Stm32HaveUsbdev.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303vd, "ARCH_CHIP_STM32F303VD", "STM32F303VD");
                if (choice.Is(Stm32ChipSelection.Stm32f303vd))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303ve, "ARCH_CHIP_STM32F303VE", "STM32F303VE");
                if (choice.Is(Stm32ChipSelection.Stm32f303ve))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303zd, "ARCH_CHIP_STM32F303ZD", "STM32F303ZD");
                if (choice.Is(Stm32ChipSelection.Stm32f303zd))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f303ze, "ARCH_CHIP_STM32F303ZE", "STM32F303ZE");
                if (choice.Is(Stm32ChipSelection.Stm32f303ze))
                {
                    Symbols.Stm32Stm32f30xx.Value = true;
                    Symbols.Stm32Stm32f303.Value = true;
                    Symbols.Stm32HaveAdc3.Value = true;
                    Symbols.Stm32HaveAdc4.Value = true;
                    Symbols.Stm32HaveUsart3.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334k4, "ARCH_CHIP_STM32F334K4", "STM32F334K4");
                if (choice.Is(Stm32ChipSelection.Stm32f334k4))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334k6, "ARCH_CHIP_STM32F334K6", "STM32F334K6");
                if (choice.Is(Stm32ChipSelection.Stm32f334k6))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334k8, "ARCH_CHIP_STM32F334K8", "STM32F334K8");
                if (choice.Is(Stm32ChipSelection.Stm32f334k8))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334c4, "ARCH_CHIP_STM32F334C4", "STM32F334C4");
                if (choice.Is(Stm32ChipSelection.Stm32f334c4))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334c6, "ARCH_CHIP_STM32F334C6", "STM32F334C6");
                if (choice.Is(Stm32ChipSelection.Stm32f334c6))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334c8, "ARCH_CHIP_STM32F334C8", "STM32F334C8");
                if (choice.Is(Stm32ChipSelection.Stm32f334c8))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334r4, "ARCH_CHIP_STM32F334R4", "STM32F334R4");
                if (choice.Is(Stm32ChipSelection.Stm32f334r4))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334r6, "ARCH_CHIP_STM32F334R6", "STM32F334R6");
                if (choice.Is(Stm32ChipSelection.Stm32f334r6))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f334r8, "ARCH_CHIP_STM32F334R8", "STM32F334R8");
                if (choice.Is(Stm32ChipSelection.Stm32f334r8))
                {
                    Symbols.Stm32Stm32f33xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372c8, "ARCH_CHIP_STM32F372C8", "STM32F372C8");
                if (choice.Is(Stm32ChipSelection.Stm32f372c8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372r8, "ARCH_CHIP_STM32F372R8", "STM32F372R8");
                if (choice.Is(Stm32ChipSelection.Stm32f372r8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372v8, "ARCH_CHIP_STM32F372V8", "STM32F372V8");
                if (choice.Is(Stm32ChipSelection.Stm32f372v8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372cb, "ARCH_CHIP_STM32F372CB", "STM32F372CB");
                if (choice.Is(Stm32ChipSelection.Stm32f372cb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372rb, "ARCH_CHIP_STM32F372RB", "STM32F372RB");
                if (choice.Is(Stm32ChipSelection.Stm32f372rb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372vb, "ARCH_CHIP_STM32F372VB", "STM32F372VB");
                if (choice.Is(Stm32ChipSelection.Stm32f372vb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372cc, "ARCH_CHIP_STM32F372CC", "STM32F372CC");
                if (choice.Is(Stm32ChipSelection.Stm32f372cc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372rc, "ARCH_CHIP_STM32F372RC", "STM32F372RC");
                if (choice.Is(Stm32ChipSelection.Stm32f372rc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f372vc, "ARCH_CHIP_STM32F372VC", "STM32F372VC");
                if (choice.Is(Stm32ChipSelection.Stm32f372vc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373c8, "ARCH_CHIP_STM32F373C8", "STM32F373C8");
                if (choice.Is(Stm32ChipSelection.Stm32f373c8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373r8, "ARCH_CHIP_STM32F373R8", "STM32F373R8");
                if (choice.Is(Stm32ChipSelection.Stm32f373r8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373v8, "ARCH_CHIP_STM32F373V8", "STM32F373V8");
                if (choice.Is(Stm32ChipSelection.Stm32f373v8))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373cb, "ARCH_CHIP_STM32F373CB", "STM32F373CB");
                if (choice.Is(Stm32ChipSelection.Stm32f373cb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373rb, "ARCH_CHIP_STM32F373RB", "STM32F373RB");
                if (choice.Is(Stm32ChipSelection.Stm32f373rb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373vb, "ARCH_CHIP_STM32F373VB", "STM32F373VB");
                if (choice.Is(Stm32ChipSelection.Stm32f373vb))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373cc, "ARCH_CHIP_STM32F373CC", "STM32F373CC");
                if (choice.Is(Stm32ChipSelection.Stm32f373cc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373rc, "ARCH_CHIP_STM32F373RC", "STM32F373RC");
                if (choice.Is(Stm32ChipSelection.Stm32f373rc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f373vc, "ARCH_CHIP_STM32F373VC", "STM32F373VC");
                if (choice.Is(Stm32ChipSelection.Stm32f373vc))
                {
                    Symbols.Stm32Stm32f37xx.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401cb, "ARCH_CHIP_STM32F401CB", "STM32F401CB");
                if (choice.Is(Stm32ChipSelection.Stm32f401cb))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401rb, "ARCH_CHIP_STM32F401RB", "STM32F401RB");
                if (choice.Is(Stm32ChipSelection.Stm32f401rb))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401vb, "ARCH_CHIP_STM32F401VB", "STM32F401VB");
                if (choice.Is(Stm32ChipSelection.Stm32f401vb))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401cc, "ARCH_CHIP_STM32F401CC", "STM32F401CC");
                if (choice.Is(Stm32ChipSelection.Stm32f401cc))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401rc, "ARCH_CHIP_STM32F401RC", "STM32F401RC");
                if (choice.Is(Stm32ChipSelection.Stm32f401rc))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401vc, "ARCH_CHIP_STM32F401VC", "STM32F401VC");
                if (choice.Is(Stm32ChipSelection.Stm32f401vc))
                {
                    Symbols.Stm32Stm32f401xbc.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401cd, "ARCH_CHIP_STM32F401CD", "STM32F401CD");
                if (choice.Is(Stm32ChipSelection.Stm32f401cd))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401rd, "ARCH_CHIP_STM32F401RD", "STM32F401RD");
                if (choice.Is(Stm32ChipSelection.Stm32f401rd))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401vd, "ARCH_CHIP_STM32F401VD", "STM32F401VD");
                if (choice.Is(Stm32ChipSelection.Stm32f401vd))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401ce, "ARCH_CHIP_STM32F401CE", "STM32F401CE");
                if (choice.Is(Stm32ChipSelection.Stm32f401ce))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401re, "ARCH_CHIP_STM32F401RE", "STM32F401RE");
                if (choice.Is(Stm32ChipSelection.Stm32f401re))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f401ve, "ARCH_CHIP_STM32F401VE", "STM32F401VE");
                if (choice.Is(Stm32ChipSelection.Stm32f401ve))
                {
                    Symbols.Stm32Stm32f401xde.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f410rb, "ARCH_CHIP_STM32F410RB", "STM32F410RB");
                if (choice.Is(Stm32ChipSelection.Stm32f410rb))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f410.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f411ce, "ARCH_CHIP_STM32F411CE", "STM32F411CE");
                if (choice.Is(Stm32ChipSelection.Stm32f411ce))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f411.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f411re, "ARCH_CHIP_STM32F411RE", "STM32F411RE");
                if (choice.Is(Stm32ChipSelection.Stm32f411re))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f411.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f411ve, "ARCH_CHIP_STM32F411VE", "STM32F411VE");
                if (choice.Is(Stm32ChipSelection.Stm32f411ve))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f411.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f412ce, "ARCH_CHIP_STM32F412CE", "STM32F412CE");
                if (choice.Is(Stm32ChipSelection.Stm32f412ce))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f412.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f412zg, "ARCH_CHIP_STM32F412ZG", "STM32F412ZG");
                if (choice.Is(Stm32ChipSelection.Stm32f412zg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f412.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f405rg, "ARCH_CHIP_STM32F405RG", "STM32F405RG");
                if (choice.Is(Stm32ChipSelection.Stm32f405rg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f405.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f405vg, "ARCH_CHIP_STM32F405VG", "STM32F405VG");
                if (choice.Is(Stm32ChipSelection.Stm32f405vg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f405.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f405zg, "ARCH_CHIP_STM32F405ZG", "STM32F405ZG");
                if (choice.Is(Stm32ChipSelection.Stm32f405zg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f405.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407ve, "ARCH_CHIP_STM32F407VE", "STM32F407VE");
                if (choice.Is(Stm32ChipSelection.Stm32f407ve))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407vg, "ARCH_CHIP_STM32F407VG", "STM32F407VG");
                if (choice.Is(Stm32ChipSelection.Stm32f407vg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407ze, "ARCH_CHIP_STM32F407ZE", "STM32F407ZE");
                if (choice.Is(Stm32ChipSelection.Stm32f407ze))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407zg, "ARCH_CHIP_STM32F407ZG", "STM32F407ZG");
                if (choice.Is(Stm32ChipSelection.Stm32f407zg))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407ie, "ARCH_CHIP_STM32F407IE", "STM32F407IE");
                if (choice.Is(Stm32ChipSelection.Stm32f407ie))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f407ig, "ARCH_CHIP_STM32F407IG", "STM32F407IG");
                if (choice.Is(Stm32ChipSelection.Stm32f407ig))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f407.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f427v, "ARCH_CHIP_STM32F427V", "STM32F427V");
                if (choice.Is(Stm32ChipSelection.Stm32f427v))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f427.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f427z, "ARCH_CHIP_STM32F427Z", "STM32F427Z");
                if (choice.Is(Stm32ChipSelection.Stm32f427z))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f427.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f427i, "ARCH_CHIP_STM32F427I", "STM32F427I");
                if (choice.Is(Stm32ChipSelection.Stm32f427i))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f427.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f429v, "ARCH_CHIP_STM32F429V", "STM32F429V");
                if (choice.Is(Stm32ChipSelection.Stm32f429v))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f429.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f429z, "ARCH_CHIP_STM32F429Z", "STM32F429Z");
                if (choice.Is(Stm32ChipSelection.Stm32f429z))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f429.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f429i, "ARCH_CHIP_STM32F429I", "STM32F429I");
                if (choice.Is(Stm32ChipSelection.Stm32f429i))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f429.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f429b, "ARCH_CHIP_STM32F429B", "STM32F429B");
                if (choice.Is(Stm32ChipSelection.Stm32f429b))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f429.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f429n, "ARCH_CHIP_STM32F429N", "STM32F429N");
                if (choice.Is(Stm32ChipSelection.Stm32f429n))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f429.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f446m, "ARCH_CHIP_STM32F446M", "STM32F446M");
                if (choice.Is(Stm32ChipSelection.Stm32f446m))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f446.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f446r, "ARCH_CHIP_STM32F446R", "STM32F446R");
                if (choice.Is(Stm32ChipSelection.Stm32f446r))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f446.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f446v, "ARCH_CHIP_STM32F446V", "STM32F446V");
                if (choice.Is(Stm32ChipSelection.Stm32f446v))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f446.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f446z, "ARCH_CHIP_STM32F446Z", "STM32F446Z");
                if (choice.Is(Stm32ChipSelection.Stm32f446z))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f446.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f469a, "ARCH_CHIP_STM32F469A", "STM32F469A");
                if (choice.Is(Stm32ChipSelection.Stm32f469a))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f469.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f469i, "ARCH_CHIP_STM32F469I", "STM32F469I");
                if (choice.Is(Stm32ChipSelection.Stm32f469i))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f469.Value = true;
                    Symbols.Stm32HaveEthmac.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f469b, "ARCH_CHIP_STM32F469B", "STM32F469B");
                if (choice.Is(Stm32ChipSelection.Stm32f469b))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f469.Value = true;
                    Symbols.Stm32HaveEthmac.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32f469n, "ARCH_CHIP_STM32F469N", "STM32F469N");
                if (choice.Is(Stm32ChipSelection.Stm32f469n))
                {
                    Symbols.Stm32Stm32f4xxx.Value = true;
                    Symbols.Stm32Stm32f469.Value = true;
                    Symbols.Stm32HaveEthmac.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g431k, "ARCH_CHIP_STM32G431K", "STM32G431K");
                if (choice.Is(Stm32ChipSelection.Stm32g431k))
                {
                    Symbols.Stm32Stm32g43xx.Value = true;
                    Symbols.Stm32Stm32g4xxk.Value = true;
                    Symbols.Stm32Stm32g431k.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g431c, "ARCH_CHIP_STM32G431C", "STM32G431C");
                if (choice.Is(Stm32ChipSelection.Stm32g431c))
                {
                    Symbols.Stm32Stm32g43xx.Value = true;
                    Symbols.Stm32Stm32g4xxc.Value = true;
                    Symbols.Stm32Stm32g431c.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g431r, "ARCH_CHIP_STM32G431R", "STM32G431R");
                if (choice.Is(Stm32ChipSelection.Stm32g431r))
                {
                    Symbols.Stm32Stm32g43xx.Value = true;
                    Symbols.Stm32Stm32g4xxr.Value = true;
                    Symbols.Stm32Stm32g431r.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g431m, "ARCH_CHIP_STM32G431M", "STM32G431M");
                if (choice.Is(Stm32ChipSelection.Stm32g431m))
                {
                    Symbols.Stm32Stm32g43xx.Value = true;
                    Symbols.Stm32Stm32g4xxm.Value = true;
                    Symbols.Stm32Stm32g431m.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g431v, "ARCH_CHIP_STM32G431V", "STM32G431V");
                if (choice.Is(Stm32ChipSelection.Stm32g431v))
                {
                    Symbols.Stm32Stm32g43xx.Value = true;
                    Symbols.Stm32Stm32g4xxv.Value = true;
                    Symbols.Stm32Stm32g431v.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g474c, "ARCH_CHIP_STM32G474C", "STM32G474C");
                if (choice.Is(Stm32ChipSelection.Stm32g474c))
                {
                    Symbols.Stm32Stm32g47xx.Value = true;
                    Symbols.Stm32Stm32g4xxc.Value = true;
                    Symbols.Stm32Stm32g474c.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g474m, "ARCH_CHIP_STM32G474M", "STM32G474M");
                if (choice.Is(Stm32ChipSelection.Stm32g474m))
                {
                    Symbols.Stm32Stm32g47xx.Value = true;
                    Symbols.Stm32Stm32g4xxm.Value = true;
                    Symbols.Stm32Stm32g474m.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g474r, "ARCH_CHIP_STM32G474R", "STM32G474R");
                if (choice.Is(Stm32ChipSelection.Stm32g474r))
                {
                    Symbols.Stm32Stm32g47xx.Value = true;
                    Symbols.Stm32Stm32g4xxr.Value = true;
                    Symbols.Stm32Stm32g474r.Value = true;
                    Symbols.Stm32HaveUsbfs.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g474q, "ARCH_CHIP_STM32G474Q", "STM32G474Q");
                if (choice.Is(Stm32ChipSelection.Stm32g474q))
                {
                    Symbols.Stm32Stm32g47xx.Value = true;
                    Symbols.Stm32Stm32g4xxq.Value = true;
                    Symbols.Stm32Stm32g474q.Value = true;
                }

                choice.Option(Stm32ChipSelection.Stm32g474v, "ARCH_CHIP_STM32G474V", "STM32G474V");
                if (choice.Is(Stm32ChipSelection.Stm32g474v))
                {
                    Symbols.Stm32Stm32g47xx.Value = true;
                    Symbols.Stm32Stm32g4xxv.Value = true;
                    Symbols.Stm32Stm32g474v.Value = true;
                }
            });
        }

        Stm32FlashConfigDefault = this.Config<bool>("STM32_FLASH_CONFIG_DEFAULT");

        Stm32FlashConfigZ = this.Config<bool>("STM32_FLASH_CONFIG_Z");

        Stm32Stm32l15xx = this.Config<bool>("STM32_STM32L15XX")
            .Default(false);
        if (Symbols.Stm32Stm32l15xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveComp.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveLcd.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18Ch.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4L1.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            if (Symbols.Stm32HaveHrtim1.Value)
            {
                Symbols.Stm32HaveIpHrtimM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            if (!Symbols.Stm32HaveRtcCounter.Value)
            {
                Symbols.Stm32HaveIpRtccM3m4L1.Value = true;
            }
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV1.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim532Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV2.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchCortexm3.Value = true;
            Symbols.Stm32Energylite.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim9.Value = true;
            Symbols.Stm32HaveTim10.Value = true;
            Symbols.Stm32HaveTim11.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            if (!Symbols.Stm32Lowdensity.Value)
            {
                Symbols.Stm32HaveRtcSubseconds.Value = true;
            }
            Symbols.Stm32HaveIpDbgmcuM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V1.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V1.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V1.Value = true;
        }

        Stm32Stm32f10xx = this.Config<bool>("STM32_STM32F10XX")
            .Default(false);
        if (Symbols.Stm32Stm32f10xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            if (!Symbols.Stm32f1Valueline.Raw | Symbols.Stm32f1Highdensity.Raw)
            {
                Symbols.Stm32HaveDma2.Value = true;
            }
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            if (Symbols.Stm32f1Connectivityline.Raw)
            {
                Symbols.Stm32HaveSyscfg.Value = true;
            }
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HaveBkp.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18Ch.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveEthernet.Value = true;
            }
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F1f3.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcCounterM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            if (!Symbols.Stm32f1Connectivityline.Raw & !Symbols.Stm32f1Valueline.Raw)
            {
                Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpSpiV1.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveIpUsartV1.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchCortexm3.Value = true;
            if (Symbols.Stm32Highdensity.Value || Symbols.Stm32Mediumdensity.Value)
            {
                Symbols.Stm32HaveSpi2.Value = true;
            }
            if (Symbols.Stm32Highdensity.Value || Symbols.Stm32Mediumdensity.Value)
            {
                Symbols.Stm32HaveSpi3.Value = true;
            }
            Symbols.Stm32HaveRtcCounter.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V1.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V1.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V1Basic.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V1.Value = true;
        }

        Stm32Connectivityline = this.Config<bool>("STM32_CONNECTIVITYLINE")
            .Default(false);
        if (Symbols.Stm32Connectivityline.Value)
        {
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveEthmac.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
        }

        Stm32Performanceline = this.Config<bool>("STM32_PERFORMANCELINE")
            .Default(false);
        if (Symbols.Stm32Performanceline.Value)
        {
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
        }

        Stm32Usbaccessline = this.Config<bool>("STM32_USBACCESSLINE")
            .Default(false);
        if (Symbols.Stm32Usbaccessline.Value)
        {
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
        }

        Stm32Mediumplusdensity = this.Config<bool>("STM32_MEDIUMPLUSDENSITY")
            .Default(false);

        Stm32Highdensity = this.Config<bool>("STM32_HIGHDENSITY")
            .Default(false);
        if (Symbols.Stm32Highdensity.Value)
        {
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
        }

        Stm32Mediumdensity = this.Config<bool>("STM32_MEDIUMDENSITY")
            .Default(false);
        if (Symbols.Stm32Mediumdensity.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
        }

        Stm32Lowdensity = this.Config<bool>("STM32_LOWDENSITY")
            .Default(false);
        if (Symbols.Stm32Lowdensity.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            if (!Symbols.Stm32Valueline.Value)
            {
                Symbols.Stm32HaveCan1.Value = true;
            }
        }

        Stm32Stm32f20xx = this.Config<bool>("STM32_STM32F20XX")
            .Default(false);
        if (Symbols.Stm32Stm32f20xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveDcmi.Value = true;
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            Symbols.Stm32HaveHash.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV2Stream.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveEthernet.Value = true;
            }
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F2f4.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpOtghsM3m4V1.Value = true;
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            if (Symbols.Stm32HaveRng.Value)
            {
                Symbols.Stm32HaveIpRngM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4V1.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HaveBkpsram.Value = true;
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV2.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveTim532Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV2.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchCortexm3.Value = true;
            Symbols.Stm32HaveFlashIcache.Value = true;
            Symbols.Stm32HaveFlashDcache.Value = true;
            Symbols.Stm32HaveCryp.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveOtghs.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveIocompensation.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V1.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V1.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV2.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V1.Value = true;
        }

        Stm32Stm32f205 = this.Config<bool>("STM32_STM32F205")
            .Default(false);

        Stm32Stm32f207 = this.Config<bool>("STM32_STM32F207")
            .Default(false);
        if (Symbols.Stm32Stm32f207.Value)
        {
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveEthmac.Value = true;
        }

        Stm32Stm32f30xx = this.Config<bool>("STM32_STM32F30XX")
            .Default(false);
        if (Symbols.Stm32Stm32f30xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18Ch.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F1f3.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            if (Symbols.Stm32HaveHrtim1.Value)
            {
                Symbols.Stm32HaveIpHrtimM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4V1.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV3.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV3.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveTsc.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V2.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V2.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V2.Value = true;
        }

        Stm32Stm32f302 = this.Config<bool>("STM32_STM32F302")
            .Default(false);
        if (Symbols.Stm32Stm32f302.Value)
        {
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        Stm32Stm32f303 = this.Config<bool>("STM32_STM32F303")
            .Default(false);
        if (Symbols.Stm32Stm32f303.Value)
        {
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
        }

        Stm32Stm32f33xx = this.Config<bool>("STM32_STM32F33XX")
            .Default(false);
        if (Symbols.Stm32Stm32f33xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveComp.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18Ch.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F1f3.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            if (Symbols.Stm32HaveHrtim1.Value)
            {
                Symbols.Stm32HaveIpHrtimM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            if (Symbols.Stm32HaveOpamp1.Value || Symbols.Stm32HaveOpamp2.Value || Symbols.Stm32HaveOpamp3.Value || Symbols.Stm32HaveOpamp4.Value || Symbols.Stm32HaveOpamp5.Value || Symbols.Stm32HaveOpamp6.Value)
            {
                Symbols.Stm32HaveIpOpampM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4V1.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV3.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV3.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Stm32HaveHrtim1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveComp4.Value = true;
            Symbols.Stm32HaveComp6.Value = true;
            Symbols.Stm32HaveOpamp2.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveTsc.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveDac2.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V2.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V2.Value = true;
            Symbols.Stm32HaveIpCompM3m4V1.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V2.Value = true;
        }

        Stm32Stm32f37xx = this.Config<bool>("STM32_STM32F37XX")
            .Default(false);
        if (Symbols.Stm32Stm32f37xx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveTim532Bits.Raw = "y";
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18Ch.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F1f3.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            if (Symbols.Stm32HaveHrtim1.Value)
            {
                Symbols.Stm32HaveIpHrtimM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4V1.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HaveIpSdadcM3m4V1.Value = true;
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV3.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveIpUsartV3.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveTsc.Value = true;
            Symbols.Stm32HaveSdadc1.Value = true;
            Symbols.Stm32HaveSdadc2.Value = true;
            Symbols.Stm32HaveSdadc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveDac2.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V1.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V1Basic.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V2.Value = true;
        }

        Stm32Stm32f4xxx = this.Config<bool>("STM32_STM32F4XXX")
            .Default(false);
        if (Symbols.Stm32Stm32f4xxx.Value)
        {
            Symbols.Stm32HaveOtghs.Value = true;
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveDcmi.Value = true;
            Symbols.Stm32HaveHash.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV2Stream.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveEthernet.Value = true;
            }
            Symbols.Stm32HaveIpExtiV1.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4F2f4.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            Symbols.Stm32HaveIpOtghsM3m4V1.Value = true;
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            if (Symbols.Stm32HaveRng.Value)
            {
                Symbols.Stm32HaveIpRngM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4F4.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HaveBkpsram.Value = true;
            Symbols.Stm32HaveIpSdioM3m4V1.Value = true;
            Symbols.Stm32HaveIpSpiV2.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveTim532Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV2.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveLtdc.Value)
            {
                Symbols.Stm32HaveIpLtdcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.ArchCortexm4.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Stm32HaveFlashIcache.Value = true;
            Symbols.Stm32HaveFlashDcache.Value = true;
            Symbols.Stm32HaveCryp.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveIocompensation.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V1.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V1.Value = true;
            Symbols.Stm32HaveIpDacM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV2.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V1.Value = true;
        }

        Stm32STM32F401xBC = this.Config<bool>("STM32_STM32F401xBC")
            .Default(false);
        if (Symbols.Stm32Stm32f401xbc.Value)
        {
            Symbols.Stm32Stm32f401.Value = true;
        }

        Stm32STM32F401xDE = this.Config<bool>("STM32_STM32F401xDE")
            .Default(false);
        if (Symbols.Stm32Stm32f401xde.Value)
        {
            Symbols.Stm32Stm32f401.Value = true;
        }

        Stm32Stm32f401 = this.Config<bool>("STM32_STM32F401")
            .Default(false);
        if (Symbols.Stm32Stm32f401.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.Stm32Stm32f4xxx.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim9.Value = true;
            Symbols.Stm32HaveTim10.Value = true;
            Symbols.Stm32HaveTim11.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
        }

        Stm32Stm32f410 = this.Config<bool>("STM32_STM32F410")
            .Default(false);
        if (Symbols.Stm32Stm32f410.Value)
        {
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim9.Value = true;
            Symbols.Stm32HaveTim11.Value = true;
            Symbols.Stm32HaveSpi5.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
        }

        Stm32Stm32f411 = this.Config<bool>("STM32_STM32F411")
            .Default(false);
        if (Symbols.Stm32Stm32f411.Value)
        {
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim9.Value = true;
            Symbols.Stm32HaveTim10.Value = true;
            Symbols.Stm32HaveTim11.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveSpi5.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
        }

        Stm32Stm32f412 = this.Config<bool>("STM32_STM32F412")
            .Default(false);
        if (Symbols.Stm32Stm32f412.Value)
        {
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveTim9.Value = true;
            Symbols.Stm32HaveTim12.Value = true;
            Symbols.Stm32HaveTim13.Value = true;
            Symbols.Stm32HaveTim14.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveI2spll.Value = true;
        }

        Stm32Stm32f405 = this.Config<bool>("STM32_STM32F405")
            .Default(false);
        if (Symbols.Stm32Stm32f405.Value)
        {
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveDac2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
        }

        Stm32Stm32f407 = this.Config<bool>("STM32_STM32F407")
            .Default(false);
        if (Symbols.Stm32Stm32f407.Value)
        {
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveEthmac.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
        }

        Stm32Stm32f427 = this.Config<bool>("STM32_STM32F427")
            .Default(false);
        if (Symbols.Stm32Stm32f427.Value)
        {
            Symbols.Stm32HaveOverdrive.Value = true;
            Symbols.Stm32HaveFmc.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveUart7.Value = true;
            Symbols.Stm32HaveUart8.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveEthmac.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveSpi5.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveSpi6.Value = true;
            Symbols.Stm32HaveI2spll.Value = true;
        }

        Stm32Stm32f429 = this.Config<bool>("STM32_STM32F429")
            .Default(false);
        if (Symbols.Stm32Stm32f429.Value)
        {
            Symbols.Stm32HaveDma2d.Value = true;
            Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
            Symbols.Stm32HaveOverdrive.Value = true;
            Symbols.Stm32HaveFmc.Value = true;
            Symbols.Stm32HaveLtdc.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveUart7.Value = true;
            Symbols.Stm32HaveUart8.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveEthmac.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveSpi5.Value = true;
            Symbols.Stm32HaveSpi6.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
        }

        Stm32Stm32f446 = this.Config<bool>("STM32_STM32F446")
            .Default(false);
        if (Symbols.Stm32Stm32f446.Value)
        {
            Symbols.Stm32HaveOverdrive.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveSaipll.Value = true;
            Symbols.Stm32HaveI2spll.Value = true;
        }

        Stm32Stm32f469 = this.Config<bool>("STM32_STM32F469")
            .Default(false);
        if (Symbols.Stm32Stm32f469.Value)
        {
            Symbols.Stm32HaveDma2d.Value = true;
            Symbols.Stm32HaveIpDma2dM3m4V1.Value = true;
            Symbols.Stm32HaveOverdrive.Value = true;
            Symbols.Stm32HaveFmc.Value = true;
            Symbols.Stm32HaveLtdc.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveUart7.Value = true;
            Symbols.Stm32HaveUart8.Value = true;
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
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveCan2.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveSpi5.Value = true;
            Symbols.Stm32HaveSpi6.Value = true;
            Symbols.Stm32HaveOtgfs.Value = true;
            Symbols.Stm32HaveSaipll.Value = true;
            Symbols.Stm32HaveI2spll.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
        }

        Stm32Stm32g4xxx = this.Config<bool>("STM32_STM32G4XXX")
            .Default(false);
        if (Symbols.Stm32Stm32g4xxx.Value)
        {
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveComp.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveI2c1.Value = true;
            Symbols.Stm32HaveSpi1.Value = true;
            Symbols.Stm32HaveSyscfg.Value = true;
            Symbols.Stm32HaveUsart1.Value = true;
            Symbols.Stm32HaveUsart2.Value = true;
            if (Symbols.Stm32HaveAes.Value)
            {
                Symbols.Stm32HaveIpAesM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpBbsramM3m4V1.Value = true;
            Symbols.Stm32HaveIpBkpM3m4V1.Value = true;
            Symbols.Stm32HaveIpCanBxcanM3m4V1.Value = true;
            if (Symbols.Stm32HaveCcm.Value)
            {
                Symbols.Stm32HaveIpCcmM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpCryptoM3m4V1.Value = true;
            Symbols.Stm32FocHaveAdcChan0Workaround.Value = true;
            Symbols.Stm32HaveCommonFoc.Value = true;
            if (Symbols.Stm32HaveCordic.Value)
            {
                Symbols.Stm32HaveIpCordicM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpDcmiV1.Value = true;
            Symbols.Stm32HaveIpDfumodeM3m4V1.Value = true;
            Symbols.Stm32HaveIpDmaV18ChDmamux.Value = true;
            Symbols.Stm32HaveIpExtiV2.Value = true;
            if (Symbols.Stm32HaveEthmac.Value)
            {
                Symbols.Stm32HaveIpEthmacM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFdcanMcanM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4V1.Value = true;
            Symbols.Stm32HaveIpFlashM3m4G4.Value = true;
            if (Symbols.Stm32HaveFmc.Value)
            {
                Symbols.Stm32HaveIpFmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpFreerunM3m4V1.Value = true;
            if (Symbols.Stm32HaveFsmc.Value)
            {
                Symbols.Stm32HaveIpFsmcM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpGpioM3m4V1.Value = true;
            if (Symbols.Stm32HaveHrtim1.Value)
            {
                Symbols.Stm32HaveIpHrtimM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpI2sM3m4V1.Value = true;
            Symbols.Stm32HaveIpOneshotM3m4V1.Value = true;
            if (Symbols.Stm32HaveOpamp1.Value || Symbols.Stm32HaveOpamp2.Value || Symbols.Stm32HaveOpamp3.Value || Symbols.Stm32HaveOpamp4.Value || Symbols.Stm32HaveOpamp5.Value || Symbols.Stm32HaveOpamp6.Value)
            {
                Symbols.Stm32HaveIpOpampM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpPwrM3m4V1.Value = true;
            if (Symbols.Stm32HaveRng.Value)
            {
                Symbols.Stm32HaveIpRngM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpRtcM3m4V1.Value = true;
            Symbols.Stm32HaveIpRtccM3m4V1.Value = true;
            Symbols.Stm32HaveRtcMagic.Value = true;
            Symbols.Stm32HaveRtc.Value = true;
            Symbols.Stm32HaveCrc.Value = true;
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveIpSpiV3.Value = true;
            Symbols.Stm32HaveIpSyscfgM3m4V1.Value = true;
            Symbols.Stm32HaveTim232Bits.Raw = "y";
            Symbols.Stm32HaveTim532Bits.Raw = "y";
            Symbols.Stm32HaveIpUsartV4.Value = true;
            if (Symbols.Stm32HaveUsbdev.Value)
            {
                Symbols.Stm32HaveIpUsbdevM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveUsbfs.Value)
            {
                Symbols.Stm32HaveIpUsbfsM3m4V1.Value = true;
            }
            if (Symbols.Stm32HaveOtgfs.Value)
            {
                Symbols.Stm32HaveIpOtgfsM3m4V1.Value = true;
            }
            Symbols.Stm32HaveIpWdgM3m4V1.Value = true;
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Stm32HaveDmamux.Value = true;
            Symbols.Stm32HaveIpDbgmcuM3m4V3.Value = true;
            Symbols.Stm32HaveIpAdcM3m4V2.Value = true;
            Symbols.Stm32HaveIpCompM3m4V2.Value = true;
            Symbols.Stm32HaveIpDacM3m4V2.Value = true;
            Symbols.Stm32HaveIpDmaV1.Value = true;
            Symbols.Stm32HaveIpI2cM3m4V2.Value = true;
            Symbols.Stm32HaveIpTimersM3m4V3.Value = true;
        }

        Stm32Stm32g4Cat2 = this.Config<bool>("STM32_STM32G4_CAT2")
            .Default(false);

        Stm32Stm32g4Cat3 = this.Config<bool>("STM32_STM32G4_CAT3")
            .Default(false);

        Stm32Stm32g4Cat4 = this.Config<bool>("STM32_STM32G4_CAT4")
            .Default(false);

        Stm32Stm32g4xxk = this.Config<bool>("STM32_STM32G4XXK")
            .Default(false);

        Stm32Stm32g4xxc = this.Config<bool>("STM32_STM32G4XXC")
            .Default(false);

        Stm32Stm32g4xxr = this.Config<bool>("STM32_STM32G4XXR")
            .Default(false);

        Stm32Stm32g4xxm = this.Config<bool>("STM32_STM32G4XXM")
            .Default(false);

        Stm32Stm32g4xxv = this.Config<bool>("STM32_STM32G4XXV")
            .Default(false);

        Stm32Stm32g4xxp = this.Config<bool>("STM32_STM32G4XXP")
            .Default(false);

        Stm32Stm32g4xxq = this.Config<bool>("STM32_STM32G4XXQ")
            .Default(false);

        Stm32Stm32g43xx = this.Config<bool>("STM32_STM32G43XX")
            .Default(false);
        if (Symbols.Stm32Stm32g43xx.Value)
        {
            Symbols.Stm32Stm32g4xxx.Value = true;
            Symbols.Stm32Stm32g4Cat2.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveComp3.Value = true;
            Symbols.Stm32HaveComp4.Value = true;
            Symbols.Stm32HaveCordic.Value = true;
            Symbols.Stm32HaveCrs.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveDac3.Value = true;
            Symbols.Stm32HaveFmac.Value = true;
            Symbols.Stm32HaveFdcan1.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveLptim1.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
            Symbols.Stm32HaveOpamp1.Value = true;
            Symbols.Stm32HaveOpamp2.Value = true;
            Symbols.Stm32HaveOpamp3.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveUcpd.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        Stm32Stm32g431k = this.Config<bool>("STM32_STM32G431K")
            .Default(false);

        Stm32Stm32g431c = this.Config<bool>("STM32_STM32G431C")
            .Default(false);
        if (Symbols.Stm32Stm32g431c.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
        }

        Stm32Stm32g431r = this.Config<bool>("STM32_STM32G431R")
            .Default(false);
        if (Symbols.Stm32Stm32g431r.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
        }

        Stm32Stm32g431m = this.Config<bool>("STM32_STM32G431M")
            .Default(false);
        if (Symbols.Stm32Stm32g431m.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
        }

        Stm32Stm32g431v = this.Config<bool>("STM32_STM32G431V")
            .Default(false);
        if (Symbols.Stm32Stm32g431v.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
        }

        Stm32Stm32g47xx = this.Config<bool>("STM32_STM32G47XX")
            .Default(false);
        if (Symbols.Stm32Stm32g47xx.Value)
        {
            Symbols.Stm32Stm32g4xxx.Value = true;
            Symbols.Stm32Stm32g4Cat3.Value = true;
            Symbols.Stm32HaveAdc2.Value = true;
            Symbols.Stm32HaveAdc3.Value = true;
            Symbols.Stm32HaveAdc4.Value = true;
            Symbols.Stm32HaveAdc5.Value = true;
            Symbols.Stm32HaveCcm.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveComp3.Value = true;
            Symbols.Stm32HaveComp4.Value = true;
            Symbols.Stm32HaveComp5.Value = true;
            Symbols.Stm32HaveComp6.Value = true;
            Symbols.Stm32HaveComp7.Value = true;
            Symbols.Stm32HaveCordic.Value = true;
            Symbols.Stm32HaveCrs.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveDac2.Value = true;
            Symbols.Stm32HaveDac3.Value = true;
            Symbols.Stm32HaveDac4.Value = true;
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveFsmc.Value = true;
            Symbols.Stm32HaveFmac.Value = true;
            Symbols.Stm32HaveFdcan1.Value = true;
            Symbols.Stm32HaveFdcan2.Value = true;
            Symbols.Stm32HaveHrtim1.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveI2c4.Value = true;
            Symbols.Stm32HaveI2s3.Value = true;
            Symbols.Stm32HaveLptim1.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
            Symbols.Stm32HaveOpamp1.Value = true;
            Symbols.Stm32HaveOpamp2.Value = true;
            Symbols.Stm32HaveOpamp3.Value = true;
            Symbols.Stm32HaveOpamp4.Value = true;
            Symbols.Stm32HaveOpamp5.Value = true;
            Symbols.Stm32HaveOpamp6.Value = true;
            Symbols.Stm32HaveQspi.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim20.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim5.Value = true;
            Symbols.Stm32HaveTim8.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUcpd.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        Stm32Stm32g474c = this.Config<bool>("STM32_STM32G474C")
            .Default(false);
        if (Symbols.Stm32Stm32g474c.Value)
        {
            Symbols.Stm32HaveFdcan3.Value = true;
        }

        Stm32Stm32g474m = this.Config<bool>("STM32_STM32G474M")
            .Default(false);
        if (Symbols.Stm32Stm32g474m.Value)
        {
            Symbols.Stm32HaveFdcan3.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
        }

        Stm32Stm32g474r = this.Config<bool>("STM32_STM32G474R")
            .Default(false);
        if (Symbols.Stm32Stm32g474r.Value)
        {
            Symbols.Stm32HaveFdcan3.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
        }

        Stm32Stm32g474q = this.Config<bool>("STM32_STM32G474Q")
            .Default(false);
        if (Symbols.Stm32Stm32g474q.Value)
        {
            Symbols.Stm32HaveFdcan3.Value = true;
            Symbols.Stm32HaveFmc.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
        }

        Stm32Stm32g474v = this.Config<bool>("STM32_STM32G474V")
            .Default(false);
        if (Symbols.Stm32Stm32g474v.Value)
        {
            Symbols.Stm32HaveFdcan3.Value = true;
            Symbols.Stm32HaveFmc.Value = true;
            Symbols.Stm32HaveSpi4.Value = true;
            Symbols.Stm32HaveUart4.Value = true;
            Symbols.Stm32HaveUart5.Value = true;
        }

        if (Symbols.ArchChipStm32.Value)
        {
            Stm32Valueline = this.Config<bool>("STM32_VALUELINE")
                .Default(false);
            if (Symbols.Stm32Valueline.Value)
            {
                Symbols.Stm32HaveUsart3.Value = true;
                Symbols.Stm32HaveUart4.Value = true;
                Symbols.Stm32HaveUart5.Value = true;
                Symbols.Stm32HaveTim1.Value = true;
                Symbols.Stm32HaveTim5.Value = true;
                Symbols.Stm32HaveTim6.Value = true;
                Symbols.Stm32HaveTim7.Value = true;
                Symbols.Stm32HaveTim12.Value = true;
                Symbols.Stm32HaveTim13.Value = true;
                Symbols.Stm32HaveTim14.Value = true;
                Symbols.Stm32HaveTim15.Value = true;
                Symbols.Stm32HaveTim16.Value = true;
                Symbols.Stm32HaveTim17.Value = true;
                if (Stm32Highdensity.Value)
                {
                    Symbols.Stm32HaveSpi2.Value = true;
                }
                if (Stm32Highdensity.Value)
                {
                    Symbols.Stm32HaveSpi3.Value = true;
                }
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Can1.Value)
            {
                SelectedCan1AlternatePinMappings = this.Choice<Can1AlternatePinMappings>(choice =>
                {
                    choice.Prompt("CAN1 Alternate Pin Mappings");
                    choice.Default(Can1AlternatePinMappings.NoRemap);

                    choice.Option(Can1AlternatePinMappings.NoRemap, "STM32_CAN1_NO_REMAP", "No pin remapping");

                    choice.Option(Can1AlternatePinMappings.Remap1, "STM32_CAN1_REMAP1", "CAN1 alternate pin remapping #1");

                    choice.Option(Can1AlternatePinMappings.Remap2, "STM32_CAN1_REMAP2", "CAN1 alternate pin remapping #2");
                });
            }

            if (Stm32Connectivityline.Value && Symbols.Stm32Can2.Value)
            {
                Stm32Can2Remap = this.Config<bool>("STM32_CAN2_REMAP")
                    .Prompt("CAN2 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Cec.Value)
            {
                Stm32CecRemap = this.Config<bool>("STM32_CEC_REMAP")
                    .Prompt("CEC Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Connectivityline.Value && Symbols.Stm32Ethmac.Value)
            {
                Stm32EthRemap = this.Config<bool>("STM32_ETH_REMAP")
                    .Prompt("Ethernet Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32I2c1.Value)
            {
                Stm32I2c1Remap = this.Config<bool>("STM32_I2C1_REMAP")
                    .Prompt("I2C1 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Spi1.Value)
            {
                Stm32Spi1Remap = this.Config<bool>("STM32_SPI1_REMAP")
                    .Prompt("SPI1 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Spi3.Value && !Stm32Valueline.Value)
            {
                Stm32Spi3Remap = this.Config<bool>("STM32_SPI3_REMAP")
                    .Prompt("SPI3 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32I2s3.Value && !Stm32Valueline.Value)
            {
                Stm32I2s3Remap = this.Config<bool>("STM32_I2S3_REMAP")
                    .Prompt("I2S3 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim1.Value)
            {
                SelectedTim1AlternatePinMappings = this.Choice<Tim1AlternatePinMappings>(choice =>
                {
                    choice.Prompt("TIM1 Alternate Pin Mappings");
                    choice.Default(Tim1AlternatePinMappings.NoRemap);

                    choice.Option(Tim1AlternatePinMappings.NoRemap, "STM32_TIM1_NO_REMAP", "No pin remapping");

                    choice.Option(Tim1AlternatePinMappings.FullRemap, "STM32_TIM1_FULL_REMAP", "Full pin remapping");

                    choice.Option(Tim1AlternatePinMappings.PartialRemap, "STM32_TIM1_PARTIAL_REMAP", "Partial pin remapping");
                });
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim2.Value)
            {
                SelectedTim2AlternatePinMappings = this.Choice<Tim2AlternatePinMappings>(choice =>
                {
                    choice.Prompt("TIM2 Alternate Pin Mappings");
                    choice.Default(Tim2AlternatePinMappings.NoRemap);

                    choice.Option(Tim2AlternatePinMappings.NoRemap, "STM32_TIM2_NO_REMAP", "No pin remapping");

                    choice.Option(Tim2AlternatePinMappings.FullRemap, "STM32_TIM2_FULL_REMAP", "Full pin remapping");

                    choice.Option(Tim2AlternatePinMappings.PartialRemap1, "STM32_TIM2_PARTIAL_REMAP_1", "Partial pin remapping #1");

                    choice.Option(Tim2AlternatePinMappings.PartialRemap2, "STM32_TIM2_PARTIAL_REMAP_2", "Partial pin remapping #2");
                });
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim3.Value)
            {
                SelectedTim3AlternatePinMappings = this.Choice<Tim3AlternatePinMappings>(choice =>
                {
                    choice.Prompt("TIM3 Alternate Pin Mappings");
                    choice.Default(Tim3AlternatePinMappings.NoRemap);

                    choice.Option(Tim3AlternatePinMappings.NoRemap, "STM32_TIM3_NO_REMAP", "No pin remapping");

                    choice.Option(Tim3AlternatePinMappings.FullRemap, "STM32_TIM3_FULL_REMAP", "Full pin remapping");

                    choice.Option(Tim3AlternatePinMappings.PartialRemap, "STM32_TIM3_PARTIAL_REMAP", "Partial pin remapping");
                });
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim4.Value)
            {
                Stm32Tim4Remap = this.Config<bool>("STM32_TIM4_REMAP")
                    .Prompt("TIM4 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim9.Value)
            {
                Stm32Tim9Remap = this.Config<bool>("STM32_TIM9_REMAP")
                    .Prompt("TIM9 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim10.Value)
            {
                Stm32Tim10Remap = this.Config<bool>("STM32_TIM10_REMAP")
                    .Prompt("TIM10 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim11.Value)
            {
                Stm32Tim11Remap = this.Config<bool>("STM32_TIM11_REMAP")
                    .Prompt("TIM11 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim12.Value)
            {
                Stm32Tim12Remap = this.Config<bool>("STM32_TIM12_REMAP")
                    .Prompt("TIM12 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim13.Value)
            {
                Stm32Tim13Remap = this.Config<bool>("STM32_TIM13_REMAP")
                    .Prompt("TIM13 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim14.Value)
            {
                Stm32Tim14Remap = this.Config<bool>("STM32_TIM14_REMAP")
                    .Prompt("TIM14 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim15.Value)
            {
                Stm32Tim15Remap = this.Config<bool>("STM32_TIM15_REMAP")
                    .Prompt("TIM15 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim16.Value)
            {
                Stm32Tim16Remap = this.Config<bool>("STM32_TIM16_REMAP")
                    .Prompt("TIM16 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Tim17.Value)
            {
                Stm32Tim17Remap = this.Config<bool>("STM32_TIM17_REMAP")
                    .Prompt("TIM17 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Usart1.Value)
            {
                Stm32Usart1Remap = this.Config<bool>("STM32_USART1_REMAP")
                    .Prompt("USART1 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Usart2.Value)
            {
                Stm32Usart2Remap = this.Config<bool>("STM32_USART2_REMAP")
                    .Prompt("USART2 Alternate Pin Mapping")
                    .Default(false);
            }

            if (Stm32Stm32f10xx.Value && Symbols.Stm32Usart3.Value)
            {
                SelectedUsart3AlternatePinMappings = this.Choice<Usart3AlternatePinMappings>(choice =>
                {
                    choice.Prompt("USART3 Alternate Pin Mappings");
                    choice.Default(Usart3AlternatePinMappings.NoRemap);

                    choice.Option(Usart3AlternatePinMappings.NoRemap, "STM32_USART3_NO_REMAP", "No pin remapping");

                    choice.Option(Usart3AlternatePinMappings.FullRemap, "STM32_USART3_FULL_REMAP", "Full pin remapping");

                    choice.Option(Usart3AlternatePinMappings.PartialRemap, "STM32_USART3_PARTIAL_REMAP", "Partial pin remapping");
                });
            }
        }
    }
}
