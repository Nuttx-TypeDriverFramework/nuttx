using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc;

internal sealed class MisocMenu : Menu
{
    public enum MisocChipSelection { Lm32, Minerva, MisocCustom }
    public Choice<MisocChipSelection> SelectedMisocChipSelection { get; private set; } = null!;
    public Config<string> ArchChip { get; private set; } = null!;
    public MisocPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> MisocUart { get; private set; } = null!;
    public Config<int> MisocUartRxBufSize { get; private set; } = null!;
    public Config<int> MisocUartTxBufSize { get; private set; } = null!;

    internal MisocMenu()
    {
        if (Symbols.ArchMisoc.Value)
        {
            SelectedMisocChipSelection = this.Choice<MisocChipSelection>(choice =>
            {
                choice.Prompt("Misoc Chip Selection");
                choice.Default(MisocChipSelection.Lm32);

                choice.Option(MisocChipSelection.Lm32, "ARCH_CHIP_LM32", "LM32")
                    .Help("LM32 Chip Selected");
                if (choice.Is(MisocChipSelection.Lm32))
                {
                    Symbols.MisocHaveUart1.Value = true;
                }

                choice.Option(MisocChipSelection.Minerva, "ARCH_CHIP_MINERVA", "MINERVA")
                    .Help("LambdaConcept MINERVAL Chip Selected");
                if (choice.Is(MisocChipSelection.Minerva))
                {
                    Symbols.MisocHaveUart1.Value = true;
                }

                choice.Option(MisocChipSelection.MisocCustom, "ARCH_CHIP_MISOC_CUSTOM", "Custom MISOC chip")
                    .Help("Select this option if there is no directory for the chip under arch/misoc/src/.");
                if (choice.Is(MisocChipSelection.MisocCustom))
                {
                    Symbols.ArchChipCustom.Value = true;
                }
            });

            ArchChip = this.Config<string>("ARCH_CHIP")
                .Default("lm32", when: () => SelectedMisocChipSelection.Is(MisocChipSelection.Lm32))
                .Default("minerva", when: () => SelectedMisocChipSelection.Is(MisocChipSelection.Minerva));

            PeripheralSupport = this.Add(new MisocPeripheralSupportMenu());

            MisocUart = this.Config<bool>("MISOC_UART");

            if (MisocUart.Value)
            {
                MisocUartRxBufSize = this.Config<int>("MISOC_UART_RX_BUF_SIZE")
                    .Prompt("UART RX Buffer size")
                    .Default(64)
                    .Help("Size of RX buffers for MISOC UARTs");
            }

            if (MisocUart.Value)
            {
                MisocUartTxBufSize = this.Config<int>("MISOC_UART_TX_BUF_SIZE")
                    .Prompt("UART TX Buffer size")
                    .Default(64)
                    .Help("Size of TX buffers for MISOC UARTs");
            }

            if (SelectedMisocChipSelection.Is(MisocChipSelection.Lm32))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc.Src.Lm32.Lm32Menu>();
            }

            if (SelectedMisocChipSelection.Is(MisocChipSelection.Minerva))
            {
                this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Misoc.Src.Minerva.MinervaMenu>();
            }
        }
    }
}

internal sealed class MisocPeripheralSupportMenu : Menu
{
    public Config<bool> MisocHaveUart1 { get; private set; } = null!;
    public Config<bool> MisocUart1 { get; private set; } = null!;
    public Config<bool> MisocEthernet { get; private set; } = null!;

    internal MisocPeripheralSupportMenu() : base("MISOC Peripheral Support")
    {
        MisocHaveUart1 = this.Config<bool>("MISOC_HAVE_UART1")
            .Default(false);
        if (Symbols.MisocHaveUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }

        MisocUart1 = this.Config<bool>("MISOC_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.MisocUart1.Value)
        {
            Symbols.ArchHaveUart1.Raw = "y";
            Symbols.MisocUart.Value = true;
        }

        MisocEthernet = this.Config<bool>("MISOC_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.MisocEthernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }
    }
}
