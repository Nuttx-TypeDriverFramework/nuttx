using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Samd5e5;

internal sealed class Samd5e5Menu : Menu
{
    public enum MicrochipSAMD5xE5xChipSelection { Samd51p20, Samd51p19, Samd51n20, Samd51n19, Samd51j20, Samd51j19, Samd51j18, Samd51g19, Samd51g18, Same51n20, Same51n19, Same51j20, Same51j19, Same51j18, Same53n20, Same53n19, Same53j20, Same53j19, Same53j18, Same54p20, Same54p19, Same54n20, Same54n19 }
    public Choice<MicrochipSAMD5xE5xChipSelection> SelectedMicrochipSAMD5xE5xChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilySamd5x { get; private set; } = null!;
    public Config<bool> ArchFamilySamd51 { get; private set; } = null!;
    public Config<bool> ArchFamilySame5x { get; private set; } = null!;
    public Config<bool> ArchFamilySame51 { get; private set; } = null!;
    public Samd5e5SAMD5xE5xPeripheralSupportMenu SAMD5xE5xPeripheralSupport { get; private set; } = null!;
    public Config<int> Samd5e5DmacNdesc { get; private set; } = null!;
    public Samd5e5SercomConfigurationMenu SercomConfiguration { get; private set; } = null!;
    public Config<bool> Samd5e5HaveSpi { get; private set; } = null!;
    public Samd5e5SpiOptionsMenu SpiOptions { get; private set; } = null!;
    public Config<bool> Samd5e5HaveI2cMaster { get; private set; } = null!;
    public Samd5e5I2cMasterOptionsMenu I2cMasterOptions { get; private set; } = null!;
    public Samd5e5UsbOptionsMenu UsbOptions { get; private set; } = null!;
    public Samd5e5GmacDeviceDriverOptionsMenu GmacDeviceDriverOptions { get; private set; } = null!;

    internal Samd5e5Menu()
    {
        this.Comment("Microchip SAMD5x/E5x Configuration Options");

        if (Symbols.ArchChipSamd5x.Value || Symbols.ArchChipSame5x.Value)
        {
            SelectedMicrochipSAMD5xE5xChipSelection = this.Choice<MicrochipSAMD5xE5xChipSelection>(choice =>
            {
                choice.Prompt("Microchip SAMD5x/E5x Chip Selection");
                choice.Default(MicrochipSAMD5xE5xChipSelection.Samd51p19, when: static () => Symbols.ArchChipSamd5x.Value);
                choice.Default(MicrochipSAMD5xE5xChipSelection.Same54p20, when: static () => Symbols.ArchChipSame5x.Value);

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51p20, "ARCH_CHIP_SAMD51P20", "SAMD51P20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51p20))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51p19, "ARCH_CHIP_SAMD51P19", "SAMD51P19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51p19))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51n20, "ARCH_CHIP_SAMD51N20", "SAMD51N20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51n20))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51n19, "ARCH_CHIP_SAMD51N19", "SAMD51N19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51n19))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51j20, "ARCH_CHIP_SAMD51J20", "SAMD51J20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51j20))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51j19, "ARCH_CHIP_SAMD51J19", "SAMD51J19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51j19))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51j18, "ARCH_CHIP_SAMD51J18", "SAMD51J18")
                        .Help("Flash 256KB SRAM 128KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51j18))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51g19, "ARCH_CHIP_SAMD51G19", "SAMD51G19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51g19))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                    }
                }

                if (Symbols.ArchChipSamd5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Samd51g18, "ARCH_CHIP_SAMD51G18", "SAMD51G18")
                        .Help("Flash 256KB SRAM 128KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Samd51g18))
                    {
                        Symbols.ArchFamilySamd51.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same51n20, "ARCH_CHIP_SAME51N20", "SAME51N20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same51n20))
                    {
                        Symbols.ArchFamilySame51.Value = true;
                        Symbols.Samd5e5HaveCanfd.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same51n19, "ARCH_CHIP_SAME51N19", "SAME51N19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same51n19))
                    {
                        Symbols.ArchFamilySame51.Value = true;
                        Symbols.Samd5e5HaveCanfd.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same51j20, "ARCH_CHIP_SAME51J20", "SAME51J20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same51j20))
                    {
                        Symbols.ArchFamilySame51.Value = true;
                        Symbols.Samd5e5HaveCanfd.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same51j19, "ARCH_CHIP_SAME51J19", "SAME51J19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same51j19))
                    {
                        Symbols.ArchFamilySame51.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same51j18, "ARCH_CHIP_SAME51J18", "SAME51J18")
                        .Help("Flash 256KB SRAM 128KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same51j18))
                    {
                        Symbols.ArchFamilySame51.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same53n20, "ARCH_CHIP_SAME53N20", "SAME53N20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same53n20))
                    {
                        Symbols.ArchFamilySame53.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same53n19, "ARCH_CHIP_SAME53N19", "SAME53N19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same53n19))
                    {
                        Symbols.ArchFamilySame53.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same53j20, "ARCH_CHIP_SAME53J20", "SAME53J20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same53j20))
                    {
                        Symbols.ArchFamilySame53.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same53j19, "ARCH_CHIP_SAME53J19", "SAME53J19")
                        .Help("Flash 512KB SRAM 192KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same53j19))
                    {
                        Symbols.ArchFamilySame53.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same53j18, "ARCH_CHIP_SAME53J18", "SAME53J18")
                        .Help("Flash 256KB SRAM 128KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same53j18))
                    {
                        Symbols.ArchFamilySame53.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                    }
                }

                if (Symbols.ArchChipSame5x.Value)
                {
                    choice.Option(MicrochipSAMD5xE5xChipSelection.Same54p20, "ARCH_CHIP_SAME54P20", "SAME54P20")
                        .Help("Flash 1024KB SRAM 256KB");
                    if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same54p20))
                    {
                        Symbols.ArchFamilySame54.Raw = "y";
                        Symbols.Samd5e5HaveEthernet.Value = true;
                        Symbols.Samd5e5HaveCanfd.Value = true;
                        Symbols.Samd5e5HaveSdhc2.Value = true;
                        Symbols.Samd5e5HaveSercom6.Value = true;
                        Symbols.Samd5e5HaveSercom7.Value = true;
                        Symbols.Samd5e5HaveTc4.Value = true;
                        Symbols.Samd5e5HaveTc5.Value = true;
                        Symbols.Samd5e5HaveTc6.Value = true;
                        Symbols.Samd5e5HaveTc7.Value = true;
                    }
                }

                choice.Option(MicrochipSAMD5xE5xChipSelection.Same54p19, "ARCH_CHIP_SAME54P19", "SAME54P19")
                    .Help("Flash 512KB SRAM 192KB");
                if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same54p19))
                {
                    Symbols.ArchFamilySame54.Raw = "y";
                    Symbols.Samd5e5HaveEthernet.Value = true;
                    Symbols.Samd5e5HaveCanfd.Value = true;
                    Symbols.Samd5e5HaveSdhc2.Value = true;
                    Symbols.Samd5e5HaveSercom6.Value = true;
                    Symbols.Samd5e5HaveSercom7.Value = true;
                    Symbols.Samd5e5HaveTc4.Value = true;
                    Symbols.Samd5e5HaveTc5.Value = true;
                    Symbols.Samd5e5HaveTc6.Value = true;
                    Symbols.Samd5e5HaveTc7.Value = true;
                }

                choice.Option(MicrochipSAMD5xE5xChipSelection.Same54n20, "ARCH_CHIP_SAME54N20", "SAME54N20")
                    .Help("Flash 1024KB SRAM 256KB");
                if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same54n20))
                {
                    Symbols.ArchFamilySame54.Raw = "y";
                    Symbols.Samd5e5HaveEthernet.Value = true;
                    Symbols.Samd5e5HaveCanfd.Value = true;
                    Symbols.Samd5e5HaveSdhc2.Value = true;
                    Symbols.Samd5e5HaveSercom6.Value = true;
                    Symbols.Samd5e5HaveSercom7.Value = true;
                    Symbols.Samd5e5HaveTc4.Value = true;
                    Symbols.Samd5e5HaveTc5.Value = true;
                    Symbols.Samd5e5HaveTc6.Value = true;
                    Symbols.Samd5e5HaveTc7.Value = true;
                }

                choice.Option(MicrochipSAMD5xE5xChipSelection.Same54n19, "ARCH_CHIP_SAME54N19", "SAME54N19")
                    .Help("Flash 512KB SRAM 192KB");
                if (choice.Is(MicrochipSAMD5xE5xChipSelection.Same54n19))
                {
                    Symbols.ArchFamilySame54.Raw = "y";
                    Symbols.Samd5e5HaveEthernet.Value = true;
                    Symbols.Samd5e5HaveCanfd.Value = true;
                    Symbols.Samd5e5HaveSdhc2.Value = true;
                    Symbols.Samd5e5HaveSercom6.Value = true;
                    Symbols.Samd5e5HaveSercom7.Value = true;
                    Symbols.Samd5e5HaveTc4.Value = true;
                    Symbols.Samd5e5HaveTc5.Value = true;
                    Symbols.Samd5e5HaveTc6.Value = true;
                    Symbols.Samd5e5HaveTc7.Value = true;
                }
            });
        }

        ArchFamilySamd5x = this.Config<bool>("ARCH_FAMILY_SAMD5X")
            .Default(false);

        ArchFamilySamd51 = this.Config<bool>("ARCH_FAMILY_SAMD51")
            .Default(false);

        ArchFamilySame5x = this.Config<bool>("ARCH_FAMILY_SAME5X")
            .Default(false);

        ArchFamilySame51 = this.Config<bool>("ARCH_FAMILY_SAME51")
            .Default(false);

        SAMD5xE5xPeripheralSupport = this.Add(new Samd5e5SAMD5xE5xPeripheralSupportMenu());

        if (Symbols.Samd5e5Dmac.Value)
        {
            Samd5e5DmacNdesc = this.Config<int>("SAMD5E5_DMAC_NDESC")
                .Prompt("Number of additional DMA Descriptors")
                .Default(0)
                .Help("This provides the number of additional DMA descriptors that can be\nuse to support multi-linked DMA transfers.  A minimum of 16\ndescriptors will always be allocated (16 for the base descriptor which\noverlap the writeback descriptors).  If this value is set to zero,\nthen only single block DMA transfers can be supported.\n\nEach additional DMA descriptor will require 16-bytes for LPRAM\nmemory.");
        }

        if (Symbols.Samd5e5Sercom.Value)
        {
            SercomConfiguration = this.Add(new Samd5e5SercomConfigurationMenu());
        }

        Samd5e5HaveSpi = this.Config<bool>("SAMD5E5_HAVE_SPI")
            .Default(false);
        if (Symbols.Samd5e5HaveSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        if (Symbols.Samd5e5HaveI2cMaster.Value)
        {
            SpiOptions = this.Add(new Samd5e5SpiOptionsMenu());
        }

        Samd5e5HaveI2cMaster = this.Config<bool>("SAMD5E5_HAVE_I2C_MASTER")
            .Default(false);
        if (Symbols.Samd5e5HaveI2cMaster.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (Samd5e5HaveI2cMaster.Value)
        {
            I2cMasterOptions = this.Add(new Samd5e5I2cMasterOptionsMenu());
        }

        if (Symbols.Samd5e5Usb.Value)
        {
            UsbOptions = this.Add(new Samd5e5UsbOptionsMenu());
        }

        if (Symbols.Samd5e5Gmac.Value)
        {
            GmacDeviceDriverOptions = this.Add(new Samd5e5GmacDeviceDriverOptionsMenu());
        }
    }
}

internal sealed class Samd5e5SAMD5xE5xPeripheralSupportMenu : Menu
{
    public Config<bool> Samd5e5HaveCanfd { get; private set; } = null!;
    public Config<bool> Samd5e5HaveEthernet { get; private set; } = null!;
    public Config<bool> Samd5e5HaveSdhc2 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveSercom6 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveSercom7 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc4 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc5 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc6 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc7 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom { get; private set; } = null!;
    public Config<bool> Samd5e5Tc { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc42 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc52 { get; private set; } = null!;
    public Config<bool> Samd5e5HaveTc62 { get; private set; } = null!;
    public Config<bool> Samd5e5Ac { get; private set; } = null!;
    public Config<bool> Samd5e5Adc { get; private set; } = null!;
    public Config<bool> Samd5e5Cmcc { get; private set; } = null!;
    public Config<bool> Samd5e5Dac { get; private set; } = null!;
    public Config<bool> Samd5e5Dmac { get; private set; } = null!;
    public Config<bool> Samd5e5Gmac { get; private set; } = null!;
    public Config<bool> Samd5e5Evsys { get; private set; } = null!;
    public Config<bool> Samd5e5Nvmctrl { get; private set; } = null!;
    public Config<bool> Samd5e5Ptc { get; private set; } = null!;
    public Config<bool> Samd5e5Rtc { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom0 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom1 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom2 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom3 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom4 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom5 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom6 { get; private set; } = null!;
    public Config<bool> Samd5e5Sercom7 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc0 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc1 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc2 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc3 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc4 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc5 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc6 { get; private set; } = null!;
    public Config<bool> Samd5e5Tc7 { get; private set; } = null!;
    public Config<bool> Samd5e5Oneshot { get; private set; } = null!;
    public Config<bool> Samd5e5Freerun { get; private set; } = null!;
    public Config<int> Samd5e5TicklessOneshot { get; private set; } = null!;
    public Config<int> Samd5e5TicklessFreerun { get; private set; } = null!;
    public Config<bool> Samd5e5Usb { get; private set; } = null!;
    public Config<bool> Samd5e5Eic { get; private set; } = null!;
    public Config<bool> Samd5e5Wdt { get; private set; } = null!;
    public Config<bool> Samd5e5Progmem { get; private set; } = null!;
    public Config<int> Samd5e5ProgmemNsectors { get; private set; } = null!;

    internal Samd5e5SAMD5xE5xPeripheralSupportMenu() : base("SAMD5x/E5x Peripheral Support")
    {
        Samd5e5HaveCanfd = this.Config<bool>("SAMD5E5_HAVE_CANFD")
            .Default(false);

        Samd5e5HaveEthernet = this.Config<bool>("SAMD5E5_HAVE_ETHERNET")
            .Default(false);

        Samd5e5HaveSdhc2 = this.Config<bool>("SAMD5E5_HAVE_SDHC2")
            .Default(false);

        Samd5e5HaveSercom6 = this.Config<bool>("SAMD5E5_HAVE_SERCOM6")
            .Default(false);

        Samd5e5HaveSercom7 = this.Config<bool>("SAMD5E5_HAVE_SERCOM7")
            .Default(false);

        Samd5e5HaveTc = this.Config<bool>("SAMD5E5_HAVE_TC")
            .Default(false);

        Samd5e5HaveTc4 = this.Config<bool>("SAMD5E5_HAVE_TC4")
            .Default(false);

        Samd5e5HaveTc5 = this.Config<bool>("SAMD5E5_HAVE_TC5")
            .Default(false);

        Samd5e5HaveTc6 = this.Config<bool>("SAMD5E5_HAVE_TC6")
            .Default(false);

        Samd5e5HaveTc7 = this.Config<bool>("SAMD5E5_HAVE_TC7")
            .Default(false);

        Samd5e5Sercom = this.Config<bool>("SAMD5E5_SERCOM")
            .Default(false);

        Samd5e5Tc = this.Config<bool>("SAMD5E5_TC")
            .Default(true);

        Samd5e5HaveTc42 = this.Config<bool>("SAMD5E5_HAVE_TC4")
            .Default(false);

        Samd5e5HaveTc52 = this.Config<bool>("SAMD5E5_HAVE_TC5")
            .Default(false);

        Samd5e5HaveTc62 = this.Config<bool>("SAMD5E5_HAVE_TC6")
            .Default(false);

        Samd5e5Ac = this.Config<bool>("SAMD5E5_AC")
            .Prompt("Analog Comparator")
            .Default(false);

        Samd5e5Adc = this.Config<bool>("SAMD5E5_ADC")
            .Prompt("Analog-to-Digital Converter")
            .Default(false);

        Samd5e5Cmcc = this.Config<bool>("SAMD5E5_CMCC")
            .Prompt("Cortex M Cache Controller (CMCC)")
            .Default(false);

        Samd5e5Dac = this.Config<bool>("SAMD5E5_DAC")
            .Prompt("Digital-to-Analog Converter")
            .Default(false);

        Samd5e5Dmac = this.Config<bool>("SAMD5E5_DMAC")
            .Prompt("DMA Controller")
            .Default(false);
        if (Symbols.Samd5e5Dmac.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Samd5e5HaveEthernet.Value)
        {
            Samd5e5Gmac = this.Config<bool>("SAMD5E5_GMAC")
                .Prompt("Ethernet")
                .Default(false);
            if (Symbols.Samd5e5Gmac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        Samd5e5Evsys = this.Config<bool>("SAMD5E5_EVSYS")
            .Prompt("Event System")
            .Default(false);

        Samd5e5Nvmctrl = this.Config<bool>("SAMD5E5_NVMCTRL")
            .Prompt("Non-Volatile Memory Controller")
            .Default(false);

        Samd5e5Ptc = this.Config<bool>("SAMD5E5_PTC")
            .Prompt("Peripheral Touch Controller")
            .Default(false);

        Samd5e5Rtc = this.Config<bool>("SAMD5E5_RTC")
            .Prompt("Real Time Counter")
            .Default(false);

        Samd5e5Sercom0 = this.Config<bool>("SAMD5E5_SERCOM0")
            .Prompt("Serial Communication Interface 0")
            .Default(false);
        if (Symbols.Samd5e5Sercom0.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        Samd5e5Sercom1 = this.Config<bool>("SAMD5E5_SERCOM1")
            .Prompt("Serial Communication Interface 1")
            .Default(false);
        if (Symbols.Samd5e5Sercom1.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        Samd5e5Sercom2 = this.Config<bool>("SAMD5E5_SERCOM2")
            .Prompt("Serial Communication Interface 2")
            .Default(false);
        if (Symbols.Samd5e5Sercom2.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        Samd5e5Sercom3 = this.Config<bool>("SAMD5E5_SERCOM3")
            .Prompt("Serial Communication Interface 3")
            .Default(false);
        if (Symbols.Samd5e5Sercom3.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        Samd5e5Sercom4 = this.Config<bool>("SAMD5E5_SERCOM4")
            .Prompt("Serial Communication Interface 4")
            .Default(false);
        if (Symbols.Samd5e5Sercom4.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        Samd5e5Sercom5 = this.Config<bool>("SAMD5E5_SERCOM5")
            .Prompt("Serial Communication Interface 5")
            .Default(false);
        if (Symbols.Samd5e5Sercom5.Value)
        {
            Symbols.Samd5e5Sercom.Value = true;
        }

        if (Samd5e5HaveSercom6.Value)
        {
            Samd5e5Sercom6 = this.Config<bool>("SAMD5E5_SERCOM6")
                .Prompt("Serial Communication Interface 6")
                .Default(false);
            if (Symbols.Samd5e5Sercom6.Value)
            {
                Symbols.Samd5e5Sercom.Value = true;
            }
        }

        if (Samd5e5HaveSercom7.Value)
        {
            Samd5e5Sercom7 = this.Config<bool>("SAMD5E5_SERCOM7")
                .Prompt("Serial Communication Interface 7")
                .Default(false);
            if (Symbols.Samd5e5Sercom7.Value)
            {
                Symbols.Samd5e5Sercom.Value = true;
            }
        }

        if (Samd5e5Tc.Value)
        {
            Samd5e5Tc0 = this.Config<bool>("SAMD5E5_TC0")
                .Prompt("Timer/Counter 0")
                .Default(false);
            if (Symbols.Samd5e5Tc0.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Samd5e5Tc.Value)
        {
            Samd5e5Tc1 = this.Config<bool>("SAMD5E5_TC1")
                .Prompt("Timer/Counter 1")
                .Default(false);
            if (Symbols.Samd5e5Tc1.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Samd5e5Tc.Value)
        {
            Samd5e5Tc2 = this.Config<bool>("SAMD5E5_TC2")
                .Prompt("Timer/Counter 2")
                .Default(false);
            if (Symbols.Samd5e5Tc2.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Samd5e5Tc.Value)
        {
            Samd5e5Tc3 = this.Config<bool>("SAMD5E5_TC3")
                .Prompt("Timer/Counter 3")
                .Default(false);
            if (Symbols.Samd5e5Tc3.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Symbols.Samd5e5HaveTc4.Value)
        {
            Samd5e5Tc4 = this.Config<bool>("SAMD5E5_TC4")
                .Prompt("Timer/Counter 4")
                .Default(false);
            if (Symbols.Samd5e5Tc4.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Symbols.Samd5e5HaveTc5.Value)
        {
            Samd5e5Tc5 = this.Config<bool>("SAMD5E5_TC5")
                .Prompt("Timer/Counter 5")
                .Default(false);
            if (Symbols.Samd5e5Tc5.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Symbols.Samd5e5HaveTc6.Value)
        {
            Samd5e5Tc6 = this.Config<bool>("SAMD5E5_TC6")
                .Prompt("Timer/Counter 6")
                .Default(false);
            if (Symbols.Samd5e5Tc6.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        if (Samd5e5HaveTc7.Value)
        {
            Samd5e5Tc7 = this.Config<bool>("SAMD5E5_TC7")
                .Prompt("Timer/Counter 7")
                .Default(false);
            if (Symbols.Samd5e5Tc7.Value)
            {
                Symbols.Samd5e5HaveTc.Value = true;
            }
        }

        Samd5e5Oneshot = this.Config<bool>("SAMD5E5_ONESHOT")
            .Prompt("TC one-shot wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Samd5e5Freerun = this.Config<bool>("SAMD5E5_FREERUN")
            .Prompt("TC free-running wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        if (Symbols.SchedTickless.Value)
        {
            Samd5e5TicklessOneshot = this.Config<int>("SAMD5E5_TICKLESS_ONESHOT")
                .Prompt("Tickless one-shot timer channel")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the one-shot timer needed by the OS.\nNOTE: Use even timers (0, 2 or 4) because timers are program\nin 32-bit mode (1, 3 and 5 are slaves).");

            Samd5e5TicklessFreerun = this.Config<int>("SAMD5E5_TICKLESS_FREERUN")
                .Prompt("Tickless free-running timer channel")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS.\nNOTE: Use even timers (0, 2 or 4) because timers are program\nin 32-bit mode (1, 3 and 5 are slaves).");
        }

        Samd5e5Usb = this.Config<bool>("SAMD5E5_USB")
            .Prompt("USB")
            .Default(false)
            .Help("Build support for the SAMD51 USB full speed USB host.");
        if (Symbols.Samd5e5Usb.Value)
        {
            Symbols.UsbhostHaveAsynch.Value = true;
        }

        Samd5e5Eic = this.Config<bool>("SAMD5E5_EIC")
            .Prompt("External Interrupt Controller")
            .Default(false);

        Samd5e5Wdt = this.Config<bool>("SAMD5E5_WDT")
            .Prompt("Watchdog Timer")
            .Default(false);

        Samd5e5Progmem = this.Config<bool>("SAMD5E5_PROGMEM", isMenu: true)
            .Prompt("FLASH program memory")
            .Default(false)
            .Help("Enable support FLASH interfaces as defined in include/nuttx/progmem.h");
        if (Symbols.Samd5e5Progmem.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
        }

        if (Samd5e5Progmem.Value)
        {
            Samd5e5ProgmemNsectors = this.Config<int>("SAMD5E5_PROGMEM_NSECTORS")
                .Prompt("Number of 32Kbytes sectors")
                .Default(2)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                .Help("This is the number of 32Kbytes FLASH sectors at the end of the program\nflash memory that will be reserved for use with by the interfaces\nprototyped in include/nuttx/progmem.h");
        }
    }
}

internal sealed class Samd5e5SercomConfigurationMenu : Menu
{
    public enum Sercom0Mode { Isi2c, Isspi, Isusart }
    public enum Sercom1Mode { Isi2c, Isspi, Isusart }
    public enum Sercom2Mode { Isi2c, Isspi, Isusart }
    public enum Sercom3Mode { Isi2c, Isspi, Isusart }
    public enum Sercom4Mode { Isi2c, Isspi, Isusart }
    public enum Sercom5Mode { Isi2c, Isspi, Isusart }
    public enum Sercom6Mode { Isi2c, Isspi, Isusart }
    public enum Sercom7Mode { Isi2c, Isspi, Isusart }
    public Choice<Sercom0Mode> SelectedSercom0Mode { get; private set; } = null!;
    public Choice<Sercom1Mode> SelectedSercom1Mode { get; private set; } = null!;
    public Choice<Sercom2Mode> SelectedSercom2Mode { get; private set; } = null!;
    public Choice<Sercom3Mode> SelectedSercom3Mode { get; private set; } = null!;
    public Choice<Sercom4Mode> SelectedSercom4Mode { get; private set; } = null!;
    public Choice<Sercom5Mode> SelectedSercom5Mode { get; private set; } = null!;
    public Choice<Sercom6Mode> SelectedSercom6Mode { get; private set; } = null!;
    public Choice<Sercom7Mode> SelectedSercom7Mode { get; private set; } = null!;

    internal Samd5e5SercomConfigurationMenu() : base("SERCOM Configuration")
    {
        if (Symbols.Samd5e5Sercom0.Value)
        {
            SelectedSercom0Mode = this.Choice<Sercom0Mode>(choice =>
            {
                choice.Prompt("SERCOM0 mode");
                choice.Default(Sercom0Mode.Isusart);

                choice.Option(Sercom0Mode.Isi2c, "SAMD5E5_SERCOM0_ISI2C", "I2C Master");
                if (choice.Is(Sercom0Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom0Mode.Isspi, "SAMD5E5_SERCOM0_ISSPI", "SPI");
                if (choice.Is(Sercom0Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom0Mode.Isusart, "SAMD5E5_SERCOM0_ISUSART", "USART");
                if (choice.Is(Sercom0Mode.Isusart))
                {
                    Symbols.Usart0Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom1.Value)
        {
            SelectedSercom1Mode = this.Choice<Sercom1Mode>(choice =>
            {
                choice.Prompt("SERCOM1 mode");
                choice.Default(Sercom1Mode.Isusart);

                choice.Option(Sercom1Mode.Isi2c, "SAMD5E5_SERCOM1_ISI2C", "I2C Master");
                if (choice.Is(Sercom1Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom1Mode.Isspi, "SAMD5E5_SERCOM1_ISSPI", "SPI");
                if (choice.Is(Sercom1Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom1Mode.Isusart, "SAMD5E5_SERCOM1_ISUSART", "USART");
                if (choice.Is(Sercom1Mode.Isusart))
                {
                    Symbols.Usart1Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom2.Value)
        {
            SelectedSercom2Mode = this.Choice<Sercom2Mode>(choice =>
            {
                choice.Prompt("SERCOM2 mode");
                choice.Default(Sercom2Mode.Isusart);

                choice.Option(Sercom2Mode.Isi2c, "SAMD5E5_SERCOM2_ISI2C", "I2C Master");
                if (choice.Is(Sercom2Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom2Mode.Isspi, "SAMD5E5_SERCOM2_ISSPI", "SPI");
                if (choice.Is(Sercom2Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom2Mode.Isusart, "SAMD5E5_SERCOM2_ISUSART", "USART");
                if (choice.Is(Sercom2Mode.Isusart))
                {
                    Symbols.Usart2Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom3.Value)
        {
            SelectedSercom3Mode = this.Choice<Sercom3Mode>(choice =>
            {
                choice.Prompt("SERCOM3 mode");
                choice.Default(Sercom3Mode.Isusart);

                choice.Option(Sercom3Mode.Isi2c, "SAMD5E5_SERCOM3_ISI2C", "I2C Master");
                if (choice.Is(Sercom3Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom3Mode.Isspi, "SAMD5E5_SERCOM3_ISSPI", "SPI");
                if (choice.Is(Sercom3Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom3Mode.Isusart, "SAMD5E5_SERCOM3_ISUSART", "USART");
                if (choice.Is(Sercom3Mode.Isusart))
                {
                    Symbols.Usart3Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom4.Value)
        {
            SelectedSercom4Mode = this.Choice<Sercom4Mode>(choice =>
            {
                choice.Prompt("SERCOM4 mode");
                choice.Default(Sercom4Mode.Isusart);

                choice.Option(Sercom4Mode.Isi2c, "SAMD5E5_SERCOM4_ISI2C", "I2C Master");
                if (choice.Is(Sercom4Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom4Mode.Isspi, "SAMD5E5_SERCOM4_ISSPI", "SPI");
                if (choice.Is(Sercom4Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom4Mode.Isusart, "SAMD5E5_SERCOM4_ISUSART", "USART");
                if (choice.Is(Sercom4Mode.Isusart))
                {
                    Symbols.Usart4Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom5.Value)
        {
            SelectedSercom5Mode = this.Choice<Sercom5Mode>(choice =>
            {
                choice.Prompt("SERCOM5 mode");
                choice.Default(Sercom5Mode.Isusart);

                choice.Option(Sercom5Mode.Isi2c, "SAMD5E5_SERCOM5_ISI2C", "I2C Master");
                if (choice.Is(Sercom5Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom5Mode.Isspi, "SAMD5E5_SERCOM5_ISSPI", "SPI");
                if (choice.Is(Sercom5Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom5Mode.Isusart, "SAMD5E5_SERCOM5_ISUSART", "USART");
                if (choice.Is(Sercom5Mode.Isusart))
                {
                    Symbols.Usart5Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom6.Value)
        {
            SelectedSercom6Mode = this.Choice<Sercom6Mode>(choice =>
            {
                choice.Prompt("SERCOM6 mode");
                choice.Default(Sercom6Mode.Isusart);

                choice.Option(Sercom6Mode.Isi2c, "SAMD5E5_SERCOM6_ISI2C", "I2C Master");
                if (choice.Is(Sercom6Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom6Mode.Isspi, "SAMD5E5_SERCOM6_ISSPI", "SPI");
                if (choice.Is(Sercom6Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom6Mode.Isusart, "SAMD5E5_SERCOM6_ISUSART", "USART");
                if (choice.Is(Sercom6Mode.Isusart))
                {
                    Symbols.Usart6Serialdriver.Value = true;
                }
            });
        }

        if (Symbols.Samd5e5Sercom7.Value)
        {
            SelectedSercom7Mode = this.Choice<Sercom7Mode>(choice =>
            {
                choice.Prompt("SERCOM7 mode");
                choice.Default(Sercom7Mode.Isusart);

                choice.Option(Sercom7Mode.Isi2c, "SAMD5E5_SERCOM7_ISI2C", "I2C Master");
                if (choice.Is(Sercom7Mode.Isi2c))
                {
                    Symbols.I2c.Value = true;
                    Symbols.Samd5e5HaveI2cMaster.Value = true;
                }

                choice.Option(Sercom7Mode.Isspi, "SAMD5E5_SERCOM7_ISSPI", "SPI");
                if (choice.Is(Sercom7Mode.Isspi))
                {
                    Symbols.Samd5e5HaveSpi.Value = true;
                }

                choice.Option(Sercom7Mode.Isusart, "SAMD5E5_SERCOM7_ISUSART", "USART");
                if (choice.Is(Sercom7Mode.Isusart))
                {
                    Symbols.Usart7Serialdriver.Value = true;
                }
            });
        }
    }
}

internal sealed class Samd5e5SpiOptionsMenu : Menu
{
    public Config<bool> Samd5e5SpiDma { get; private set; } = null!;
    public Config<bool> Samd5e5SpiRegdebug { get; private set; } = null!;

    internal Samd5e5SpiOptionsMenu() : base("SPI options")
    {
        if (Symbols.Samd5e5Dmac.Value && Symbols.Experimental.Value)
        {
            Samd5e5SpiDma = this.Config<bool>("SAMD5E5_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA for SPI SERCOM peripherals.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Samd5e5SpiRegdebug = this.Config<bool>("SAMD5E5_SPI_REGDEBUG")
                .Prompt("SPI register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on DEBUG_SPI.");
        }
    }
}

internal sealed class Samd5e5I2cMasterOptionsMenu : Menu
{
    public Config<bool> Samd5e5I2cRegdebug { get; private set; } = null!;

    internal Samd5e5I2cMasterOptionsMenu() : base("I2C master options")
    {
        if (Symbols.DebugI2cInfo.Value)
        {
            Samd5e5I2cRegdebug = this.Config<bool>("SAMD5E5_I2C_REGDEBUG")
                .Prompt("I2C register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on DEBUG_I2C.");
        }
    }
}

internal sealed class Samd5e5UsbOptionsMenu : Menu
{
    public Config<bool> Samd5e5UsbEnablePpep { get; private set; } = null!;
    public Config<bool> Samd5e5UsbRegdebug { get; private set; } = null!;

    internal Samd5e5UsbOptionsMenu() : base("USB options")
    {
        Samd5e5UsbEnablePpep = this.Config<bool>("SAMD5E5_USB_ENABLE_PPEP")
            .Prompt("Enable Ping-Pong Endpoints")
            .Default(false)
            .Help("To maximize throughput, an endpoint can be configured for ping-pong\noperation.  When this is done the input and output endpoint with the same\naddress are used in the same direction.  The CPU or DMA Controller can\nthen read/write one data buffer while the USB module writes/reads from\nthe other buffer.  This gives double buffered communication.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Samd5e5UsbRegdebug = this.Config<bool>("SAMD5E5_USB_REGDEBUG")
                .Prompt("USB register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_USB_INFO.");
        }
    }
}

internal sealed class Samd5e5GmacDeviceDriverOptionsMenu : Menu
{
    public enum GmacSpeed { Eth10mbps, Eth100mbps }
    public Config<int> Samd5e5GmacNrxbuffers { get; private set; } = null!;
    public Config<int> Samd5e5GmacNtxbuffers { get; private set; } = null!;
    public Config<bool> Samd5e5GmacPreallocate { get; private set; } = null!;
    public Config<bool> Samd5e5GmacNbc { get; private set; } = null!;
    public Config<int> Samd5e5GmacPhyaddr { get; private set; } = null!;
    public Config<bool> Samd5e5GmacPhyinit { get; private set; } = null!;
    public Config<bool> Samd5e5GmacAutoneg { get; private set; } = null!;
    public Config<bool> Samd5e5GmacEthfd { get; private set; } = null!;
    public Choice<GmacSpeed> SelectedGmacSpeed { get; private set; } = null!;
    public Config<bool> Samd5e5GmacRegdebug { get; private set; } = null!;
    public Config<bool> Samd5e5GmacUseMii { get; private set; } = null!;

    internal Samd5e5GmacDeviceDriverOptionsMenu() : base("GMAC device driver options")
    {
        Samd5e5GmacNrxbuffers = this.Config<int>("SAMD5E5_GMAC_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("GMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Samd5e5GmacNtxbuffers = this.Config<int>("SAMD5E5_GMAC_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("GMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Samd5e5GmacPreallocate = this.Config<bool>("SAMD5E5_GMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Samd5e5GmacNbc = this.Config<bool>("SAMD5E5_GMAC_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        Samd5e5GmacPhyaddr = this.Config<int>("SAMD5E5_GMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Samd5e5GmacPhyinit = this.Config<bool>("SAMD5E5_GMAC_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMD5E5_GMAC_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMD5E5 GMAC driver will call this function\none time before it first uses the PHY.");

        Samd5e5GmacAutoneg = this.Config<bool>("SAMD5E5_GMAC_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Samd5e5GmacAutoneg.Value)
        {
            Samd5e5GmacEthfd = this.Config<bool>("SAMD5E5_GMAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMD5E5_GMAC_AUTONEG is not defined, then this may be defined to\nselect full duplex mode. Default: half-duplex");

            SelectedGmacSpeed = this.Choice<GmacSpeed>(choice =>
            {
                choice.Prompt("GMAC Speed");
                choice.Default(GmacSpeed.Eth100mbps);
                choice.Help("If autonegotiation is not used, then you must select the fixed speed\nof the PHY");

                choice.Option(GmacSpeed.Eth10mbps, "SAMD5E5_GMAC_ETH10MBPS", "10 Mbps")
                    .Help("If SAMD5E5_GMAC_AUTONEG is not defined, then this may be defined to select 10 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(GmacSpeed.Eth100mbps, "SAMD5E5_GMAC_ETH100MBPS", "100 Mbps")
                    .Help("If SAMD5E5_GMAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 100 Mbps");
            });
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Samd5e5GmacRegdebug = this.Config<bool>("SAMD5E5_GMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }

        Samd5e5GmacUseMii = this.Config<bool>("SAMD5E5_GMAC_USE_MII")
            .Prompt("Use MII interface for Ethernet")
            .Default(false)
            .Help("If selected, use MII interface to Ethernet PHY.  Otherwise, RMII will be used.");
    }
}
