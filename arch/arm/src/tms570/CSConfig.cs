using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tms570;

internal sealed class Tms570Menu : Menu
{
    public enum TiTms570ChipSelection { Tms570ls0232pz, Tms570ls0332pz, Tms570ls0432pz, Tms570ls0714pz, Tms570ls0714pge, Tms570ls0714zwt, Tms570ls1227zwt, Tms570ls3137zwt }
    public Config<bool> Tms570HaveSci2 { get; private set; } = null!;
    public Config<bool> Tms570HaveSpi1 { get; private set; } = null!;
    public Config<bool> Tms570HaveSpi2 { get; private set; } = null!;
    public Config<bool> Tms570HaveSpi3 { get; private set; } = null!;
    public Config<bool> Tms570HaveSpi4 { get; private set; } = null!;
    public Config<bool> Tms570HaveSpi5 { get; private set; } = null!;
    public Choice<TiTms570ChipSelection> SelectedTiTms570ChipSelection { get; private set; } = null!;
    public Tms570PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> Tms570GioIrq { get; private set; } = null!;
    public Config<bool> Tms570Selftest { get; private set; } = null!;

    internal Tms570Menu()
    {
        if (Symbols.ArchChipTms570.Value)
        {
            this.Comment("TMS570 Configuration Options");

            Tms570HaveSci2 = this.Config<bool>("TMS570_HAVE_SCI2")
                .Default(false);

            Tms570HaveSpi1 = this.Config<bool>("TMS570_HAVE_SPI1")
                .Default(false);

            Tms570HaveSpi2 = this.Config<bool>("TMS570_HAVE_SPI2")
                .Default(false);

            Tms570HaveSpi3 = this.Config<bool>("TMS570_HAVE_SPI3")
                .Default(false);

            Tms570HaveSpi4 = this.Config<bool>("TMS570_HAVE_SPI4")
                .Default(false);

            Tms570HaveSpi5 = this.Config<bool>("TMS570_HAVE_SPI5")
                .Default(false);

            SelectedTiTms570ChipSelection = this.Choice<TiTms570ChipSelection>(choice =>
            {
                choice.Prompt("TI TMS570 Chip Selection");
                choice.Default(TiTms570ChipSelection.Tms570ls1227zwt);

                choice.Option(TiTms570ChipSelection.Tms570ls0232pz, "ARCH_CHIP_TMS570LS0232PZ", "TI TMS570LS0232PZ");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0232pz))
                {
                    Symbols.ArchCortexr4.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls0332pz, "ARCH_CHIP_TMS570LS0332PZ", "TI TMS570LS0332PZ");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0332pz))
                {
                    Symbols.ArchCortexr4.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls0432pz, "ARCH_CHIP_TMS570LS0432PZ", "TI TMS570LS0432PZ");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0432pz))
                {
                    Symbols.ArchCortexr4.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls0714pz, "ARCH_CHIP_TMS570LS0714PZ", "TI TMS570LS0714PZ");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0714pz))
                {
                    Symbols.ArchCortexr4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.Tms570HaveSci2.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls0714pge, "ARCH_CHIP_TMS570LS0714PGE", "TI TMS570LS0714PGE");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0714pge))
                {
                    Symbols.ArchCortexr4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.Tms570HaveSci2.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls0714zwt, "ARCH_CHIP_TMS570LS0714ZWT", "TI TMS570LS0714ZWT");
                if (choice.Is(TiTms570ChipSelection.Tms570ls0714zwt))
                {
                    Symbols.ArchCortexr4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.Tms570HaveSci2.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls1227zwt, "ARCH_CHIP_TMS570LS1227ZWT", "TI TMS570LS1227ZWT");
                if (choice.Is(TiTms570ChipSelection.Tms570ls1227zwt))
                {
                    Symbols.ArchCortexr4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.Tms570HaveSci2.Value = true;
                }

                choice.Option(TiTms570ChipSelection.Tms570ls3137zwt, "ARCH_CHIP_TMS570LS3137ZWT", "TI TMS570LS3137ZWT");
                if (choice.Is(TiTms570ChipSelection.Tms570ls3137zwt))
                {
                    Symbols.ArchCortexr4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.Tms570HaveSci2.Value = true;
                    Symbols.Tms570HaveSpi1.Value = true;
                    Symbols.Tms570HaveSpi2.Value = true;
                    Symbols.Tms570HaveSpi3.Value = true;
                    Symbols.Tms570HaveSpi4.Value = true;
                    Symbols.Tms570HaveSpi5.Value = true;
                }
            });

            PeripheralSupport = this.Add(new Tms570PeripheralSupportMenu());

            Tms570GioIrq = this.Config<bool>("TMS570_GIO_IRQ")
                .Prompt("GIO pin interrupts")
                .Help("Build in support for interrupting GIO pins");

            Tms570Selftest = this.Config<bool>("TMS570_SELFTEST")
                .Prompt("Power-on Selftest")
                .Default(false)
                .Help("Enable power-on self-test of memories and ECC logic.");
        }
    }
}

internal sealed class Tms570PeripheralSupportMenu : Menu
{
    public Config<bool> Tms570Mibadc { get; private set; } = null!;
    public Config<bool> Tms570Dcan1 { get; private set; } = null!;
    public Config<bool> Tms570Dcan2 { get; private set; } = null!;
    public Config<bool> Tms570Qep { get; private set; } = null!;
    public Config<bool> Tms570N2het { get; private set; } = null!;
    public Config<bool> Tms570Dcan12 { get; private set; } = null!;
    public Config<bool> Tms570Spi1 { get; private set; } = null!;
    public Config<bool> Tms570Spi2 { get; private set; } = null!;
    public Config<bool> Tms570Spi3 { get; private set; } = null!;
    public Config<bool> Tms570Spi4 { get; private set; } = null!;
    public Config<bool> Tms570Spi5 { get; private set; } = null!;
    public Config<bool> Tms570Sci1 { get; private set; } = null!;
    public Config<bool> Tms570Sci2 { get; private set; } = null!;

    internal Tms570PeripheralSupportMenu() : base("TMS570 Peripheral Support")
    {
        Tms570Mibadc = this.Config<bool>("TMS570_MIBADC")
            .Prompt("MibADC")
            .Default(false);

        Tms570Dcan1 = this.Config<bool>("TMS570_DCAN1")
            .Prompt("Controller Area Network 1 (DCAN1)")
            .Default(false);

        Tms570Dcan2 = this.Config<bool>("TMS570_DCAN2")
            .Prompt("Controller Area Network 1 (DCAN2)")
            .Default(false);

        Tms570Qep = this.Config<bool>("TMS570_QEP")
            .Prompt("Enhanced Quadrature Encoder Unit (eQEP)")
            .Default(false);

        Tms570N2het = this.Config<bool>("TMS570_N2HET")
            .Prompt("High-End Timer (N2HET)")
            .Default(false);

        Tms570Dcan12 = this.Config<bool>("TMS570_DCAN1")
            .Prompt("Controller Area Network 1 (D")
            .Default(false);

        if (Symbols.Tms570HaveSpi4.Value)
        {
            Tms570Spi1 = this.Config<bool>("TMS570_SPI1")
                .Prompt("SPI1")
                .Default(false);
            if (Symbols.Tms570Spi1.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Tms570Spi.Raw = "y";
            }
        }

        if (Symbols.Tms570HaveSpi2.Value)
        {
            Tms570Spi2 = this.Config<bool>("TMS570_SPI2")
                .Prompt("SPI2")
                .Default(false);
            if (Symbols.Tms570Spi2.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Tms570Spi.Raw = "y";
            }
        }

        if (Symbols.Tms570HaveSpi3.Value)
        {
            Tms570Spi3 = this.Config<bool>("TMS570_SPI3")
                .Prompt("SPI3")
                .Default(false);
            if (Symbols.Tms570Spi3.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Tms570Spi.Raw = "y";
            }
        }

        if (Symbols.Tms570HaveSpi4.Value)
        {
            Tms570Spi4 = this.Config<bool>("TMS570_SPI4")
                .Prompt("SPI4")
                .Default(false);
            if (Symbols.Tms570Spi4.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Tms570Spi.Raw = "y";
            }
        }

        if (Symbols.Tms570HaveSpi5.Value)
        {
            Tms570Spi5 = this.Config<bool>("TMS570_SPI5")
                .Prompt("SPI5")
                .Default(false);
            if (Symbols.Tms570Spi5.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Tms570Spi.Raw = "y";
            }
        }

        Tms570Sci1 = this.Config<bool>("TMS570_SCI1")
            .Prompt("Serial Communication Interface 1 (SCI1)")
            .Default(false);
        if (Symbols.Tms570Sci1.Value)
        {
            Symbols.Sci1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.Tms570HaveSci2.Value)
        {
            Tms570Sci2 = this.Config<bool>("TMS570_SCI2")
                .Prompt("Serial Communication Interface 2 (SCI2)")
                .Default(false);
            if (Symbols.Tms570Sci2.Value)
            {
                Symbols.Sci1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }
    }
}
