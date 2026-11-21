using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Rv32m1;

internal sealed class Rv32m1Menu : Menu
{
    public enum Rv32m1ChipSelection { Ri5cy }
    public Choice<Rv32m1ChipSelection> SelectedRv32m1ChipSelection { get; private set; } = null!;
    public Rv32m1PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Rv32m1Menu()
    {
        this.Comment("RV32M1 Configuration Options");

        if (Symbols.ArchChipRv32m1.Value)
        {
            SelectedRv32m1ChipSelection = this.Choice<Rv32m1ChipSelection>(choice =>
            {
                choice.Prompt("RV32M1 Chip Selection");
                choice.Default(Rv32m1ChipSelection.Ri5cy);

                choice.Option(Rv32m1ChipSelection.Ri5cy, "ARCH_CHIP_RV32M1_RI5CY", "RV32M1_RI5CY")
                    .Help("RV32M1 RI5CY, RV32IMC 256KB SRAM, 1MB FLASH.");
                if (choice.Is(Rv32m1ChipSelection.Ri5cy))
                {
                    Symbols.Rv32m1HaveItcm.Value = true;
                    Symbols.Rv32m1HaveTstmr.Value = true;
                }
            });
        }

        PeripheralSupport = this.Add(new Rv32m1PeripheralSupportMenu());
    }
}

internal sealed class Rv32m1PeripheralSupportMenu : Menu
{
    public Config<bool> Rv32m1HaveLpuart0 { get; private set; } = null!;
    public Config<bool> Rv32m1HaveLpuart1 { get; private set; } = null!;
    public Config<bool> Rv32m1HaveLpuart2 { get; private set; } = null!;
    public Config<bool> Rv32m1HaveLpuart3 { get; private set; } = null!;
    public Config<bool> Rv32m1HaveItcm { get; private set; } = null!;
    public Config<bool> Rv32m1HaveTstmr { get; private set; } = null!;
    public Config<bool> Rv32m1Lpuart { get; private set; } = null!;
    public Config<bool> Rv32m1Serialdriver { get; private set; } = null!;
    public Config<bool> Rv32m1Lpuart0 { get; private set; } = null!;
    public Config<bool> Rv32m1Lpuart1 { get; private set; } = null!;
    public Config<bool> Rv32m1Lpuart2 { get; private set; } = null!;
    public Config<bool> Rv32m1Lpuart3 { get; private set; } = null!;
    public Config<bool> Rv32m1Itcm { get; private set; } = null!;
    public Config<bool> Rv32m1Tstmr { get; private set; } = null!;
    public Rv32m1LpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;

    internal Rv32m1PeripheralSupportMenu() : base("RV32M1 Peripheral Support")
    {
        Rv32m1HaveLpuart0 = this.Config<bool>("RV32M1_HAVE_LPUART0")
            .Default(true);

        Rv32m1HaveLpuart1 = this.Config<bool>("RV32M1_HAVE_LPUART1")
            .Default(true);

        Rv32m1HaveLpuart2 = this.Config<bool>("RV32M1_HAVE_LPUART2")
            .Default(true);

        Rv32m1HaveLpuart3 = this.Config<bool>("RV32M1_HAVE_LPUART3")
            .Default(true);

        Rv32m1HaveItcm = this.Config<bool>("RV32M1_HAVE_ITCM")
            .Default(false);

        Rv32m1HaveTstmr = this.Config<bool>("RV32M1_HAVE_TSTMR")
            .Default(true);

        Rv32m1Lpuart = this.Config<bool>("RV32M1_LPUART")
            .Default(false);

        Rv32m1Serialdriver = this.Config<bool>("RV32M1_SERIALDRIVER")
            .Default(false);

        if (Rv32m1HaveLpuart0.Value)
        {
            Rv32m1Lpuart0 = this.Config<bool>("RV32M1_LPUART0")
                .Prompt("LPUART0")
                .Default(false);
            if (Symbols.Rv32m1Lpuart0.Value)
            {
                Symbols.Rv32m1Lpuart.Value = true;
            }
        }

        if (Rv32m1HaveLpuart1.Value)
        {
            Rv32m1Lpuart1 = this.Config<bool>("RV32M1_LPUART1")
                .Prompt("LPUART1")
                .Default(false);
            if (Symbols.Rv32m1Lpuart1.Value)
            {
                Symbols.Rv32m1Lpuart.Value = true;
            }
        }

        if (Rv32m1HaveLpuart2.Value)
        {
            Rv32m1Lpuart2 = this.Config<bool>("RV32M1_LPUART2")
                .Prompt("LPUART2")
                .Default(false);
            if (Symbols.Rv32m1Lpuart2.Value)
            {
                Symbols.Rv32m2Lpuart.Raw = "y";
            }
        }

        if (Rv32m1HaveLpuart3.Value)
        {
            Rv32m1Lpuart3 = this.Config<bool>("RV32M1_LPUART3")
                .Prompt("LPUART3")
                .Default(false);
            if (Symbols.Rv32m1Lpuart3.Value)
            {
                Symbols.Rv32m2Lpuart.Raw = "y";
            }
        }

        if (Rv32m1HaveItcm.Value)
        {
            Rv32m1Itcm = this.Config<bool>("RV32M1_ITCM")
                .Prompt("ITCM")
                .Default(false);
        }

        if (Rv32m1HaveTstmr.Value)
        {
            Rv32m1Tstmr = this.Config<bool>("RV32M1_TSTMR")
                .Prompt("TSTMR")
                .Default(false);
        }

        if (Rv32m1Lpuart.Value)
        {
            LpuartConfiguration = this.Add(new Rv32m1LpuartConfigurationMenu());
        }
    }
}

internal sealed class Rv32m1LpuartConfigurationMenu : Menu
{
    public enum Lpuart0DriverConfiguration { Serialdriver }
    public enum Lpuart1DriverConfiguration { Serialdriver }
    public enum Lpuart2DriverConfiguration { Serialdriver }
    public enum Lpuart3DriverConfiguration { Serialdriver }
    public Choice<Lpuart0DriverConfiguration> SelectedLpuart0DriverConfiguration { get; private set; } = null!;
    public Choice<Lpuart1DriverConfiguration> SelectedLpuart1DriverConfiguration { get; private set; } = null!;
    public Choice<Lpuart2DriverConfiguration> SelectedLpuart2DriverConfiguration { get; private set; } = null!;
    public Choice<Lpuart3DriverConfiguration> SelectedLpuart3DriverConfiguration { get; private set; } = null!;

    internal Rv32m1LpuartConfigurationMenu() : base("LPUART Configuration")
    {
        this.Comment("LPUART Device Configuration");

        if (Symbols.Rv32m1Lpuart0.Value)
        {
            SelectedLpuart0DriverConfiguration = this.Choice<Lpuart0DriverConfiguration>(choice =>
            {
                choice.Prompt("LPUART0 Driver Configuration");
                choice.Default(Lpuart0DriverConfiguration.Serialdriver);

                choice.Option(Lpuart0DriverConfiguration.Serialdriver, "RV32M1_LPUART0_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Lpuart0DriverConfiguration.Serialdriver))
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Rv32m1Serialdriver.Value = true;
                    Symbols.Lpuart0Serialdriver.Value = true;
                }
            });
        }

        if (SelectedLpuart0DriverConfiguration.Is(Lpuart0DriverConfiguration.Serialdriver))
        {
        }

        if (Symbols.Rv32m1Lpuart1.Value)
        {
            SelectedLpuart1DriverConfiguration = this.Choice<Lpuart1DriverConfiguration>(choice =>
            {
                choice.Prompt("LPUART1 Driver Configuration");
                choice.Default(Lpuart1DriverConfiguration.Serialdriver);

                choice.Option(Lpuart1DriverConfiguration.Serialdriver, "RV32M1_LPUART1_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Lpuart1DriverConfiguration.Serialdriver))
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Rv32m1Serialdriver.Value = true;
                    Symbols.Lpuart1Serialdriver.Value = true;
                }
            });
        }

        if (SelectedLpuart1DriverConfiguration.Is(Lpuart1DriverConfiguration.Serialdriver))
        {
        }

        if (Symbols.Rv32m1Lpuart2.Value)
        {
            SelectedLpuart2DriverConfiguration = this.Choice<Lpuart2DriverConfiguration>(choice =>
            {
                choice.Prompt("LPUART2 Driver Configuration");
                choice.Default(Lpuart2DriverConfiguration.Serialdriver);

                choice.Option(Lpuart2DriverConfiguration.Serialdriver, "RV32M1_LPUART2_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Lpuart2DriverConfiguration.Serialdriver))
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Rv32m1Serialdriver.Value = true;
                    Symbols.Lpuart2Serialdriver.Value = true;
                }
            });
        }

        if (SelectedLpuart2DriverConfiguration.Is(Lpuart2DriverConfiguration.Serialdriver))
        {
        }

        if (Symbols.Rv32m1Lpuart3.Value)
        {
            SelectedLpuart3DriverConfiguration = this.Choice<Lpuart3DriverConfiguration>(choice =>
            {
                choice.Prompt("LPUART3 Driver Configuration");
                choice.Default(Lpuart3DriverConfiguration.Serialdriver);

                choice.Option(Lpuart3DriverConfiguration.Serialdriver, "RV32M1_LPUART3_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Lpuart3DriverConfiguration.Serialdriver))
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Rv32m1Serialdriver.Value = true;
                    Symbols.Lpuart3Serialdriver.Value = true;
                }
            });
        }

        if (SelectedLpuart3DriverConfiguration.Is(Lpuart3DriverConfiguration.Serialdriver))
        {
        }
    }
}
