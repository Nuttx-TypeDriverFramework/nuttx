using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samd2l2;

internal sealed class Samd2l2Menu : Menu
{
    public enum AtmelSamdLChipSelection { Samd20e14, Samd20e15, Samd20e16, Samd20e17, Samd20e18, Samd20g14, Samd20g15, Samd20g16, Samd20g17, Samd20g18, Samd20j14, Samd20j15, Samd20j16, Samd20j17, Samd20j18, Samd21e15a, Samd21e15b, Samd21e16a, Samd21e16b, Samd21e17a, Samd21e18a, Samd21g15a, Samd21g15b, Samd21g16a, Samd21g16b, Samd21g17a, Samd21g18a, Samd21j15a, Samd21j15b, Samd21j16a, Samd21j16b, Samd21j17a, Samd21j18a, Saml21e15, Saml21e16, Saml21e17, Saml21e18, Saml21g16, Saml21g17, Saml21g18, Saml21j16, Saml21j17, Saml21j18 }
    public enum Sercom0Mode { Isi2c, Isspi, Isusart }
    public enum Sercom1Mode { Isi2c, Isspi, Isusart }
    public enum Sercom2Mode { Isi2c, Isspi, Isusart }
    public enum Sercom3Mode { Isi2c, Isspi, Isusart }
    public enum Sercom4Mode { Isi2c, Isspi, Isusart }
    public enum Sercom5Mode { Isi2c, Isspi, Isusart }
    public Choice<AtmelSamdLChipSelection> SelectedAtmelSamdLChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilySamd20 { get; private set; } = null!;
    public Config<bool> ArchFamilySamd20e { get; private set; } = null!;
    public Config<bool> ArchFamilySamd20g { get; private set; } = null!;
    public Config<bool> ArchFamilySamd20j { get; private set; } = null!;
    public Config<bool> ArchFamilySamd21 { get; private set; } = null!;
    public Config<bool> ArchFamilySamd21e { get; private set; } = null!;
    public Config<bool> ArchFamilySamd21g { get; private set; } = null!;
    public Config<bool> ArchFamilySamd21j { get; private set; } = null!;
    public Config<bool> ArchFamilySaml21 { get; private set; } = null!;
    public Config<bool> ArchFamilySaml21e { get; private set; } = null!;
    public Config<bool> ArchFamilySaml21g { get; private set; } = null!;
    public Config<bool> ArchFamilySaml21j { get; private set; } = null!;
    public Samd2l2SamdLPeripheralSupportMenu SamdLPeripheralSupport { get; private set; } = null!;
    public Config<int> Samd2l2DmacNdesc { get; private set; } = null!;
    public Choice<Sercom0Mode> SelectedSercom0Mode { get; private set; } = null!;
    public Config<bool> Usart0Rs485mode { get; private set; } = null!;
    public Config<int> Usart0Rs485DirPolarity { get; private set; } = null!;
    public Choice<Sercom1Mode> SelectedSercom1Mode { get; private set; } = null!;
    public Config<bool> Usart1Rs485mode { get; private set; } = null!;
    public Config<int> Usart1Rs485DirPolarity { get; private set; } = null!;
    public Choice<Sercom2Mode> SelectedSercom2Mode { get; private set; } = null!;
    public Config<bool> Usart2Rs485mode { get; private set; } = null!;
    public Config<int> Usart2Rs485DirPolarity { get; private set; } = null!;
    public Choice<Sercom3Mode> SelectedSercom3Mode { get; private set; } = null!;
    public Config<bool> Usart3Rs485mode { get; private set; } = null!;
    public Config<int> Usart3Rs485DirPolarity { get; private set; } = null!;
    public Choice<Sercom4Mode> SelectedSercom4Mode { get; private set; } = null!;
    public Config<bool> Usart4Rs485mode { get; private set; } = null!;
    public Config<int> Usart4Rs485DirPolarity { get; private set; } = null!;
    public Choice<Sercom5Mode> SelectedSercom5Mode { get; private set; } = null!;
    public Config<bool> Usart5Rs485mode { get; private set; } = null!;
    public Config<int> Usart5Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Samd2l2HaveSpi { get; private set; } = null!;
    public Samd2l2SpiOptionsMenu SpiOptions { get; private set; } = null!;
    public Config<bool> Samd2l2HaveI2c { get; private set; } = null!;
    public Samd2l2I2cOptionsMenu I2cOptions { get; private set; } = null!;
    public Samd2l2UsbOptionsMenu UsbOptions { get; private set; } = null!;

    internal Samd2l2Menu()
    {
        this.Comment("Atmel SAMD/L Configuration Options");

        if (Symbols.ArchChipSamd2x.Value || Symbols.ArchChipSaml2x.Value)
        {
            SelectedAtmelSamdLChipSelection = this.Choice<AtmelSamdLChipSelection>(choice =>
            {
                choice.Prompt("Atmel SAMD/L Chip Selection");
                choice.Default(AtmelSamdLChipSelection.Samd20j18, when: static () => Symbols.ArchChipSamd2x.Value);
                choice.Default(AtmelSamdLChipSelection.Samd21j18a, when: static () => Symbols.ArchChipSaml2x.Value);

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20e14, "ARCH_CHIP_SAMD20E14", "SAMD20E14")
                        .Help("Flash 16KB SRAM 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20e14))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20e15, "ARCH_CHIP_SAMD20E15", "SAMD20E15")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20e15))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20e16, "ARCH_CHIP_SAMD20E16", "SAMD20E16")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20e16))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20e17, "ARCH_CHIP_SAMD20E17", "SAMD20E17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20e17))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20e18, "ARCH_CHIP_SAMD20E18", "SAMD20E18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20e18))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20g14, "ARCH_CHIP_SAMD20G14", "SAMD20G14")
                        .Help("Flash 16KB SRAM 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20g14))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20g15, "ARCH_CHIP_SAMD20G15", "SAMD20G15")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20g15))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20g16, "ARCH_CHIP_SAMD20G16", "SAMD20G16")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20g16))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20g17, "ARCH_CHIP_SAMD20G17", "SAMD20G17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20g17))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20g18, "ARCH_CHIP_SAMD20G18", "SAMD20G18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20g18))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20j14, "ARCH_CHIP_SAMD20J14", "SAMD20J14")
                        .Help("Flash 16KB SRAM 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20j14))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20j15, "ARCH_CHIP_SAMD20J15", "SAMD20J15")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20j15))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20j16, "ARCH_CHIP_SAMD20J16", "SAMD20J16")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20j16))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20j17, "ARCH_CHIP_SAMD20J17", "SAMD20J17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20j17))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd20j18, "ARCH_CHIP_SAMD20J18", "SAMD20J18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd20j18))
                    {
                        Symbols.ArchFamilySamd20.Value = true;
                        Symbols.ArchFamilySamd20j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e15a, "ARCH_CHIP_SAMD21E15A", "SAMD21E15A")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e15a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e15b, "ARCH_CHIP_SAMD21E15B", "SAMD21E15B")
                        .Help("Flash 32KB SRAM 4KB RWW FLASH 1KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e15b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e16a, "ARCH_CHIP_SAMD21E16A", "SAMD21E16A")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e16a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e16b, "ARCH_CHIP_SAMD21E16B", "SAMD21E16B")
                        .Help("Flash 64KB SRAM 8KB RWW FLASH 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e16b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e17a, "ARCH_CHIP_SAMD21E17A", "SAMD21E17A")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e17a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21e18a, "ARCH_CHIP_SAMD21E18A", "SAMD21E18A")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21e18a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g15a, "ARCH_CHIP_SAMD21G15A", "SAMD21G15A")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g15a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g15b, "ARCH_CHIP_SAMD21G15B", "SAMD21G15B")
                        .Help("Flash 32KB SRAM 4KB RWW FLASH 1KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g15b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g16a, "ARCH_CHIP_SAMD21G16A", "SAMD21G16A")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g16a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g16b, "ARCH_CHIP_SAMD21G16B", "SAMD21G16B")
                        .Help("Flash 64KB SRAM 8KB RWW FLASH 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g16b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g17a, "ARCH_CHIP_SAMD21G17A", "SAMD21G17A")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g17a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21g18a, "ARCH_CHIP_SAMD21G18A", "SAMD21G18A")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21g18a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j15a, "ARCH_CHIP_SAMD21J15A", "SAMD21J15A")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j15a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j15b, "ARCH_CHIP_SAMD21J15B", "SAMD21J15B")
                        .Help("Flash 32KB SRAM 4KB RWW FLASH 1KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j15b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j16a, "ARCH_CHIP_SAMD21J16A", "SAMD21J16A")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j16a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j16b, "ARCH_CHIP_SAMD21J16B", "SAMD21J16B")
                        .Help("Flash 64KB SRAM 8KB RWW FLASH 2KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j16b))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j17a, "ARCH_CHIP_SAMD21J17A", "SAMD21J17A")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j17a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Samd21j18a, "ARCH_CHIP_SAMD21J18A", "SAMD21J18A")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Samd21j18a))
                    {
                        Symbols.ArchFamilySamd21.Value = true;
                        Symbols.ArchFamilySamd21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21e15, "ARCH_CHIP_SAML21E15", "SAML21E15")
                        .Help("Flash 32KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21e15))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21e16, "ARCH_CHIP_SAML21E16", "SAML21E16")
                        .Help("Flash 64KB SRAM 8KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21e16))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21e17, "ARCH_CHIP_SAML21E17", "SAML21E17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21e17))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21e18, "ARCH_CHIP_SAML21E18", "SAML21E18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21e18))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21e.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21g16, "ARCH_CHIP_SAML21G16", "SAML21G16")
                        .Help("Flash 64KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21g16))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21g17, "ARCH_CHIP_SAML21G17", "SAML21G17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21g17))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21g18, "ARCH_CHIP_SAML21G18", "SAML21G18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21g18))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21g.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21j16, "ARCH_CHIP_SAML21J16", "SAML21J16")
                        .Help("Flash 64KB SRAM 4KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21j16))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21j17, "ARCH_CHIP_SAML21J17", "SAML21J17")
                        .Help("Flash 128KB SRAM 16KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21j17))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21j.Value = true;
                    }
                }

                if (Symbols.ArchChipSaml2x.Value)
                {
                    choice.Option(AtmelSamdLChipSelection.Saml21j18, "ARCH_CHIP_SAML21J18", "SAML21J18")
                        .Help("Flash 256KB SRAM 32KB");
                    if (choice.Is(AtmelSamdLChipSelection.Saml21j18))
                    {
                        Symbols.ArchFamilySaml21.Value = true;
                        Symbols.ArchFamilySaml21j.Value = true;
                    }
                }
            });
        }

        ArchFamilySamd20 = this.Config<bool>("ARCH_FAMILY_SAMD20")
            .Default(false);
        if (Symbols.ArchFamilySamd20.Value)
        {
            Symbols.Samd2l2HaveTc2.Value = true;
            Symbols.Samd2l2HaveTc3.Value = true;
            Symbols.Samd2l2HaveTc5.Value = true;
        }

        ArchFamilySamd20e = this.Config<bool>("ARCH_FAMILY_SAMD20E")
            .Default(false);

        ArchFamilySamd20g = this.Config<bool>("ARCH_FAMILY_SAMD20G")
            .Default(false);
        if (Symbols.ArchFamilySamd20g.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
        }

        ArchFamilySamd20j = this.Config<bool>("ARCH_FAMILY_SAMD20J")
            .Default(false);
        if (Symbols.ArchFamilySamd20j.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
            Symbols.Samd2l2HaveTc6.Value = true;
            Symbols.Samd2l2HaveTc7.Value = true;
        }

        ArchFamilySamd21 = this.Config<bool>("ARCH_FAMILY_SAMD21")
            .Default(false);
        if (Symbols.ArchFamilySamd21.Value)
        {
            Symbols.Samd2l2HaveDmac.Value = true;
            Symbols.Samd2l2HaveUsb.Value = true;
        }

        ArchFamilySamd21e = this.Config<bool>("ARCH_FAMILY_SAMD21E")
            .Default(false);

        ArchFamilySamd21g = this.Config<bool>("ARCH_FAMILY_SAMD21G")
            .Default(false);
        if (Symbols.ArchFamilySamd21g.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
        }

        ArchFamilySamd21j = this.Config<bool>("ARCH_FAMILY_SAMD21J")
            .Default(false);
        if (Symbols.ArchFamilySamd21j.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
            Symbols.Samd2l2HaveTc2.Value = true;
            Symbols.Samd2l2HaveTc3.Value = true;
            Symbols.Samd2l2HaveTc5.Value = true;
        }

        ArchFamilySaml21 = this.Config<bool>("ARCH_FAMILY_SAML21")
            .Default(false);
        if (Symbols.ArchFamilySaml21.Value)
        {
            Symbols.Samd2l2HaveDmac.Value = true;
            Symbols.Samd2l2HaveUsb.Value = true;
        }

        ArchFamilySaml21e = this.Config<bool>("ARCH_FAMILY_SAML21E")
            .Default(false);

        ArchFamilySaml21g = this.Config<bool>("ARCH_FAMILY_SAML21G")
            .Default(false);
        if (Symbols.ArchFamilySaml21g.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
        }

        ArchFamilySaml21j = this.Config<bool>("ARCH_FAMILY_SAML21J")
            .Default(false);
        if (Symbols.ArchFamilySaml21j.Value)
        {
            Symbols.Samd2l2HaveSercom4.Value = true;
            Symbols.Samd2l2HaveSercom5.Value = true;
            Symbols.Samd2l2HaveTc2.Value = true;
            Symbols.Samd2l2HaveTc3.Value = true;
            Symbols.Samd2l2HaveTc5.Value = true;
        }

        SamdLPeripheralSupport = this.Add(new Samd2l2SamdLPeripheralSupportMenu());

        if (Symbols.Samd2l2Dmac.Value)
        {
            Samd2l2DmacNdesc = this.Config<int>("SAMD2L2_DMAC_NDESC")
                .Prompt("Number of additional DMA Descriptors")
                .Default(0)
                .Help("This provides the number of additional DMA descriptors that can be\nuse to support multi-linked DMA transfers.  A minimum of 16\ndescriptors will always be allocated (16 for the base descriptor which\noverlap the writeback descriptors).  If this value is set to zero,\nthen only single block DMA transfers can be supported.\n\nEach additional DMA descriptor will require 16-bytes for LPRAM\nmemory.");
        }

        if (Symbols.Samd2l2Sercom0.Value)
        {
            SelectedSercom0Mode = this.Choice<Sercom0Mode>(choice =>
            {
                choice.Prompt("SERCOM0 mode");
                choice.Default(Sercom0Mode.Isusart);

                choice.Option(Sercom0Mode.Isi2c, "SAMD2L2_SERCOM0_ISI2C", "I2C");
                if (choice.Is(Sercom0Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom0Mode.Isspi, "SAMD2L2_SERCOM0_ISSPI", "SPI");
                if (choice.Is(Sercom0Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom0Mode.Isusart, "SAMD2L2_SERCOM0_ISUSART", "USART");
                if (choice.Is(Sercom0Mode.Isusart))
                {
                    Symbols.Usart0Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart0Serialdriver.Value)
        {
            Usart0Rs485mode = this.Config<bool>("USART0_RS485MODE")
                .Prompt("RS-485 on USART0")
                .Default(false)
                .Help("Enable RS-485 interface on USART0. Your board config will have to\nprovide GPIO_USART0_RS485_DIR pin definition. Currently it cannot be\nused with USART0_RXDMA.");

            if (Usart0Rs485mode.Value)
            {
                Usart0Rs485DirPolarity = this.Config<int>("USART0_RS485_DIR_POLARITY")
                    .Prompt("USART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART0. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        if (Symbols.Samd2l2Sercom1.Value)
        {
            SelectedSercom1Mode = this.Choice<Sercom1Mode>(choice =>
            {
                choice.Prompt("SERCOM1 mode");
                choice.Default(Sercom1Mode.Isusart);

                choice.Option(Sercom1Mode.Isi2c, "SAMD2L2_SERCOM1_ISI2C", "I2C");
                if (choice.Is(Sercom1Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom1Mode.Isspi, "SAMD2L2_SERCOM1_ISSPI", "SPI");
                if (choice.Is(Sercom1Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom1Mode.Isusart, "SAMD2L2_SERCOM1_ISUSART", "USART");
                if (choice.Is(Sercom1Mode.Isusart))
                {
                    Symbols.Usart1Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart1Serialdriver.Value)
        {
            Usart1Rs485mode = this.Config<bool>("USART1_RS485MODE")
                .Prompt("RS-485 on USART1")
                .Default(false)
                .Help("Enable RS-485 interface on USART1. Your board config will have to\nprovide GPIO_USART1_RS485_DIR pin definition. Currently it cannot be\nused with USART1_RXDMA.");

            if (Usart1Rs485mode.Value)
            {
                Usart1Rs485DirPolarity = this.Config<int>("USART1_RS485_DIR_POLARITY")
                    .Prompt("USART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        if (Symbols.Samd2l2Sercom2.Value)
        {
            SelectedSercom2Mode = this.Choice<Sercom2Mode>(choice =>
            {
                choice.Prompt("SERCOM2 mode");
                choice.Default(Sercom2Mode.Isusart);

                choice.Option(Sercom2Mode.Isi2c, "SAMD2L2_SERCOM2_ISI2C", "I2C");
                if (choice.Is(Sercom2Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom2Mode.Isspi, "SAMD2L2_SERCOM2_ISSPI", "SPI");
                if (choice.Is(Sercom2Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom2Mode.Isusart, "SAMD2L2_SERCOM2_ISUSART", "USART");
                if (choice.Is(Sercom2Mode.Isusart))
                {
                    Symbols.Usart2Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart2Serialdriver.Value)
        {
            Usart2Rs485mode = this.Config<bool>("USART2_RS485MODE")
                .Prompt("RS-485 on USART2")
                .Default(false)
                .Help("Enable RS-485 interface on USART2. Your board config will have to\nprovide GPIO_USART2_RS485_DIR pin definition. Currently it cannot be\nused with USART2_RXDMA.");

            if (Usart2Rs485mode.Value)
            {
                Usart2Rs485DirPolarity = this.Config<int>("USART2_RS485_DIR_POLARITY")
                    .Prompt("USART2 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART2. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        if (Symbols.Samd2l2Sercom3.Value)
        {
            SelectedSercom3Mode = this.Choice<Sercom3Mode>(choice =>
            {
                choice.Prompt("SERCOM3 mode");
                choice.Default(Sercom3Mode.Isusart);

                choice.Option(Sercom3Mode.Isi2c, "SAMD2L2_SERCOM3_ISI2C", "I2C");
                if (choice.Is(Sercom3Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom3Mode.Isspi, "SAMD2L2_SERCOM3_ISSPI", "SPI");
                if (choice.Is(Sercom3Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom3Mode.Isusart, "SAMD2L2_SERCOM3_ISUSART", "USART");
                if (choice.Is(Sercom3Mode.Isusart))
                {
                    Symbols.Usart3Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart3Serialdriver.Value)
        {
            Usart3Rs485mode = this.Config<bool>("USART3_RS485MODE")
                .Prompt("RS-485 on USART3")
                .Default(false)
                .Help("Enable RS-485 interface on USART3. Your board config will have to\nprovide GPIO_USART3_RS485_DIR pin definition. Currently it cannot be\nused with USART3_RXDMA.");

            if (Usart3Rs485mode.Value)
            {
                Usart3Rs485DirPolarity = this.Config<int>("USART3_RS485_DIR_POLARITY")
                    .Prompt("USART3 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART3. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        if (Symbols.Samd2l2Sercom4.Value)
        {
            SelectedSercom4Mode = this.Choice<Sercom4Mode>(choice =>
            {
                choice.Prompt("SERCOM4 mode");
                choice.Default(Sercom4Mode.Isusart);

                choice.Option(Sercom4Mode.Isi2c, "SAMD2L2_SERCOM4_ISI2C", "I2C");
                if (choice.Is(Sercom4Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom4Mode.Isspi, "SAMD2L2_SERCOM4_ISSPI", "SPI");
                if (choice.Is(Sercom4Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom4Mode.Isusart, "SAMD2L2_SERCOM4_ISUSART", "USART");
                if (choice.Is(Sercom4Mode.Isusart))
                {
                    Symbols.Usart4Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart4Serialdriver.Value)
        {
            Usart4Rs485mode = this.Config<bool>("USART4_RS485MODE")
                .Prompt("RS-485 on USART4")
                .Default(false)
                .Help("Enable RS-485 interface on USART4. Your board config will have to\nprovide GPIO_USART4_RS485_DIR pin definition. Currently it cannot be\nused with USART4_RXDMA.");

            if (Usart4Rs485mode.Value)
            {
                Usart4Rs485DirPolarity = this.Config<int>("USART4_RS485_DIR_POLARITY")
                    .Prompt("USART4 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART4. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        if (Symbols.Samd2l2Sercom5.Value)
        {
            SelectedSercom5Mode = this.Choice<Sercom5Mode>(choice =>
            {
                choice.Prompt("SERCOM5 mode");
                choice.Default(Sercom5Mode.Isusart);

                choice.Option(Sercom5Mode.Isi2c, "SAMD2L2_SERCOM5_ISI2C", "I2C");
                if (choice.Is(Sercom5Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd2l2HaveI2c.Value = true;
                }

                choice.Option(Sercom5Mode.Isspi, "SAMD2L2_SERCOM5_ISSPI", "SPI");
                if (choice.Is(Sercom5Mode.Isspi))
                {
                    Symbols.Samd2l2HaveSpi.Value = true;
                }

                choice.Option(Sercom5Mode.Isusart, "SAMD2L2_SERCOM5_ISUSART", "USART");
                if (choice.Is(Sercom5Mode.Isusart))
                {
                    Symbols.Usart5Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Usart5Serialdriver.Value)
        {
            Usart5Rs485mode = this.Config<bool>("USART5_RS485MODE")
                .Prompt("RS-485 on USART5")
                .Default(false)
                .Help("Enable RS-485 interface on USART5. Your board config will have to\nprovide GPIO_USART5_RS485_DIR pin definition. Currently it cannot be\nused with USART5_RXDMA.");

            if (Usart5Rs485mode.Value)
            {
                Usart5Rs485DirPolarity = this.Config<int>("USART5_RS485_DIR_POLARITY")
                    .Prompt("USART5 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART5. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }
        }

        Samd2l2HaveSpi = this.Config<bool>("SAMD2L2_HAVE_SPI");
        if (Symbols.Samd2l2HaveSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Samd2l2HaveSpi.Value)
        {
            SpiOptions = this.Add(new Samd2l2SpiOptionsMenu());
        }

        Samd2l2HaveI2c = this.Config<bool>("SAMD2L2_HAVE_I2C");
        if (Symbols.Samd2l2HaveI2c.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Samd2l2HaveI2c.Value)
        {
            I2cOptions = this.Add(new Samd2l2I2cOptionsMenu());
        }

        if (Symbols.Samd2l2HaveUsb.Value)
        {
            UsbOptions = this.Add(new Samd2l2UsbOptionsMenu());
        }
    }
}

internal sealed class Samd2l2SamdLPeripheralSupportMenu : Menu
{
    public Config<bool> Samd2l2HaveDmac { get; private set; } = null!;
    public Config<bool> Samd2l2HaveSercom4 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveSercom5 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveTc5 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveTc2 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveTc3 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveTc6 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveTc7 { get; private set; } = null!;
    public Config<bool> Samd2l2HaveUsb { get; private set; } = null!;
    public Config<bool> Samd2l2Ac { get; private set; } = null!;
    public Config<bool> Samd2l2Adc { get; private set; } = null!;
    public Config<bool> Samd2l2Dac { get; private set; } = null!;
    public Config<bool> Samd2l2Dmac { get; private set; } = null!;
    public Config<bool> Samd2l2Evsys { get; private set; } = null!;
    public Config<bool> Samd2l2Nvmctrl { get; private set; } = null!;
    public Config<bool> Samd2l2Ptc { get; private set; } = null!;
    public Config<bool> Samd2l2Rtc { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom0 { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom1 { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom2 { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom3 { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom4 { get; private set; } = null!;
    public Config<bool> Samd2l2Sercom5 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc0 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc1 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc2 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc3 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc4 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc5 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc6 { get; private set; } = null!;
    public Config<bool> Samd2l2Tc7 { get; private set; } = null!;
    public Config<bool> Samd2l2Usb { get; private set; } = null!;
    public Config<bool> Samd2l2Eic { get; private set; } = null!;
    public Config<bool> Samd2l2Wdt { get; private set; } = null!;

    internal Samd2l2SamdLPeripheralSupportMenu() : base("SAMD/L Peripheral Support")
    {
        Samd2l2HaveDmac = this.Config<bool>("SAMD2L2_HAVE_DMAC")
            .Default(false);

        Samd2l2HaveSercom4 = this.Config<bool>("SAMD2L2_HAVE_SERCOM4")
            .Default(false);

        Samd2l2HaveSercom5 = this.Config<bool>("SAMD2L2_HAVE_SERCOM5")
            .Default(false);

        Samd2l2HaveTc5 = this.Config<bool>("SAMD2L2_HAVE_TC5")
            .Default(false);

        Samd2l2HaveTc2 = this.Config<bool>("SAMD2L2_HAVE_TC2")
            .Default(false);

        Samd2l2HaveTc3 = this.Config<bool>("SAMD2L2_HAVE_TC3")
            .Default(false);

        Samd2l2HaveTc6 = this.Config<bool>("SAMD2L2_HAVE_TC6")
            .Default(false);

        Samd2l2HaveTc7 = this.Config<bool>("SAMD2L2_HAVE_TC7")
            .Default(false);

        Samd2l2HaveUsb = this.Config<bool>("SAMD2L2_HAVE_USB")
            .Default(false);

        Samd2l2Ac = this.Config<bool>("SAMD2L2_AC")
            .Prompt("Analog Comparator")
            .Default(false);

        Samd2l2Adc = this.Config<bool>("SAMD2L2_ADC")
            .Prompt("Analog-to-Digital Converter")
            .Default(false);

        Samd2l2Dac = this.Config<bool>("SAMD2L2_DAC")
            .Prompt("Digital-to-Analog Converter")
            .Default(false);

        if (Samd2l2HaveDmac.Value && Symbols.Experimental.Value)
        {
            Samd2l2Dmac = this.Config<bool>("SAMD2L2_DMAC")
                .Prompt("DMA Controller")
                .Default(false);
            if (Symbols.Samd2l2Dmac.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        Samd2l2Evsys = this.Config<bool>("SAMD2L2_EVSYS")
            .Prompt("Event System")
            .Default(false);

        Samd2l2Nvmctrl = this.Config<bool>("SAMD2L2_NVMCTRL")
            .Prompt("Non-Volatile Memory Controller")
            .Default(false);

        Samd2l2Ptc = this.Config<bool>("SAMD2L2_PTC")
            .Prompt("Peripheral Touch Controller")
            .Default(false);

        Samd2l2Rtc = this.Config<bool>("SAMD2L2_RTC")
            .Prompt("Real Time Counter")
            .Default(false);

        Samd2l2Sercom0 = this.Config<bool>("SAMD2L2_SERCOM0")
            .Prompt("Serial Communication Interface 0")
            .Default(false);

        Samd2l2Sercom1 = this.Config<bool>("SAMD2L2_SERCOM1")
            .Prompt("Serial Communication Interface 1")
            .Default(false);

        Samd2l2Sercom2 = this.Config<bool>("SAMD2L2_SERCOM2")
            .Prompt("Serial Communication Interface 2")
            .Default(false);

        Samd2l2Sercom3 = this.Config<bool>("SAMD2L2_SERCOM3")
            .Prompt("Serial Communication Interface 3")
            .Default(false);

        if (Samd2l2HaveSercom4.Value)
        {
            Samd2l2Sercom4 = this.Config<bool>("SAMD2L2_SERCOM4")
                .Prompt("Serial Communication Interface 4")
                .Default(false);
        }

        if (Samd2l2HaveSercom5.Value)
        {
            Samd2l2Sercom5 = this.Config<bool>("SAMD2L2_SERCOM5")
                .Prompt("Serial Communication Interface 5")
                .Default(false);
        }

        Samd2l2Tc0 = this.Config<bool>("SAMD2L2_TC0")
            .Prompt("Timer/Counter 0")
            .Default(false);

        Samd2l2Tc1 = this.Config<bool>("SAMD2L2_TC1")
            .Prompt("Timer/Counter 1")
            .Default(false);

        if (Samd2l2HaveTc2.Value)
        {
            Samd2l2Tc2 = this.Config<bool>("SAMD2L2_TC2")
                .Prompt("Timer/Counter 2")
                .Default(false);
        }

        if (Samd2l2HaveTc3.Value)
        {
            Samd2l2Tc3 = this.Config<bool>("SAMD2L2_TC3")
                .Prompt("Timer/Counter 3")
                .Default(false);
        }

        Samd2l2Tc4 = this.Config<bool>("SAMD2L2_TC4")
            .Prompt("Timer/Counter 4")
            .Default(false);

        if (Samd2l2HaveTc5.Value)
        {
            Samd2l2Tc5 = this.Config<bool>("SAMD2L2_TC5")
                .Prompt("Timer/Counter 5")
                .Default(false);
        }

        if (Samd2l2HaveTc6.Value)
        {
            Samd2l2Tc6 = this.Config<bool>("SAMD2L2_TC6")
                .Prompt("Timer/Counter 6")
                .Default(false);
        }

        if (Samd2l2HaveTc7.Value)
        {
            Samd2l2Tc7 = this.Config<bool>("SAMD2L2_TC7")
                .Prompt("Timer/Counter 7")
                .Default(false);
        }

        if (Samd2l2HaveUsb.Value)
        {
            Samd2l2Usb = this.Config<bool>("SAMD2L2_USB")
                .Prompt("USB")
                .Default(false);
        }

        Samd2l2Eic = this.Config<bool>("SAMD2L2_EIC")
            .Prompt("External Interrupt Controller")
            .Default(false);

        Samd2l2Wdt = this.Config<bool>("SAMD2L2_WDT")
            .Prompt("Watchdog Timer")
            .Default(false);
    }
}

internal sealed class Samd2l2SpiOptionsMenu : Menu
{
    public Config<bool> Samd2l2SpiDma { get; private set; } = null!;
    public Config<bool> Samd2l2SpiRegdebug { get; private set; } = null!;

    internal Samd2l2SpiOptionsMenu() : base("SPI options")
    {
        if (Symbols.Samd2l2Dmac.Value && Symbols.Experimental.Value)
        {
            Samd2l2SpiDma = this.Config<bool>("SAMD2L2_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA for SPI SERCOM peripherals.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Samd2l2SpiRegdebug = this.Config<bool>("SAMD2L2_SPI_REGDEBUG")
                .Prompt("SPI register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on DEBUG_SPI.");
        }
    }
}

internal sealed class Samd2l2I2cOptionsMenu : Menu
{
    public Config<bool> Samd2l2I2cRegdebug { get; private set; } = null!;

    internal Samd2l2I2cOptionsMenu() : base("I2C options")
    {
        if (Symbols.DebugI2cInfo.Value)
        {
            Samd2l2I2cRegdebug = this.Config<bool>("SAMD2L2_I2C_REGDEBUG")
                .Prompt("I2C register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on DEBUG_I2C.");
        }
    }
}

internal sealed class Samd2l2UsbOptionsMenu : Menu
{
    public Config<bool> Samd2l2UsbEnablePpep { get; private set; } = null!;
    public Config<bool> Samd2l2UsbRegdebug { get; private set; } = null!;

    internal Samd2l2UsbOptionsMenu() : base("USB options")
    {
        Samd2l2UsbEnablePpep = this.Config<bool>("SAMD2L2_USB_ENABLE_PPEP")
            .Prompt("Enable Ping-Pong Endpoints")
            .Default(false)
            .Help("To maximize throughput, an endpoint can be configured for ping-pong\noperation.  When this is done the input and output endpoint with the same\naddress are used in the same direction.  The CPU or DMA Controller can\nthen read/write one data buffer while the USB module writes/reads from\nthe other buffer.  This gives double buffered communication.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Samd2l2UsbRegdebug = this.Config<bool>("SAMD2L2_USB_REGDEBUG")
                .Prompt("USB register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_USB_INFO.");
        }
    }
}
