using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Hpm6000;

internal sealed class Hpm6000Menu : Menu
{
    public enum Hpm6000ChipSelection { Hpm6360ipa }
    public Choice<Hpm6000ChipSelection> SelectedHpm6000ChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyHpm6360 { get; private set; } = null!;
    public Hpm6000PeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;

    internal Hpm6000Menu()
    {
        this.Comment("HPM6000 Configuration Options");

        if (Symbols.ArchChipHpm6000.Value)
        {
            SelectedHpm6000ChipSelection = this.Choice<Hpm6000ChipSelection>(choice =>
            {
                choice.Prompt("HPM6000 Chip Selection");
                choice.Default(Hpm6000ChipSelection.Hpm6360ipa);

                choice.Option(Hpm6000ChipSelection.Hpm6360ipa, "ARCH_CHIP_HPM6360IPA", "HPM6360IPA");
                if (choice.Is(Hpm6000ChipSelection.Hpm6360ipa))
                {
                    Symbols.ArchFamilyHpm6360.Value = true;
                }
            });
        }

        ArchFamilyHpm6360 = this.Config<bool>("ARCH_FAMILY_HPM6360")
            .Default(false);
        if (Symbols.ArchFamilyHpm6360.Value)
        {
            Symbols.ArchFamilyHpm6300.Raw = "y";
        }

        PeripheralSelection = this.Add(new Hpm6000PeripheralSelectionMenu());
    }
}

internal sealed class Hpm6000PeripheralSelectionMenu : Menu
{
    public Config<bool> HpmEnet { get; private set; } = null!;
    public Hpm6000WatchdogMenu Watchdog { get; private set; } = null!;
    public Hpm6000UartPeripheralsMenu UartPeripherals { get; private set; } = null!;

    internal Hpm6000PeripheralSelectionMenu() : base("HPM6000 Peripheral Selection")
    {
        HpmEnet = this.Config<bool>("HPM_ENET")
            .Prompt("Ethernet")
            .Default(false);

        Watchdog = this.Add(new Hpm6000WatchdogMenu());

        UartPeripherals = this.Add(new Hpm6000UartPeripheralsMenu());
    }
}

internal sealed class Hpm6000WatchdogMenu : Menu
{
    public Config<bool> HpmWdog0 { get; private set; } = null!;
    public Config<bool> HpmWdog1 { get; private set; } = null!;
    public Config<bool> HpmWdog2 { get; private set; } = null!;

    internal Hpm6000WatchdogMenu() : base("Watchdog")
    {
        HpmWdog0 = this.Config<bool>("HPM_WDOG0")
            .Prompt("WDOG0")
            .Default(false);

        HpmWdog1 = this.Config<bool>("HPM_WDOG1")
            .Prompt("WDOG1")
            .Default(false);

        HpmWdog2 = this.Config<bool>("HPM_WDOG2")
            .Prompt("WDOG2")
            .Default(false);
    }
}

internal sealed class Hpm6000UartPeripheralsMenu : Menu
{
    public Config<bool> HpmUart0 { get; private set; } = null!;
    public Config<bool> HpmUart1 { get; private set; } = null!;
    public Config<bool> HpmUart2 { get; private set; } = null!;
    public Config<bool> HpmUart3 { get; private set; } = null!;
    public Config<bool> HpmUart4 { get; private set; } = null!;
    public Config<bool> HpmUart5 { get; private set; } = null!;
    public Config<bool> HpmUart6 { get; private set; } = null!;
    public Config<bool> HpmUart7 { get; private set; } = null!;
    public Config<bool> HpmPuart { get; private set; } = null!;

    internal Hpm6000UartPeripheralsMenu() : base("UART Peripherals")
    {
        HpmUart0 = this.Config<bool>("HPM_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.HpmUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart1 = this.Config<bool>("HPM_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.HpmUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart2 = this.Config<bool>("HPM_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.HpmUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart3 = this.Config<bool>("HPM_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.HpmUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart4 = this.Config<bool>("HPM_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.HpmUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart5 = this.Config<bool>("HPM_UART5")
            .Prompt("UART5")
            .Default(false);
        if (Symbols.HpmUart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart6 = this.Config<bool>("HPM_UART6")
            .Prompt("UART6")
            .Default(false);
        if (Symbols.HpmUart6.Value)
        {
            Symbols.Uart6Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmUart7 = this.Config<bool>("HPM_UART7")
            .Prompt("UART7")
            .Default(false);
        if (Symbols.HpmUart7.Value)
        {
            Symbols.Uart7Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }

        HpmPuart = this.Config<bool>("HPM_PUART")
            .Prompt("PUART")
            .Default(false);
        if (Symbols.HpmPuart.Value)
        {
            Symbols.PuartSerialdriver.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.HpmHaveUart.Raw = "y";
        }
    }
}
