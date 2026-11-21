using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32LpuartMenu : Menu
{
    public enum Lpuart1DriverConfiguration { Serialdriver, Value1wiredriver }
    public Config<bool> Lpuart1Rxdma { get; private set; } = null!;
    public Choice<Lpuart1DriverConfiguration> SelectedLpuart1DriverConfiguration { get; private set; } = null!;
    public Config<bool> Lpuart1Rs485 { get; private set; } = null!;
    public Config<int> Lpuart1Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Lpuart1Txdma { get; private set; } = null!;
    public Config<bool> Lpuart1UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Lpuart1UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Lpuart1UnconfigDirOnClose { get; private set; } = null!;

    internal Stm32LpuartMenu()
    {
        if (Symbols.Stm32Lpuart1.Value && Symbols.Lpuart1Serialdriver.Value && Symbols.Stm32Dma.Value)
        {
            Lpuart1Rxdma = this.Config<bool>("LPUART1_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Lpuart1.Value)
        {
            SelectedLpuart1DriverConfiguration = this.Choice<Lpuart1DriverConfiguration>(choice =>
            {
                choice.Prompt("LPUART1 Driver Configuration");
                choice.Default(Lpuart1DriverConfiguration.Serialdriver);

                choice.Option(Lpuart1DriverConfiguration.Serialdriver, "STM32_LPUART1_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Lpuart1DriverConfiguration.Serialdriver))
                {
                    Symbols.Lpuart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Lpuart1DriverConfiguration.Value1wiredriver, "STM32_LPUART1_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Lpuart1DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Lpuart1.Value && Symbols.Lpuart1Serialdriver.Value)
        {
            Lpuart1Rs485 = this.Config<bool>("LPUART1_RS485")
                .Prompt("RS-485 on LPUART1")
                .Help("Enable RS-485 interface on LPUART1. Your board config will have to\nprovide GPIO_LPUART1_RS485_DIR pin definition. Currently it cannot be\nused with LPUART1_RXDMA.");
        }

        if (Lpuart1Rs485.Value)
        {
            Lpuart1Rs485DirPolarity = this.Config<int>("LPUART1_RS485_DIR_POLARITY")
                .Prompt("LPUART1 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on LPUART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (SelectedLpuart1DriverConfiguration.Is(Lpuart1DriverConfiguration.Serialdriver))
        {
            if (Symbols.Stm32Dma1.Value)
            {
                Lpuart1Txdma = this.Config<bool>("LPUART1_TXDMA")
                    .Prompt("LPUART1 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
            }
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Lpuart1Serialdriver.Value)
        {
            Lpuart1UnconfigRxOnClose = this.Config<bool>("LPUART1_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure LPUART1 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Lpuart1Serialdriver.Value)
        {
            Lpuart1UnconfigTxOnClose = this.Config<bool>("LPUART1_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure LPUART1 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Lpuart1Serialdriver.Value && Lpuart1Rs485.Value)
        {
            Lpuart1UnconfigDirOnClose = this.Config<bool>("LPUART1_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure LPUART1 DIR pin on close");
        }
    }
}
