using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Stm32f0l0g0;

internal sealed class Stm32f0l0g0Menu : Menu
{
    public enum StStm32f0L0G0ChipSelection { Stm32f030c6, Stm32f030c8, Stm32f030cc, Stm32f030f4, Stm32f030k6, Stm32f030r8, Stm32f030rc, Stm32f031c4, Stm32f031c6, Stm32f031e6, Stm32f031f4, Stm32f031f6, Stm32f031g4, Stm32f031g6, Stm32f031k4, Stm32f031k6, Stm32f038c6, Stm32f038e6, Stm32f038f6, Stm32f038g6, Stm32f038k6, Stm32f042c4, Stm32f042c6, Stm32f042f4, Stm32f042f6, Stm32f042g4, Stm32f042g6, Stm32f042k4, Stm32f042k6, Stm32f042t6, Stm32f048c6, Stm32f048g6, Stm32f048t6, Stm32f051c4, Stm32f051c6, Stm32f051c8, Stm32f051k4, Stm32f051k6, Stm32f051k8, Stm32f051r4, Stm32f051r6, Stm32f051r8, Stm32f051t8, Stm32f058c8, Stm32f058r8, Stm32f058t8, Stm32f070c6, Stm32f070cb, Stm32f070f6, Stm32f070rb, Stm32f071c8, Stm32f071cb, Stm32f071rb, Stm32f071v8, Stm32f071vb, Stm32f072c8, Stm32f072cb, Stm32f072r8, Stm32f072rb, Stm32f072v8, Stm32f072vb, Stm32f078cb, Stm32f078rb, Stm32f078vb, Stm32f091cb, Stm32f091cc, Stm32f091rb, Stm32f091rc, Stm32f091vb, Stm32f091vc, Stm32f098cc, Stm32f098rc, Stm32f098vc, Stm32g070cb, Stm32g070kb, Stm32g070rb, Stm32g071eb, Stm32g071g8, Stm32g071gb, Stm32g071g8xn, Stm32g071gbxn, Stm32g071k8, Stm32g071kb, Stm32g071k8xn, Stm32g071kbxn, Stm32g071c8, Stm32g071cb, Stm32g071r8, Stm32g071rb, Stm32g0b1kb, Stm32g0b1cb, Stm32g0b1rb, Stm32g0b1mb, Stm32g0b1vb, Stm32g0b1kc, Stm32g0b1cc, Stm32g0b1rc, Stm32g0b1mc, Stm32g0b1vc, Stm32g0b1ke, Stm32g0b1ce, Stm32g0b1re, Stm32g0b1ne, Stm32g0b1me, Stm32g0b1ve, Stm32l053c8, Stm32l053r8, Stm32l071k8, Stm32l071kb, Stm32l071kz, Stm32l071c8, Stm32l071cb, Stm32l071cz, Stm32l071v8, Stm32l071vb, Stm32l071vz, Stm32l071rb, Stm32l071rz, Stm32l072v8, Stm32l072vb, Stm32l072vz, Stm32l072kb, Stm32l072kz, Stm32l072cb, Stm32l072cz, Stm32l072rb, Stm32l072rz, Stm32l073v8, Stm32l073vb, Stm32l073vz, Stm32l073cb, Stm32l073cz, Stm32l073rb, Stm32l073rz, Stm32c051d8, Stm32c051f6, Stm32c051f8, Stm32c051g6, Stm32c051g8, Stm32c051k6, Stm32c051k8, Stm32c051c6, Stm32c051c8, Stm32c071f8, Stm32c071fb, Stm32c071g8, Stm32c071gb, Stm32c071k8, Stm32c071kb, Stm32c071c8, Stm32c071cb, Stm32c071r8, Stm32c071rb, Stm32c091fb, Stm32c091fc, Stm32c091ec, Stm32c091gb, Stm32c091gc, Stm32c091kb, Stm32c091kc, Stm32c091cb, Stm32c091cc, Stm32c091rb, Stm32c091rc, Stm32c092fb, Stm32c092fc, Stm32c092ec, Stm32c092gb, Stm32c092gc, Stm32c092kb, Stm32c092kc, Stm32c092cb, Stm32c092cc, Stm32c092rb, Stm32c092rc }
    public Config<bool> Stm32F0l0g0Peripherals { get; private set; } = null!;
    public Choice<StStm32f0L0G0ChipSelection> SelectedStStm32f0L0G0ChipSelection { get; private set; } = null!;
    public Config<bool> Stm32FlashOverride { get; private set; } = null!;
    public Config<bool> Stm32Stm32f0 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g0 { get; private set; } = null!;
    public Config<bool> Stm32Stm32l0 { get; private set; } = null!;
    public Config<bool> Stm32Stm32c0 { get; private set; } = null!;
    public Config<bool> Stm32Stm32f03x { get; private set; } = null!;
    public Config<bool> Stm32Stm32f04x { get; private set; } = null!;
    public Config<bool> Stm32Stm32f05x { get; private set; } = null!;
    public Config<bool> Stm32Stm32f07x { get; private set; } = null!;
    public Config<bool> Stm32Stm32f09x { get; private set; } = null!;
    public Config<bool> Stm32Stm32g030 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g031 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g03x { get; private set; } = null!;
    public Config<bool> Stm32Stm32g041 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g050 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g051 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g05x { get; private set; } = null!;
    public Config<bool> Stm32Stm32g061 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g070 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g071 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g07x { get; private set; } = null!;
    public Config<bool> Stm32Stm32g081 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g0b0 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g0b1 { get; private set; } = null!;
    public Config<bool> Stm32Stm32g0bx { get; private set; } = null!;
    public Config<bool> Stm32Stm32g0c1 { get; private set; } = null!;
    public Config<bool> Stm32Accessline { get; private set; } = null!;
    public Config<bool> Stm32Lowvoltline { get; private set; } = null!;
    public Config<bool> Stm32Usbline { get; private set; } = null!;
    public Config<bool> ArchChipStm32l053xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32l071xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32l072xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32l073xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32c051xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32c071xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32c091xx { get; private set; } = null!;
    public Config<bool> ArchChipStm32c092xx { get; private set; } = null!;

    internal Stm32f0l0g0Menu()
    {
        this.Comment("STM32F0/L0/G0 Configuration Options");

        if (Symbols.ArchChipStm32f0.Value || Symbols.ArchChipStm32l0.Value || Symbols.ArchChipStm32g0.Value || Symbols.ArchChipStm32c0.Value)
        {
            Stm32F0l0g0Peripherals = this.Config<bool>("STM32_F0L0G0_PERIPHERALS")
                .Default(true);
            if (Symbols.Stm32F0l0g0Peripherals.Value)
            {
                Symbols.Stm32HaveComp.Value = true;
                Symbols.Stm32HaveI2c1.Value = true;
                Symbols.Stm32HaveSpi1.Value = true;
                Symbols.Stm32HaveSyscfg.Value = true;
                Symbols.Stm32HaveUsart1.Value = true;
                Symbols.Stm32HaveUsart2.Value = true;
            }
        }

        if (Symbols.ArchChipStm32f0.Value || Symbols.ArchChipStm32l0.Value || Symbols.ArchChipStm32g0.Value || Symbols.ArchChipStm32c0.Value)
        {
            SelectedStStm32f0L0G0ChipSelection = this.Choice<StStm32f0L0G0ChipSelection>(choice =>
            {
                choice.Prompt("ST STM32F0/L0/G0 Chip Selection");
                choice.Default(StStm32f0L0G0ChipSelection.Stm32f051r8, when: static () => Symbols.ArchChipStm32f0.Value);
                choice.Default(StStm32f0L0G0ChipSelection.Stm32l073rz, when: static () => Symbols.ArchChipStm32l0.Value);
                choice.Default(StStm32f0L0G0ChipSelection.Stm32g071rb, when: static () => Symbols.ArchChipStm32g0.Value);
                choice.Default(StStm32f0L0G0ChipSelection.Stm32c071rb, when: static () => Symbols.ArchChipStm32c0.Value);

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030c6, "ARCH_CHIP_STM32F030C6", "STM32F030C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030c6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030c8, "ARCH_CHIP_STM32F030C8", "STM32F030C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030c8))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030cc, "ARCH_CHIP_STM32F030CC", "STM32F030CC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030cc))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030f4, "ARCH_CHIP_STM32F030F4", "STM32F030F4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030f4))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030k6, "ARCH_CHIP_STM32F030K6", "STM32F030K6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030k6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030r8, "ARCH_CHIP_STM32F030R8", "STM32F030R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030r8))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f030rc, "ARCH_CHIP_STM32F030RC", "STM32F030RC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f030rc))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031c4, "ARCH_CHIP_STM32F031C4", "STM32F031C4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031c4))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031c6, "ARCH_CHIP_STM32F031C6", "STM32F031C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031c6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031e6, "ARCH_CHIP_STM32F031E6", "STM32F031E6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031e6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031f4, "ARCH_CHIP_STM32F031F4", "STM32F031F4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031f4))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031f6, "ARCH_CHIP_STM32F031F6", "STM32F031F6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031f6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031g4, "ARCH_CHIP_STM32F031G4", "STM32F031G4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031g4))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031g6, "ARCH_CHIP_STM32F031G6", "STM32F031G6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031g6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031k4, "ARCH_CHIP_STM32F031K4", "STM32F031K4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031k4))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f031k6, "ARCH_CHIP_STM32F031K6", "STM32F031K6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f031k6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f038c6, "ARCH_CHIP_STM32F038C6", "STM32F038C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f038c6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f038e6, "ARCH_CHIP_STM32F038E6", "STM32F038E6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f038e6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f038f6, "ARCH_CHIP_STM32F038F6", "STM32F038F6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f038f6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f038g6, "ARCH_CHIP_STM32F038G6", "STM32F038G6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f038g6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f038k6, "ARCH_CHIP_STM32F038K6", "STM32F038K6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f038k6))
                    {
                        Symbols.Stm32Stm32f03x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042c4, "ARCH_CHIP_STM32F042C4", "STM32F042C4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042c4))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042c6, "ARCH_CHIP_STM32F042C6", "STM32F042C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042c6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042f4, "ARCH_CHIP_STM32F042F4", "STM32F042F4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042f4))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042f6, "ARCH_CHIP_STM32F042F6", "STM32F042F6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042f6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042g4, "ARCH_CHIP_STM32F042G4", "STM32F042G4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042g4))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042g6, "ARCH_CHIP_STM32F042G6", "STM32F042G6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042g6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042k4, "ARCH_CHIP_STM32F042K4", "STM32F042K4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042k4))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042k6, "ARCH_CHIP_STM32F042K6", "STM32F042K6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042k6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f042t6, "ARCH_CHIP_STM32F042T6", "STM32F042T6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f042t6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f048c6, "ARCH_CHIP_STM32F048C6", "STM32F048C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f048c6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f048g6, "ARCH_CHIP_STM32F048G6", "STM32F048G6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f048g6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f048t6, "ARCH_CHIP_STM32F048T6", "STM32F048T6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f048t6))
                    {
                        Symbols.Stm32Stm32f04x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051c4, "ARCH_CHIP_STM32F051C4", "STM32F051C4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051c4))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051c6, "ARCH_CHIP_STM32F051C6", "STM32F051C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051c6))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051c8, "ARCH_CHIP_STM32F051C8", "STM32F051C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051c8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051k4, "ARCH_CHIP_STM32F051K4", "STM32F051K4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051k4))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051k6, "ARCH_CHIP_STM32F051K6", "STM32F051K6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051k6))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051k8, "ARCH_CHIP_STM32F051K8", "STM32F051K8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051k8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051r4, "ARCH_CHIP_STM32F051R4", "STM32F051R4");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051r4))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051r6, "ARCH_CHIP_STM32F051R6", "STM32F051R6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051r6))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051r8, "ARCH_CHIP_STM32F051R8", "STM32F051R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051r8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f051t8, "ARCH_CHIP_STM32F051T8", "STM32F051T8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f051t8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f058c8, "ARCH_CHIP_STM32F058C8", "STM32F058C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f058c8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f058r8, "ARCH_CHIP_STM32F058R8", "STM32F058R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f058r8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f058t8, "ARCH_CHIP_STM32F058T8", "STM32F058T8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f058t8))
                    {
                        Symbols.Stm32Stm32f05x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f070c6, "ARCH_CHIP_STM32F070C6", "STM32F070C6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f070c6))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f070cb, "ARCH_CHIP_STM32F070CB", "STM32F070CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f070cb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f070f6, "ARCH_CHIP_STM32F070F6", "STM32F070F6");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f070f6))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f070rb, "ARCH_CHIP_STM32F070RB", "STM32F070RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f070rb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Valueline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f071c8, "ARCH_CHIP_STM32F071C8", "STM32F071C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f071c8))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f071cb, "ARCH_CHIP_STM32F071CB", "STM32F071CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f071cb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f071rb, "ARCH_CHIP_STM32F071RB", "STM32F071RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f071rb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f071v8, "ARCH_CHIP_STM32F071V8", "STM32F071V8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f071v8))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f071vb, "ARCH_CHIP_STM32F071VB", "STM32F071VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f071vb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072c8, "ARCH_CHIP_STM32F072C8", "STM32F072C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072c8))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072cb, "ARCH_CHIP_STM32F072CB", "STM32F072CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072cb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072r8, "ARCH_CHIP_STM32F072R8", "STM32F072R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072r8))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072rb, "ARCH_CHIP_STM32F072RB", "STM32F072RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072rb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072v8, "ARCH_CHIP_STM32F072V8", "STM32F072V8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072v8))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f072vb, "ARCH_CHIP_STM32F072VB", "STM32F072VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f072vb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Usbline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f078cb, "ARCH_CHIP_STM32F078CB", "STM32F078CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f078cb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f078rb, "ARCH_CHIP_STM32F078RB", "STM32F078RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f078rb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f078vb, "ARCH_CHIP_STM32F078VB", "STM32F078VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f078vb))
                    {
                        Symbols.Stm32Stm32f07x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091cb, "ARCH_CHIP_STM32F091CB", "STM32F091CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091cb))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091cc, "ARCH_CHIP_STM32F091CC", "STM32F091CC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091cc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091rb, "ARCH_CHIP_STM32F091RB", "STM32F091RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091rb))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091rc, "ARCH_CHIP_STM32F091RC", "STM32F091RC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091rc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091vb, "ARCH_CHIP_STM32F091VB", "STM32F091VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091vb))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f091vc, "ARCH_CHIP_STM32F091VC", "STM32F091VC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f091vc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Accessline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f098cc, "ARCH_CHIP_STM32F098CC", "STM32F098CC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f098cc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f098rc, "ARCH_CHIP_STM32F098RC", "STM32F098RC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f098rc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32f0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32f098vc, "ARCH_CHIP_STM32F098VC", "STM32F098VC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32f098vc))
                    {
                        Symbols.Stm32Stm32f09x.Value = true;
                        Symbols.Stm32Lowvoltline.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g070cb, "ARCH_CHIP_STM32G070CB", "STM32G070CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g070cb))
                    {
                        Symbols.Stm32Stm32g070.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g070kb, "ARCH_CHIP_STM32G070KB", "STM32G070KB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g070kb))
                    {
                        Symbols.Stm32Stm32g070.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g070rb, "ARCH_CHIP_STM32G070RB", "STM32G070RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g070rb))
                    {
                        Symbols.Stm32Stm32g070.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071eb, "ARCH_CHIP_STM32G071EB", "STM32G071EB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071eb))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071g8, "ARCH_CHIP_STM32G071G8", "STM32G071G8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071g8))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071gb, "ARCH_CHIP_STM32G071GB", "STM32G071GB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071gb))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071g8xn, "ARCH_CHIP_STM32G071G8XN", "STM32G071G8XN");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071g8xn))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071gbxn, "ARCH_CHIP_STM32G071GBXN", "STM32G071GBXN");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071gbxn))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071k8, "ARCH_CHIP_STM32G071K8", "STM32G071K8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071k8))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071kb, "ARCH_CHIP_STM32G071KB", "STM32G071KB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071kb))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071k8xn, "ARCH_CHIP_STM32G071K8XN", "STM32G071K8XN");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071k8xn))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071kbxn, "ARCH_CHIP_STM32G071KBXN", "STM32G071KBXN");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071kbxn))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071c8, "ARCH_CHIP_STM32G071C8", "STM32G071C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071c8))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071cb, "ARCH_CHIP_STM32G071CB", "STM32G071CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071cb))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071r8, "ARCH_CHIP_STM32G071R8", "STM32G071R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071r8))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfig8.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g071rb, "ARCH_CHIP_STM32G071RB", "STM32G071RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g071rb))
                    {
                        Symbols.Stm32Stm32g071.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1kb, "ARCH_CHIP_STM32G0B1KB", "STM32G0B1KB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1kb))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1cb, "ARCH_CHIP_STM32G0B1CB", "STM32G0B1CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1cb))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1rb, "ARCH_CHIP_STM32G0B1RB", "STM32G0B1RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1rb))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1mb, "ARCH_CHIP_STM32G0B1MB", "STM32G0B1MB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1mb))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1vb, "ARCH_CHIP_STM32G0B1VB", "STM32G0B1VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1vb))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigB.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1kc, "ARCH_CHIP_STM32G0B1KC", "STM32G0B1KC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1kc))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1cc, "ARCH_CHIP_STM32G0B1CC", "STM32G0B1CC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1cc))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1rc, "ARCH_CHIP_STM32G0B1RC", "STM32G0B1RC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1rc))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1mc, "ARCH_CHIP_STM32G0B1MC", "STM32G0B1MC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1mc))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1vc, "ARCH_CHIP_STM32G0B1VC", "STM32G0B1VC");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1vc))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigC.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1ke, "ARCH_CHIP_STM32G0B1KE", "STM32G0B1KE");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1ke))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1ce, "ARCH_CHIP_STM32G0B1CE", "STM32G0B1CE");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1ce))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1re, "ARCH_CHIP_STM32G0B1RE", "STM32G0B1RE");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1re))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1ne, "ARCH_CHIP_STM32G0B1NE", "STM32G0B1NE");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1ne))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1me, "ARCH_CHIP_STM32G0B1ME", "STM32G0B1ME");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1me))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32g0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32g0b1ve, "ARCH_CHIP_STM32G0B1VE", "STM32G0B1VE");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32g0b1ve))
                    {
                        Symbols.Stm32Stm32g0b1.Value = true;
                        Symbols.Stm32FlashConfigE.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l053c8, "ARCH_CHIP_STM32L053C8", "STM32L053C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l053c8))
                    {
                        Symbols.ArchChipStm32l053xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l053r8, "ARCH_CHIP_STM32L053R8", "STM32L053R8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l053r8))
                    {
                        Symbols.ArchChipStm32l053xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071k8, "ARCH_CHIP_STM32L071K8", "STM32L071K8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071k8))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071kb, "ARCH_CHIP_STM32L071KB", "STM32L071KB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071kb))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071kz, "ARCH_CHIP_STM32L071KZ", "STM32L071KZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071kz))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071c8, "ARCH_CHIP_STM32L071C8", "STM32L071C8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071c8))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071cb, "ARCH_CHIP_STM32L071CB", "STM32L071CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071cb))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071cz, "ARCH_CHIP_STM32L071CZ", "STM32L071CZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071cz))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071v8, "ARCH_CHIP_STM32L071V8", "STM32L071V8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071v8))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071vb, "ARCH_CHIP_STM32L071VB", "STM32L071VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071vb))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071vz, "ARCH_CHIP_STM32L071VZ", "STM32L071VZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071vz))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071rb, "ARCH_CHIP_STM32L071RB", "STM32L071RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071rb))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l071rz, "ARCH_CHIP_STM32L071RZ", "STM32L071RZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l071rz))
                    {
                        Symbols.ArchChipStm32l071xx.Value = true;
                        Symbols.Stm32HaveUsart5.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072v8, "ARCH_CHIP_STM32L072V8", "STM32L072V8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072v8))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072vb, "ARCH_CHIP_STM32L072VB", "STM32L072VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072vb))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072vz, "ARCH_CHIP_STM32L072VZ", "STM32L072VZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072vz))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072kb, "ARCH_CHIP_STM32L072KB", "STM32L072KB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072kb))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072kz, "ARCH_CHIP_STM32L072KZ", "STM32L072KZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072kz))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072cb, "ARCH_CHIP_STM32L072CB", "STM32L072CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072cb))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072cz, "ARCH_CHIP_STM32L072CZ", "STM32L072CZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072cz))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072rb, "ARCH_CHIP_STM32L072RB", "STM32L072RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072rb))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l072rz, "ARCH_CHIP_STM32L072RZ", "STM32L072RZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l072rz))
                    {
                        Symbols.ArchChipStm32l072xx.Value = true;
                        Symbols.Stm32HaveSpi2.Value = true;
                        Symbols.Stm32HaveI2c3.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073v8, "ARCH_CHIP_STM32L073V8", "STM32L073V8");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073v8))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073vb, "ARCH_CHIP_STM32L073VB", "STM32L073VB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073vb))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073vz, "ARCH_CHIP_STM32L073VZ", "STM32L073VZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073vz))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073cb, "ARCH_CHIP_STM32L073CB", "STM32L073CB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073cb))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073cz, "ARCH_CHIP_STM32L073CZ", "STM32L073CZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073cz))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073rb, "ARCH_CHIP_STM32L073RB", "STM32L073RB");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073rb))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                if (Symbols.ArchChipStm32l0.Value)
                {
                    choice.Option(StStm32f0L0G0ChipSelection.Stm32l073rz, "ARCH_CHIP_STM32L073RZ", "STM32L073RZ");
                    if (choice.Is(StStm32f0L0G0ChipSelection.Stm32l073rz))
                    {
                        Symbols.ArchChipStm32l073xx.Value = true;
                    }
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051d8, "ARCH_CHIP_STM32C051D8", "STM32C051D8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051d8))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051f6, "ARCH_CHIP_STM32C051F6", "STM32C051F6");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051f6))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig6.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051f8, "ARCH_CHIP_STM32C051F8", "STM32C051F8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051f8))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051g6, "ARCH_CHIP_STM32C051G6", "STM32C051G6");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051g6))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig6.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051g8, "ARCH_CHIP_STM32C051G8", "STM32C051G8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051g8))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051k6, "ARCH_CHIP_STM32C051K6", "STM32C051K6");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051k6))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig6.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051k8, "ARCH_CHIP_STM32C051K8", "STM32C051K8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051k8))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051c6, "ARCH_CHIP_STM32C051C6", "STM32C051C6");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051c6))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig6.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c051c8, "ARCH_CHIP_STM32C051C8", "STM32C051C8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c051c8))
                {
                    Symbols.ArchChipStm32c051xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071f8, "ARCH_CHIP_STM32C071F8", "STM32C071F8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071f8))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071fb, "ARCH_CHIP_STM32C071FB", "STM32C071FB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071fb))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071g8, "ARCH_CHIP_STM32C071G8", "STM32C071G8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071g8))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071gb, "ARCH_CHIP_STM32C071GB", "STM32C071GB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071gb))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071k8, "ARCH_CHIP_STM32C071K8", "STM32C071K8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071k8))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071kb, "ARCH_CHIP_STM32C071KB", "STM32C071KB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071kb))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071c8, "ARCH_CHIP_STM32C071C8", "STM32C071C8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071c8))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071cb, "ARCH_CHIP_STM32C071CB", "STM32C071CB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071cb))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071r8, "ARCH_CHIP_STM32C071R8", "STM32C071R8");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071r8))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfig8.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c071rb, "ARCH_CHIP_STM32C071RB", "STM32C071RB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c071rb))
                {
                    Symbols.ArchChipStm32c071xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091fb, "ARCH_CHIP_STM32C091FB", "STM32C091FB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091fb))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091fc, "ARCH_CHIP_STM32C091FC", "STM32C091FC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091fc))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091ec, "ARCH_CHIP_STM32C091EC", "STM32C091EC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091ec))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091gb, "ARCH_CHIP_STM32C091GB", "STM32C091GB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091gb))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091gc, "ARCH_CHIP_STM32C091GC", "STM32C091GC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091gc))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091kb, "ARCH_CHIP_STM32C091KB", "STM32C091KB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091kb))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091kc, "ARCH_CHIP_STM32C091KC", "STM32C091KC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091kc))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091cb, "ARCH_CHIP_STM32C091CB", "STM32C091CB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091cb))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091cc, "ARCH_CHIP_STM32C091CC", "STM32C091CC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091cc))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091rb, "ARCH_CHIP_STM32C091RB", "STM32C091RB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091rb))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c091rc, "ARCH_CHIP_STM32C091RC", "STM32C091RC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c091rc))
                {
                    Symbols.ArchChipStm32c091xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092fb, "ARCH_CHIP_STM32C092FB", "STM32C092FB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092fb))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092fc, "ARCH_CHIP_STM32C092FC", "STM32C092FC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092fc))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092ec, "ARCH_CHIP_STM32C092EC", "STM32C092EC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092ec))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092gb, "ARCH_CHIP_STM32C092GB", "STM32C092GB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092gb))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092gc, "ARCH_CHIP_STM32C092GC", "STM32C092GC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092gc))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092kb, "ARCH_CHIP_STM32C092KB", "STM32C092KB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092kb))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092kc, "ARCH_CHIP_STM32C092KC", "STM32C092KC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092kc))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092cb, "ARCH_CHIP_STM32C092CB", "STM32C092CB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092cb))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092cc, "ARCH_CHIP_STM32C092CC", "STM32C092CC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092cc))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092rb, "ARCH_CHIP_STM32C092RB", "STM32C092RB");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092rb))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigB.Value = true;
                }

                choice.Option(StStm32f0L0G0ChipSelection.Stm32c092rc, "ARCH_CHIP_STM32C092RC", "STM32C092RC");
                if (choice.Is(StStm32f0L0G0ChipSelection.Stm32c092rc))
                {
                    Symbols.ArchChipStm32c092xx.Value = true;
                    Symbols.Stm32FlashConfigC.Value = true;
                }
            });
        }

        Stm32FlashOverride = this.Config<bool>("STM32_FLASH_OVERRIDE")
            .Prompt("Override Flash Designator")
            .Default(false);

        Stm32Stm32f0 = this.Config<bool>("STM32_STM32F0")
            .Default(false);
        if (Symbols.Stm32Stm32f0.Value)
        {
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim14.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveIpUsartV1.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
        }

        Stm32Stm32g0 = this.Config<bool>("STM32_STM32G0")
            .Default(false);
        if (Symbols.Stm32Stm32g0.Value)
        {
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveAdc1.Value = true;
            Symbols.Stm32HaveUsartRxfifoThreshold.Value = true;
            Symbols.Stm32HaveIpAdcM0V1.Value = true;
            Symbols.Stm32HaveIpTimersM0V1.Value = true;
            Symbols.Stm32HaveIpWdgM0V1.Value = true;
            Symbols.Stm32HaveDmamux.Value = true;
            Symbols.Stm32HaveIpUsartV2.Value = true;
            Symbols.Stm32HaveIpExtiV2.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim14.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.ArchHaveProgmem.Value = true;
        }

        Stm32Stm32l0 = this.Config<bool>("STM32_STM32L0")
            .Default(false);
        if (Symbols.Stm32Stm32l0.Value)
        {
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveAdc1.Value = true;
            Symbols.Stm32HaveIpAdcM0V1.Value = true;
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32Energylite.Value = true;
            Symbols.Stm32HaveLcd.Value = true;
            Symbols.Stm32HaveVrefint.Value = true;
            Symbols.Stm32HaveIpUsartV1.Value = true;
            Symbols.Stm32HaveIpExtiV1.Value = true;
        }

        Stm32Stm32c0 = this.Config<bool>("STM32_STM32C0")
            .Default(false);
        if (Symbols.Stm32Stm32c0.Value)
        {
            Symbols.Stm32HavePwr.Value = true;
            Symbols.Stm32HaveUsartRxfifoThreshold.Value = true;
            Symbols.Stm32HaveDma1.Value = true;
            Symbols.Stm32HaveIpWdgM0V1.Value = true;
            Symbols.Stm32HaveAdc1.Value = true;
            Symbols.Stm32HaveIpAdcM0V1.Value = true;
            Symbols.Stm32HaveIpTimersM0V1.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveDmamux.Value = true;
            Symbols.Stm32HaveIpUsartV2.Value = true;
            Symbols.Stm32HaveIpExtiV2.Value = true;
            Symbols.Stm32HaveTim1.Value = true;
            Symbols.Stm32HaveTim2.Value = true;
            Symbols.Stm32HaveTim3.Value = true;
            Symbols.Stm32HaveTim14.Value = true;
            Symbols.Stm32HaveTim16.Value = true;
            Symbols.Stm32HaveTim17.Value = true;
            Symbols.ArchHaveProgmem.Value = true;
        }

        Stm32Stm32f03x = this.Config<bool>("STM32_STM32F03X")
            .Default(false);
        if (Symbols.Stm32Stm32f03x.Value)
        {
            Symbols.Stm32Stm32f0.Value = true;
        }

        Stm32Stm32f04x = this.Config<bool>("STM32_STM32F04X")
            .Default(false);
        if (Symbols.Stm32Stm32f04x.Value)
        {
            Symbols.Stm32Stm32f0.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
        }

        Stm32Stm32f05x = this.Config<bool>("STM32_STM32F05X")
            .Default(false);
        if (Symbols.Stm32Stm32f05x.Value)
        {
            Symbols.Stm32Stm32f0.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
        }

        Stm32Stm32f07x = this.Config<bool>("STM32_STM32F07X")
            .Default(false);
        if (Symbols.Stm32Stm32f07x.Value)
        {
            Symbols.Stm32Stm32f0.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
        }

        Stm32Stm32f09x = this.Config<bool>("STM32_STM32F09X")
            .Default(false);
        if (Symbols.Stm32Stm32f09x.Value)
        {
            Symbols.Stm32Stm32f0.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
        }

        Stm32Stm32g030 = this.Config<bool>("STM32_STM32G030")
            .Default(false);
        if (Symbols.Stm32Stm32g030.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g03x.Value = true;
        }

        Stm32Stm32g031 = this.Config<bool>("STM32_STM32G031")
            .Default(false);
        if (Symbols.Stm32Stm32g031.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g03x.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g03x = this.Config<bool>("STM32_STM32G03X")
            .Default(false);

        Stm32Stm32g041 = this.Config<bool>("STM32_STM32G041")
            .Default(false);
        if (Symbols.Stm32Stm32g041.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveAes.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g050 = this.Config<bool>("STM32_STM32G050")
            .Default(false);
        if (Symbols.Stm32Stm32g050.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g05x.Value = true;
        }

        Stm32Stm32g051 = this.Config<bool>("STM32_STM32G051")
            .Default(false);
        if (Symbols.Stm32Stm32g051.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g05x.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g05x = this.Config<bool>("STM32_STM32G05X")
            .Default(false);
        if (Symbols.Stm32Stm32g05x.Value)
        {
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
        }

        Stm32Stm32g061 = this.Config<bool>("STM32_STM32G061")
            .Default(false);
        if (Symbols.Stm32Stm32g061.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveAes.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g070 = this.Config<bool>("STM32_STM32G070")
            .Default(false);
        if (Symbols.Stm32Stm32g070.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g07x.Value = true;
        }

        Stm32Stm32g071 = this.Config<bool>("STM32_STM32G071")
            .Default(false);
        if (Symbols.Stm32Stm32g071.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g07x.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveCec.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g07x = this.Config<bool>("STM32_STM32G07X")
            .Default(false);
        if (Symbols.Stm32Stm32g07x.Value)
        {
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveUcpd1.Value = true;
            Symbols.Stm32HaveUcpd2.Value = true;
        }

        Stm32Stm32g081 = this.Config<bool>("STM32_STM32G081")
            .Default(false);
        if (Symbols.Stm32Stm32g081.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveAes.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveUcpd1.Value = true;
            Symbols.Stm32HaveUcpd2.Value = true;
            Symbols.Stm32HaveCec.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
        }

        Stm32Stm32g0b0 = this.Config<bool>("STM32_STM32G0B0")
            .Default(false);
        if (Symbols.Stm32Stm32g0b0.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g0bx.Value = true;
        }

        Stm32Stm32g0b1 = this.Config<bool>("STM32_STM32G0B1")
            .Default(false);
        if (Symbols.Stm32Stm32g0b1.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32Stm32g0bx.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveComp3.Value = true;
            Symbols.Stm32HaveFdcan1.Value = true;
            Symbols.Stm32HaveFdcan2.Value = true;
            Symbols.Stm32HaveCec.Value = true;
        }

        Stm32Stm32g0bx = this.Config<bool>("STM32_STM32G0BX")
            .Default(false);
        if (Symbols.Stm32Stm32g0bx.Value)
        {
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveLpuart1.Value = true;
            Symbols.Stm32HaveLpuart2.Value = true;
            Symbols.Stm32HaveCrs.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s2.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveUcpd1.Value = true;
            Symbols.Stm32HaveUcpd2.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
        }

        Stm32Stm32g0c1 = this.Config<bool>("STM32_STM32G0C1")
            .Default(false);
        if (Symbols.Stm32Stm32g0c1.Value)
        {
            Symbols.Stm32Stm32g0.Value = true;
            Symbols.Stm32HaveDma2.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveUsart6.Value = true;
            Symbols.Stm32HaveCrs.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveAes.Value = true;
            Symbols.Stm32HaveDac1.Value = true;
            Symbols.Stm32HaveComp1.Value = true;
            Symbols.Stm32HaveComp2.Value = true;
            Symbols.Stm32HaveComp3.Value = true;
            Symbols.Stm32HaveTim4.Value = true;
            Symbols.Stm32HaveTim6.Value = true;
            Symbols.Stm32HaveTim7.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveSpi3.Value = true;
            Symbols.Stm32HaveI2s2.Value = true;
            Symbols.Stm32HaveLpuart2.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
            Symbols.Stm32HaveUcpd1.Value = true;
            Symbols.Stm32HaveUcpd2.Value = true;
            Symbols.Stm32HaveFdcan1.Value = true;
            Symbols.Stm32HaveFdcan2.Value = true;
            Symbols.Stm32HaveCec.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
        }

        Stm32Accessline = this.Config<bool>("STM32_ACCESSLINE")
            .Default(false);
        if (Symbols.Stm32Accessline.Value)
        {
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
        }

        Stm32Lowvoltline = this.Config<bool>("STM32_LOWVOLTLINE")
            .Default(false);
        if (Symbols.Stm32Lowvoltline.Value)
        {
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
        }

        Stm32Usbline = this.Config<bool>("STM32_USBLINE")
            .Default(false);
        if (Symbols.Stm32Usbline.Value)
        {
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveCan1.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        ArchChipStm32l053xx = this.Config<bool>("ARCH_CHIP_STM32L053XX");
        if (Symbols.ArchChipStm32l053xx.Value)
        {
            Symbols.Stm32Stm32l0.Value = true;
        }

        ArchChipStm32l071xx = this.Config<bool>("ARCH_CHIP_STM32L071XX");
        if (Symbols.ArchChipStm32l071xx.Value)
        {
            Symbols.Stm32Stm32l0.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
        }

        ArchChipStm32l072xx = this.Config<bool>("ARCH_CHIP_STM32L072XX");
        if (Symbols.ArchChipStm32l072xx.Value)
        {
            Symbols.Stm32Stm32l0.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        ArchChipStm32l073xx = this.Config<bool>("ARCH_CHIP_STM32L073XX");
        if (Symbols.ArchChipStm32l073xx.Value)
        {
            Symbols.Stm32Stm32l0.Value = true;
            Symbols.Stm32HaveRng.Value = true;
            Symbols.Stm32HaveHsi48.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveUsart5.Value = true;
            Symbols.Stm32HaveSpi2.Value = true;
            Symbols.Stm32HaveI2c2.Value = true;
            Symbols.Stm32HaveI2c3.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        ArchChipStm32c051xx = this.Config<bool>("ARCH_CHIP_STM32C051XX");
        if (Symbols.ArchChipStm32c051xx.Value)
        {
            Symbols.Stm32Stm32c0.Value = true;
        }

        ArchChipStm32c071xx = this.Config<bool>("ARCH_CHIP_STM32C071XX");
        if (Symbols.ArchChipStm32c071xx.Value)
        {
            Symbols.Stm32Stm32c0.Value = true;
            Symbols.Stm32HaveUsbdev.Value = true;
        }

        ArchChipStm32c091xx = this.Config<bool>("ARCH_CHIP_STM32C091XX");
        if (Symbols.ArchChipStm32c091xx.Value)
        {
            Symbols.Stm32Stm32c0.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveTim15.Value = true;
        }

        ArchChipStm32c092xx = this.Config<bool>("ARCH_CHIP_STM32C092XX");
        if (Symbols.ArchChipStm32c092xx.Value)
        {
            Symbols.Stm32Stm32c0.Value = true;
            Symbols.Stm32HaveUsart3.Value = true;
            Symbols.Stm32HaveUsart4.Value = true;
            Symbols.Stm32HaveFdcan1.Value = true;
        }
    }
}
