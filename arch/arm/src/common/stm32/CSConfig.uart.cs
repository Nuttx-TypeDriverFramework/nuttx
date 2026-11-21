using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32UartMenu : Menu
{
    public enum Usart1DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Usart2DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Usart3DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Uart4DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart5DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart6DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Usart4DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart5DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart7DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart8DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart7DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Uart8DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public Config<bool> Stm32Usart1HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart1HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart2HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart2HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart3HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart3HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart4HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart4HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart5HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart5HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart6HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Usart6HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart7HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart7HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart8HaveRxdma { get; private set; } = null!;
    public Config<bool> Stm32Uart8HaveTxdma { get; private set; } = null!;
    public Config<bool> Stm321wiredriver { get; private set; } = null!;
    public Config<bool> Usart1Rxdma { get; private set; } = null!;
    public Config<bool> Usart1Txdma { get; private set; } = null!;
    public Config<bool> Usart2Rxdma { get; private set; } = null!;
    public Config<bool> Usart2Txdma { get; private set; } = null!;
    public Config<bool> Usart3Rxdma { get; private set; } = null!;
    public Config<bool> Usart3Txdma { get; private set; } = null!;
    public Config<bool> Uart4Rxdma { get; private set; } = null!;
    public Config<bool> Uart4Txdma { get; private set; } = null!;
    public Config<bool> Uart5Rxdma { get; private set; } = null!;
    public Config<bool> Uart5Txdma { get; private set; } = null!;
    public Config<bool> Usart6Rxdma { get; private set; } = null!;
    public Config<bool> Usart6Txdma { get; private set; } = null!;
    public Config<bool> Uart7Rxdma { get; private set; } = null!;
    public Config<bool> Uart7Txdma { get; private set; } = null!;
    public Config<bool> Uart8Rxdma { get; private set; } = null!;
    public Config<bool> Uart8Txdma { get; private set; } = null!;
    public Config<bool> Stm32SerialDisableReordering { get; private set; } = null!;
    public Choice<Usart1DriverConfiguration> SelectedUsart1DriverConfiguration { get; private set; } = null!;
    public Choice<Usart2DriverConfiguration> SelectedUsart2DriverConfiguration { get; private set; } = null!;
    public Choice<Usart3DriverConfiguration> SelectedUsart3DriverConfiguration { get; private set; } = null!;
    public Choice<Uart4DriverConfiguration> SelectedUart4DriverConfiguration { get; private set; } = null!;
    public Choice<Uart5DriverConfiguration> SelectedUart5DriverConfiguration { get; private set; } = null!;
    public Choice<Usart6DriverConfiguration> SelectedUsart6DriverConfiguration { get; private set; } = null!;
    public Choice<Usart4DriverConfiguration> SelectedUsart4DriverConfiguration { get; private set; } = null!;
    public Choice<Usart5DriverConfiguration> SelectedUsart5DriverConfiguration { get; private set; } = null!;
    public Choice<Usart7DriverConfiguration> SelectedUsart7DriverConfiguration { get; private set; } = null!;
    public Choice<Usart8DriverConfiguration> SelectedUsart8DriverConfiguration { get; private set; } = null!;
    public Choice<Uart7DriverConfiguration> SelectedUart7DriverConfiguration { get; private set; } = null!;
    public Choice<Uart8DriverConfiguration> SelectedUart8DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart1Rs485 { get; private set; } = null!;
    public Config<int> Usart1Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart2Rs485 { get; private set; } = null!;
    public Config<int> Usart2Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart3Rs485 { get; private set; } = null!;
    public Config<int> Usart3Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart4Rs485 { get; private set; } = null!;
    public Config<int> Uart4Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart5Rs485 { get; private set; } = null!;
    public Config<int> Uart5Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart6Rs485 { get; private set; } = null!;
    public Config<int> Usart6Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart7Rs485 { get; private set; } = null!;
    public Config<int> Uart7Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart8Rs485 { get; private set; } = null!;
    public Config<int> Uart8Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart9Rs485 { get; private set; } = null!;
    public Config<int> Uart9Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart9Rxdma { get; private set; } = null!;
    public Config<bool> Usart10Rs485 { get; private set; } = null!;
    public Config<int> Usart10Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart10Rxdma { get; private set; } = null!;
    public Config<bool> Usart11Rs485 { get; private set; } = null!;
    public Config<int> Usart11Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart11Rxdma { get; private set; } = null!;
    public Config<bool> Uart12Rs485 { get; private set; } = null!;
    public Config<int> Uart12Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart12Rxdma { get; private set; } = null!;
    public Config<int> Stm32SerialRxdmaBufferSize { get; private set; } = null!;
    public Config<bool> Stm32FlowcontrolBroken { get; private set; } = null!;
    public Config<bool> Stm32UsartBreaks { get; private set; } = null!;
    public Config<bool> Stm32SerialbrkBsdcompat { get; private set; } = null!;
    public Config<bool> Stm32UsartSinglewire { get; private set; } = null!;
    public Config<int> Stm32PmSerialActivity { get; private set; } = null!;
    public Config<bool> Usart1UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart1UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart1UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Usart2UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart2UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart2UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Usart3UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart3UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart3UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart4UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart4UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart4UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart5UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart5UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart5UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Usart6UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart6UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart6UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart7UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart7UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart7UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart8UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart8UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart8UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart9UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart9UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart9UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Usart10UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart10UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart10UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Usart11UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Usart11UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Usart11UnconfigDirOnClose { get; private set; } = null!;
    public Config<bool> Uart12UnconfigRxOnClose { get; private set; } = null!;
    public Config<bool> Uart12UnconfigTxOnClose { get; private set; } = null!;
    public Config<bool> Uart12UnconfigDirOnClose { get; private set; } = null!;
    public Config<int> Usart1RxfifoThres { get; private set; } = null!;
    public Config<int> Usart2RxfifoThres { get; private set; } = null!;
    public Config<int> Usart3RxfifoThres { get; private set; } = null!;
    public Config<int> Uart4RxfifoThres { get; private set; } = null!;
    public Config<int> Uart5RxfifoThres { get; private set; } = null!;
    public Config<int> Usart6RxfifoThres { get; private set; } = null!;
    public Config<int> Uart7RxfifoThres { get; private set; } = null!;
    public Config<int> Uart8RxfifoThres { get; private set; } = null!;
    public Config<bool> Stm32UsartInvert { get; private set; } = null!;
    public Config<bool> Stm32UsartSwap { get; private set; } = null!;

    internal Stm32UartMenu()
    {
        Stm32Usart1HaveRxdma = this.Config<bool>("STM32_USART1_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l4s9xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l562xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32u585xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32wb.Value && Symbols.Stm32Dma.Value);

        Stm32Usart1HaveTxdma = this.Config<bool>("STM32_USART1_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value);

        Stm32Usart2HaveRxdma = this.Config<bool>("STM32_USART2_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l4s9xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l562xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32u585xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value));

        Stm32Usart2HaveTxdma = this.Config<bool>("STM32_USART2_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value);

        Stm32Usart3HaveRxdma = this.Config<bool>("STM32_USART3_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l4s9xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l562xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32u585xx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dmamux.Value));

        Stm32Usart3HaveTxdma = this.Config<bool>("STM32_USART3_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value);

        Stm32Uart4HaveRxdma = this.Config<bool>("STM32_UART4_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l4s9xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l562xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32u585xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value));

        Stm32Uart4HaveTxdma = this.Config<bool>("STM32_UART4_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value);

        Stm32Uart5HaveRxdma = this.Config<bool>("STM32_UART5_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l4s9xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l562xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32u585xx.Value && (Symbols.Stm32Dma2.Value || Symbols.Stm32Dmamux.Value));

        Stm32Uart5HaveTxdma = this.Config<bool>("STM32_UART5_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f37xx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g4xxx.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32l15xx.Value && Symbols.Stm32Dma1.Value);

        Stm32Usart6HaveRxdma = this.Config<bool>("STM32_USART6_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma2.Value);

        Stm32Usart6HaveTxdma = this.Config<bool>("STM32_USART6_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f20xx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f4xxx.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma2.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma2.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma2.Value);

        Stm32Uart7HaveRxdma = this.Config<bool>("STM32_UART7_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value);

        Stm32Uart7HaveTxdma = this.Config<bool>("STM32_UART7_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value);

        Stm32Uart8HaveRxdma = this.Config<bool>("STM32_UART8_HAVE_RXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32h56xxx.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & (RuleValue)(Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value);

        Stm32Uart8HaveTxdma = this.Config<bool>("STM32_UART8_HAVE_TXDMA")
            .Default(true, when: static () => Symbols.Stm32Stm32c0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32f779ax.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.Stm32Stm32g0.Value && Symbols.Stm32Dma1.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32h755xi.Raw & Symbols.Stm32Dma1.Raw)
            .Default(true, when: static () => Symbols.Stm32Stm32l0.Value && Symbols.Stm32Dma1.Value);

        Stm321wiredriver = this.Config<bool>("STM32_1WIREDRIVER");

        if (Symbols.Stm32Usart1.Value && Symbols.Usart1Serialdriver.Value && Stm32Usart1HaveRxdma.Value)
        {
            Usart1Rxdma = this.Config<bool>("USART1_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Usart1.Value && Symbols.Usart1Serialdriver.Value && Stm32Usart1HaveTxdma.Value)
        {
            Usart1Txdma = this.Config<bool>("USART1_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Usart2.Value && Symbols.Usart2Serialdriver.Value && Stm32Usart2HaveRxdma.Value)
        {
            Usart2Rxdma = this.Config<bool>("USART2_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Usart2.Value && Symbols.Usart2Serialdriver.Value && Stm32Usart2HaveTxdma.Value)
        {
            Usart2Txdma = this.Config<bool>("USART2_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Usart3.Value && Symbols.Usart3Serialdriver.Value && Stm32Usart3HaveRxdma.Value)
        {
            Usart3Rxdma = this.Config<bool>("USART3_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Usart3.Value && Symbols.Usart3Serialdriver.Value && Stm32Usart3HaveTxdma.Value)
        {
            Usart3Txdma = this.Config<bool>("USART3_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Uart4.Value && Symbols.Uart4Serialdriver.Value && Stm32Uart4HaveRxdma.Value)
        {
            Uart4Rxdma = this.Config<bool>("UART4_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Uart4.Value && Symbols.Uart4Serialdriver.Value && Stm32Uart4HaveTxdma.Value)
        {
            Uart4Txdma = this.Config<bool>("UART4_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Uart5.Value && Symbols.Uart5Serialdriver.Value && Stm32Uart5HaveRxdma.Value)
        {
            Uart5Rxdma = this.Config<bool>("UART5_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Uart5.Value && Symbols.Uart5Serialdriver.Value && Stm32Uart5HaveTxdma.Value)
        {
            Uart5Txdma = this.Config<bool>("UART5_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Usart6.Value && Symbols.Usart6Serialdriver.Value && Stm32Usart6HaveRxdma.Value)
        {
            Usart6Rxdma = this.Config<bool>("USART6_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Usart6.Value && Symbols.Usart6Serialdriver.Value && Stm32Usart6HaveTxdma.Value)
        {
            Usart6Txdma = this.Config<bool>("USART6_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Uart7.Value && Symbols.Uart7Serialdriver.Value && Stm32Uart7HaveRxdma.Value)
        {
            Uart7Rxdma = this.Config<bool>("UART7_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Uart7.Value && Symbols.Uart7Serialdriver.Value && Stm32Uart7HaveTxdma.Value)
        {
            Uart7Txdma = this.Config<bool>("UART7_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Uart8.Value && Symbols.Uart8Serialdriver.Value && Stm32Uart8HaveRxdma.Value)
        {
            Uart8Rxdma = this.Config<bool>("UART8_RXDMA")
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Stm32Uart8.Value && Symbols.Uart8Serialdriver.Value && Stm32Uart8HaveTxdma.Value)
        {
            Uart8Txdma = this.Config<bool>("UART8_TXDMA")
                .Help("In high data rate usage, Tx DMA may reduce CPU load");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32SerialDisableReordering = this.Config<bool>("STM32_SERIAL_DISABLE_REORDERING")
                .Prompt("Disable reordering of ttySx devices.")
                .Help("NuttX per default reorders the serial ports (/dev/ttySx) so that the\nconsole is always on /dev/ttyS0. If more than one UART is in use this\ncan, however, have the side-effect that all port mappings\n(hardware USART1 -> /dev/ttyS0) change if the console is moved to another\nUART. This is in particular relevant if a project uses the USB console\nin some boards and a serial console in other boards, but does not\nwant the side effect of having all serial port names change when just\nthe console is moved from serial to USB.");
        }

        if (Symbols.Stm32Usart1.Value)
        {
            SelectedUsart1DriverConfiguration = this.Choice<Usart1DriverConfiguration>(choice =>
            {
                choice.Prompt("USART1 Driver Configuration");
                choice.Default(Usart1DriverConfiguration.Serialdriver);

                choice.Option(Usart1DriverConfiguration.Serialdriver, "STM32_USART1_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart1DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart1DriverConfiguration.Value1wiredriver, "STM32_USART1_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart1DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart1DriverConfiguration.Hciuart, "STM32_USART1_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart1DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Usart2.Value)
        {
            SelectedUsart2DriverConfiguration = this.Choice<Usart2DriverConfiguration>(choice =>
            {
                choice.Prompt("USART2 Driver Configuration");
                choice.Default(Usart2DriverConfiguration.Serialdriver);

                choice.Option(Usart2DriverConfiguration.Serialdriver, "STM32_USART2_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart2DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart2Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart2DriverConfiguration.Value1wiredriver, "STM32_USART2_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart2DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart2DriverConfiguration.Hciuart, "STM32_USART2_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart2DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Usart3.Value)
        {
            SelectedUsart3DriverConfiguration = this.Choice<Usart3DriverConfiguration>(choice =>
            {
                choice.Prompt("USART3 Driver Configuration");
                choice.Default(Usart3DriverConfiguration.Serialdriver);

                choice.Option(Usart3DriverConfiguration.Serialdriver, "STM32_USART3_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart3DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart3Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart3DriverConfiguration.Value1wiredriver, "STM32_USART3_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart3DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart3DriverConfiguration.Hciuart, "STM32_USART3_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart3DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Uart4.Value)
        {
            SelectedUart4DriverConfiguration = this.Choice<Uart4DriverConfiguration>(choice =>
            {
                choice.Prompt("UART4 Driver Configuration");
                choice.Default(Uart4DriverConfiguration.Serialdriver);

                choice.Option(Uart4DriverConfiguration.Serialdriver, "STM32_UART4_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart4DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Uart4DriverConfiguration.Value1wiredriver, "STM32_UART4_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart4DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Uart5.Value)
        {
            SelectedUart5DriverConfiguration = this.Choice<Uart5DriverConfiguration>(choice =>
            {
                choice.Prompt("UART5 Driver Configuration");
                choice.Default(Uart5DriverConfiguration.Serialdriver);

                choice.Option(Uart5DriverConfiguration.Serialdriver, "STM32_UART5_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart5DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart5Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Uart5DriverConfiguration.Value1wiredriver, "STM32_UART5_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart5DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Usart6.Value)
        {
            SelectedUsart6DriverConfiguration = this.Choice<Usart6DriverConfiguration>(choice =>
            {
                choice.Prompt("USART6 Driver Configuration");
                choice.Default(Usart6DriverConfiguration.Serialdriver);

                choice.Option(Usart6DriverConfiguration.Serialdriver, "STM32_USART6_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart6DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart6Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart6DriverConfiguration.Value1wiredriver, "STM32_USART6_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart6DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart6DriverConfiguration.Hciuart, "STM32_USART6_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart6DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Usart4.Value)
        {
            SelectedUsart4DriverConfiguration = this.Choice<Usart4DriverConfiguration>(choice =>
            {
                choice.Prompt("USART4 Driver Configuration");
                choice.Default(Usart4DriverConfiguration.Serialdriver);

                choice.Option(Usart4DriverConfiguration.Serialdriver, "STM32_USART4_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart4DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart4DriverConfiguration.Value1wiredriver, "STM32_USART4_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart4DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Usart5.Value)
        {
            SelectedUsart5DriverConfiguration = this.Choice<Usart5DriverConfiguration>(choice =>
            {
                choice.Prompt("USART5 Driver Configuration");
                choice.Default(Usart5DriverConfiguration.Serialdriver);

                choice.Option(Usart5DriverConfiguration.Serialdriver, "STM32_USART5_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart5DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart5Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart5DriverConfiguration.Value1wiredriver, "STM32_USART5_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart5DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Usart7.Value)
        {
            SelectedUsart7DriverConfiguration = this.Choice<Usart7DriverConfiguration>(choice =>
            {
                choice.Prompt("USART7 Driver Configuration");
                choice.Default(Usart7DriverConfiguration.Serialdriver);

                choice.Option(Usart7DriverConfiguration.Serialdriver, "STM32_USART7_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart7DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart7Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart7DriverConfiguration.Value1wiredriver, "STM32_USART7_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart7DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32Usart8.Value)
        {
            SelectedUsart8DriverConfiguration = this.Choice<Usart8DriverConfiguration>(choice =>
            {
                choice.Prompt("USART8 Driver Configuration");
                choice.Default(Usart8DriverConfiguration.Serialdriver);

                choice.Option(Usart8DriverConfiguration.Serialdriver, "STM32_USART8_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart8DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart8Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Usart8DriverConfiguration.Value1wiredriver, "STM32_USART8_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart8DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }
            });
        }

        if (Symbols.Stm32HaveIpUsart.Value && Symbols.Stm32Uart7.Value)
        {
            SelectedUart7DriverConfiguration = this.Choice<Uart7DriverConfiguration>(choice =>
            {
                choice.Prompt("UART7 Driver Configuration");
                choice.Default(Uart7DriverConfiguration.Serialdriver);

                choice.Option(Uart7DriverConfiguration.Serialdriver, "STM32_UART7_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart7DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart7Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Uart7DriverConfiguration.Value1wiredriver, "STM32_UART7_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart7DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Uart7DriverConfiguration.Hciuart, "STM32_UART7_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Uart7DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32HaveIpUsart.Value && Symbols.Stm32Uart8.Value)
        {
            SelectedUart8DriverConfiguration = this.Choice<Uart8DriverConfiguration>(choice =>
            {
                choice.Prompt("UART8 Driver Configuration");
                choice.Default(Uart8DriverConfiguration.Serialdriver);

                choice.Option(Uart8DriverConfiguration.Serialdriver, "STM32_UART8_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart8DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart8Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.Stm32Serialdriver.Value = true;
                }

                choice.Option(Uart8DriverConfiguration.Value1wiredriver, "STM32_UART8_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart8DriverConfiguration.Value1wiredriver))
                {
                    Symbols.Stm321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Uart8DriverConfiguration.Hciuart, "STM32_UART8_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Uart8DriverConfiguration.Hciuart))
                    {
                        Symbols.Stm32Hciuart.Value = true;
                    }
                }
            });
        }

        if (Symbols.Stm32Usart1.Value && Symbols.Usart1Serialdriver.Value)
        {
            Usart1Rs485 = this.Config<bool>("USART1_RS485")
                .Prompt("RS-485 on USART1")
                .Help("Enable RS-485 interface on USART1. Your board config will have to\nprovide GPIO_USART1_RS485_DIR pin definition. Currently it cannot be\nused with USART1_RXDMA.");
        }

        if (Usart1Rs485.Value)
        {
            Usart1Rs485DirPolarity = this.Config<int>("USART1_RS485_DIR_POLARITY")
                .Prompt("USART1 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on USART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Usart2.Value && Symbols.Usart2Serialdriver.Value)
        {
            Usart2Rs485 = this.Config<bool>("USART2_RS485")
                .Prompt("RS-485 on USART2")
                .Help("Enable RS-485 interface on USART2. Your board config will have to\nprovide GPIO_USART2_RS485_DIR pin definition. Currently it cannot be\nused with USART2_RXDMA.");
        }

        if (Usart2Rs485.Value)
        {
            Usart2Rs485DirPolarity = this.Config<int>("USART2_RS485_DIR_POLARITY")
                .Prompt("USART2 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on USART2. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Usart3.Value && Symbols.Usart3Serialdriver.Value)
        {
            Usart3Rs485 = this.Config<bool>("USART3_RS485")
                .Prompt("RS-485 on USART3")
                .Help("Enable RS-485 interface on USART3. Your board config will have to\nprovide GPIO_USART3_RS485_DIR pin definition. Currently it cannot be\nused with USART3_RXDMA.");
        }

        if (Usart3Rs485.Value)
        {
            Usart3Rs485DirPolarity = this.Config<int>("USART3_RS485_DIR_POLARITY")
                .Prompt("USART3 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on USART3. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Uart4.Value && Symbols.Uart4Serialdriver.Value)
        {
            Uart4Rs485 = this.Config<bool>("UART4_RS485")
                .Prompt("RS-485 on UART4")
                .Help("Enable RS-485 interface on UART4. Your board config will have to\nprovide GPIO_UART4_RS485_DIR pin definition. Currently it cannot be\nused with UART4_RXDMA.");
        }

        if (Uart4Rs485.Value)
        {
            Uart4Rs485DirPolarity = this.Config<int>("UART4_RS485_DIR_POLARITY")
                .Prompt("UART4 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on UART4. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Uart5.Value && Symbols.Uart5Serialdriver.Value)
        {
            Uart5Rs485 = this.Config<bool>("UART5_RS485")
                .Prompt("RS-485 on UART5")
                .Help("Enable RS-485 interface on UART5. Your board config will have to\nprovide GPIO_UART5_RS485_DIR pin definition. Currently it cannot be\nused with UART5_RXDMA.");
        }

        if (Uart5Rs485.Value)
        {
            Uart5Rs485DirPolarity = this.Config<int>("UART5_RS485_DIR_POLARITY")
                .Prompt("UART5 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on UART5. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Usart6.Value && Symbols.Usart6Serialdriver.Value)
        {
            Usart6Rs485 = this.Config<bool>("USART6_RS485")
                .Prompt("RS-485 on USART6")
                .Help("Enable RS-485 interface on USART6. Your board config will have to\nprovide GPIO_USART6_RS485_DIR pin definition. Currently it cannot be\nused with USART6_RXDMA.");
        }

        if (Usart6Rs485.Value)
        {
            Usart6Rs485DirPolarity = this.Config<int>("USART6_RS485_DIR_POLARITY")
                .Prompt("USART6 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on USART6. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Uart7.Value && Symbols.Uart7Serialdriver.Value)
        {
            Uart7Rs485 = this.Config<bool>("UART7_RS485")
                .Prompt("RS-485 on UART7")
                .Help("Enable RS-485 interface on UART7. Your board config will have to\nprovide GPIO_UART7_RS485_DIR pin definition. Currently it cannot be\nused with UART7_RXDMA.");
        }

        if (Uart7Rs485.Value)
        {
            Uart7Rs485DirPolarity = this.Config<int>("UART7_RS485_DIR_POLARITY")
                .Prompt("UART7 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on UART7. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Stm32Uart8.Value && Symbols.Uart8Serialdriver.Value)
        {
            Uart8Rs485 = this.Config<bool>("UART8_RS485")
                .Prompt("RS-485 on UART8")
                .Help("Enable RS-485 interface on UART8. Your board config will have to\nprovide GPIO_UART8_RS485_DIR pin definition. Currently it cannot be\nused with UART8_RXDMA.");
        }

        if (Uart8Rs485.Value)
        {
            Uart8Rs485DirPolarity = this.Config<int>("UART8_RS485_DIR_POLARITY")
                .Prompt("UART8 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on UART8. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Symbols.Uart9Serialdriver.Raw)
        {
            if (Symbols.Stm32Uart9.Value)
            {
                Uart9Rs485 = this.Config<bool>("UART9_RS485")
                    .Prompt("RS-485 on UART9")
                    .Default(false)
                    .Help("Enable RS-485 interface on UART9. Your board config will have to\nprovide GPIO_UART9_RS485_DIR pin definition. Currently it cannot be\nused with UART9_RXDMA.");
            }

            if (Uart9Rs485.Value)
            {
                Uart9Rs485DirPolarity = this.Config<int>("UART9_RS485_DIR_POLARITY")
                    .Prompt("UART9 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART9. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.Stm32Uart9.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            {
                Uart9Rxdma = this.Config<bool>("UART9_RXDMA")
                    .Prompt("UART9 RX DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }
        }

        if (Symbols.Usart10Serialdriver.Raw)
        {
            if (Symbols.Stm32Usart10.Value)
            {
                Usart10Rs485 = this.Config<bool>("USART10_RS485")
                    .Prompt("RS-485 on USART10")
                    .Default(false)
                    .Help("Enable RS-485 interface on USART10. Your board config will have to\nprovide GPIO_USART10_RS485_DIR pin definition. Currently it cannot be\nused with USART10_RXDMA.");
            }

            if (Usart10Rs485.Value)
            {
                Usart10Rs485DirPolarity = this.Config<int>("USART10_RS485_DIR_POLARITY")
                    .Prompt("USART10 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART10. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.Stm32Usart10.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            {
                Usart10Rxdma = this.Config<bool>("USART10_RXDMA")
                    .Prompt("USART10 RX DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }
        }

        if (Symbols.Usart11Serialdriver.Raw)
        {
            if (Symbols.Stm32Usart11.Value)
            {
                Usart11Rs485 = this.Config<bool>("USART11_RS485")
                    .Prompt("RS-485 on USART11")
                    .Default(false)
                    .Help("Enable RS-485 interface on USART11. Your board config will have to\nprovide GPIO_USART11_RS485_DIR pin definition. Currently it cannot be\nused with USART11_RXDMA.");
            }

            if (Usart11Rs485.Value)
            {
                Usart11Rs485DirPolarity = this.Config<int>("USART11_RS485_DIR_POLARITY")
                    .Prompt("USART11 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART11. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.Stm32Usart11.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            {
                Usart11Rxdma = this.Config<bool>("USART11_RXDMA")
                    .Prompt("USART11 RX DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }
        }

        if (Symbols.Uart12Serialdriver.Raw)
        {
            if (Symbols.Stm32Uart12.Value)
            {
                Uart12Rs485 = this.Config<bool>("UART12_RS485")
                    .Prompt("RS-485 on UART12")
                    .Default(false)
                    .Help("Enable RS-485 interface on UART12. Your board config will have to\nprovide GPIO_UART12_RS485_DIR pin definition. Currently it cannot be\nused with UART12_RXDMA.");
            }

            if (Uart12Rs485.Value)
            {
                Uart12Rs485DirPolarity = this.Config<int>("UART12_RS485_DIR_POLARITY")
                    .Prompt("UART12 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART12. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.Stm32Uart12.Value && (Symbols.Stm32Dma1.Value || Symbols.Stm32Dma2.Value))
            {
                Uart12Rxdma = this.Config<bool>("UART12_RXDMA")
                    .Prompt("UART12 RX DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }
        }

        if (Symbols.Stm32Usart.Value && Symbols.SerialRxdma.Value)
        {
            Stm32SerialRxdmaBufferSize = this.Config<int>("STM32_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("Rx DMA buffer size")
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Default(32)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half or this number of bytes.\n\nValue given here will be rounded up to next multiple of 4 bytes.");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32FlowcontrolBroken = this.Config<bool>("STM32_FLOWCONTROL_BROKEN")
                .Prompt("Use Software UART RTS flow control")
                .Help("Enable UART RTS flow control using Software. Because STM\nCurrent STM32 have broken HW based RTS behavior (they assert\nnRTS after every byte received)  Enable this setting workaround\nthis issue by using software based management of RTS");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32UsartBreaks = this.Config<bool>("STM32_USART_BREAKS")
                .Prompt("Add TIOxSBRK to support sending Breaks")
                .Help("Add TIOCxBRK routines to send a line break per the STM32 manual, the\nbreak will be a pulse based on the value M. This is not a BSD compatible\nbreak.");
        }

        if (Stm32UsartBreaks.Value)
        {
            Stm32SerialbrkBsdcompat = this.Config<bool>("STM32_SERIALBRK_BSDCOMPAT")
                .Prompt("Use GPIO To send Break")
                .Help("Enable using GPIO on the TX pin to send a BSD compatible break:\nTIOCSBRK will start the break and TIOCCBRK will end the break.\nThe current STM32 U[S]ARTS have no way to leave the break on\n(TX=LOW) because software starts the break and then the hardware\nautomatically clears the break. This makes it difficult to send\na long break.");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32UsartSinglewire = this.Config<bool>("STM32_USART_SINGLEWIRE")
                .Prompt("Single Wire Support")
                .Help("Enable single wire UART support.  The option enables support for the\nTIOCSSINGLEWIRE ioctl in the STM32 serial driver.");
        }

        if (Symbols.Pm.Value)
        {
            if (Symbols.Stm32Usart.Value)
            {
                Stm32PmSerialActivity = this.Config<int>("STM32_PM_SERIAL_ACTIVITY")
                    .Prompt("PM serial activity")
                    .Default(10)
                    .Help("PM activity reported to power management logic on every serial\ninterrupt.");
            }
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart1Serialdriver.Value)
        {
            Usart1UnconfigRxOnClose = this.Config<bool>("USART1_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART1 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart1Serialdriver.Value)
        {
            Usart1UnconfigTxOnClose = this.Config<bool>("USART1_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART1 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart1Serialdriver.Value && Usart1Rs485.Value)
        {
            Usart1UnconfigDirOnClose = this.Config<bool>("USART1_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART1 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart2Serialdriver.Value)
        {
            Usart2UnconfigRxOnClose = this.Config<bool>("USART2_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART2 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart2Serialdriver.Value)
        {
            Usart2UnconfigTxOnClose = this.Config<bool>("USART2_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART2 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart2Serialdriver.Value && Usart2Rs485.Value)
        {
            Usart2UnconfigDirOnClose = this.Config<bool>("USART2_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART2 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart3Serialdriver.Value)
        {
            Usart3UnconfigRxOnClose = this.Config<bool>("USART3_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART3 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart3Serialdriver.Value)
        {
            Usart3UnconfigTxOnClose = this.Config<bool>("USART3_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART3 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart3Serialdriver.Value && Usart3Rs485.Value)
        {
            Usart3UnconfigDirOnClose = this.Config<bool>("USART3_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART3 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart4Serialdriver.Value)
        {
            Uart4UnconfigRxOnClose = this.Config<bool>("UART4_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART4 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart4Serialdriver.Value)
        {
            Uart4UnconfigTxOnClose = this.Config<bool>("UART4_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART4 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart4Serialdriver.Value && Uart4Rs485.Value)
        {
            Uart4UnconfigDirOnClose = this.Config<bool>("UART4_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART4 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart5Serialdriver.Value)
        {
            Uart5UnconfigRxOnClose = this.Config<bool>("UART5_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART5 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart5Serialdriver.Value)
        {
            Uart5UnconfigTxOnClose = this.Config<bool>("UART5_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART5 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart5Serialdriver.Value && Uart5Rs485.Value)
        {
            Uart5UnconfigDirOnClose = this.Config<bool>("UART5_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART5 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart6Serialdriver.Value)
        {
            Usart6UnconfigRxOnClose = this.Config<bool>("USART6_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART6 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart6Serialdriver.Value)
        {
            Usart6UnconfigTxOnClose = this.Config<bool>("USART6_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART6 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Usart6Serialdriver.Value && Usart6Rs485.Value)
        {
            Usart6UnconfigDirOnClose = this.Config<bool>("USART6_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART6 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart7Serialdriver.Value)
        {
            Uart7UnconfigRxOnClose = this.Config<bool>("UART7_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART7 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart7Serialdriver.Value)
        {
            Uart7UnconfigTxOnClose = this.Config<bool>("UART7_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART7 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart7Serialdriver.Value && Uart7Rs485.Value)
        {
            Uart7UnconfigDirOnClose = this.Config<bool>("UART7_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART7 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart8Serialdriver.Value)
        {
            Uart8UnconfigRxOnClose = this.Config<bool>("UART8_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART8 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart8Serialdriver.Value)
        {
            Uart8UnconfigTxOnClose = this.Config<bool>("UART8_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART8 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Value && Symbols.Uart8Serialdriver.Value && Uart8Rs485.Value)
        {
            Uart8UnconfigDirOnClose = this.Config<bool>("UART8_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART8 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart9Serialdriver.Raw)
        {
            Uart9UnconfigRxOnClose = this.Config<bool>("UART9_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART9 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart9Serialdriver.Raw)
        {
            Uart9UnconfigTxOnClose = this.Config<bool>("UART9_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART9 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart9Serialdriver.Raw & (RuleValue)(Uart9Rs485.Value))
        {
            Uart9UnconfigDirOnClose = this.Config<bool>("UART9_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART9 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart10Serialdriver.Raw)
        {
            Usart10UnconfigRxOnClose = this.Config<bool>("USART10_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART10 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart10Serialdriver.Raw)
        {
            Usart10UnconfigTxOnClose = this.Config<bool>("USART10_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART10 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart10Serialdriver.Raw & (RuleValue)(Usart10Rs485.Value))
        {
            Usart10UnconfigDirOnClose = this.Config<bool>("USART10_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART10 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart11Serialdriver.Raw)
        {
            Usart11UnconfigRxOnClose = this.Config<bool>("USART11_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure USART11 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart11Serialdriver.Raw)
        {
            Usart11UnconfigTxOnClose = this.Config<bool>("USART11_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure USART11 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Usart11Serialdriver.Raw & (RuleValue)(Usart11Rs485.Value))
        {
            Usart11UnconfigDirOnClose = this.Config<bool>("USART11_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure USART11 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart12Serialdriver.Raw)
        {
            Uart12UnconfigRxOnClose = this.Config<bool>("UART12_UNCONFIG_RX_ON_CLOSE")
                .Prompt("Unconfigure UART12 RX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart12Serialdriver.Raw)
        {
            Uart12UnconfigTxOnClose = this.Config<bool>("UART12_UNCONFIG_TX_ON_CLOSE")
                .Prompt("Unconfigure UART12 TX pin on close");
        }

        if (Symbols.Stm32HaveUsartUnconfigOnClose.Raw & Symbols.Uart12Serialdriver.Raw & (RuleValue)(Uart12Rs485.Value))
        {
            Uart12UnconfigDirOnClose = this.Config<bool>("UART12_UNCONFIG_DIR_ON_CLOSE")
                .Prompt("Unconfigure UART12 DIR pin on close");
        }

        if (Symbols.Stm32HaveUsartRxfifoThreshold.Value && Symbols.Stm32Usart.Value && SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.Serialdriver))
        {
            Usart1RxfifoThres = this.Config<int>("USART1_RXFIFO_THRES")
                .Prompt("USART1 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32HaveUsartRxfifoThreshold.Value && Symbols.Stm32Usart.Value && SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.Serialdriver))
        {
            Usart2RxfifoThres = this.Config<int>("USART2_RXFIFO_THRES")
                .Prompt("USART2 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Usart3.Value)
        {
            Usart3RxfifoThres = this.Config<int>("USART3_RXFIFO_THRES")
                .Prompt("USART3 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Uart4.Value)
        {
            Uart4RxfifoThres = this.Config<int>("UART4_RXFIFO_THRES")
                .Prompt("UART4 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Uart5.Value)
        {
            Uart5RxfifoThres = this.Config<int>("UART5_RXFIFO_THRES")
                .Prompt("UART5 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Usart6.Value)
        {
            Usart6RxfifoThres = this.Config<int>("USART6_RXFIFO_THRES")
                .Prompt("USART6 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Uart7.Value)
        {
            Uart7RxfifoThres = this.Config<int>("UART7_RXFIFO_THRES")
                .Prompt("UART7 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Uart8.Value)
        {
            Uart8RxfifoThres = this.Config<int>("UART8_RXFIFO_THRES")
                .Prompt("UART8 Rx FIFO Threshold")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"))
                .Help("Select the Rx FIFO threshold:\n\n  0 -> 1/8 full\n  1 -> 1/4 full\n  2 -> 1/2 full\n  3 -> 3/4 full\n  4 -> 7/8 full\n  5 -> Full\n\nHigher values mean lower interrupt rates and better CPU performance.\nLower values may be needed at high BAUD rates to prevent Rx data\noverrun errors.");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32UsartInvert = this.Config<bool>("STM32_USART_INVERT")
                .Prompt("Signal Invert Support")
                .Help("Enable signal inversion UART support. The option enables support for the\nTIOCSINVERT ioctl in the STM32F7 serial driver.");
        }

        if (Symbols.Stm32Usart.Value)
        {
            Stm32UsartSwap = this.Config<bool>("STM32_USART_SWAP")
                .Prompt("Swap RX/TX pins support")
                .Help("Enable RX/TX pin swapping support. The option enables support for the\nTIOCSSWAP ioctl in the STM32F7 serial driver.");
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32LpuartMenu>();

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32.Stm32HciuartMenu>();
    }
}
