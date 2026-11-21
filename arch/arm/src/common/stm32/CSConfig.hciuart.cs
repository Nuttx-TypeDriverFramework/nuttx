using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32HciuartMenu : Menu
{
    public Config<bool> Stm32Hciuart { get; private set; } = null!;
    public Config<bool> Stm32HciuartRxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart1Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart1Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart1Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart1Rxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart2Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart2Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart2Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart2Rxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart3Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart3Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart3Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart3Rxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart6Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart6Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart6Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart6Rxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart7Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart7Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart7Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart7Rxdma { get; private set; } = null!;
    public Config<int> Stm32Hciuart8Rxbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart8Txbufsize { get; private set; } = null!;
    public Config<int> Stm32Hciuart8Baud { get; private set; } = null!;
    public Config<bool> Stm32Hciuart8Rxdma { get; private set; } = null!;
    public Stm32HciuartHciUartDriverConfigurationMenu HciUartDriverConfiguration { get; private set; } = null!;

    internal Stm32HciuartMenu()
    {
        Stm32Hciuart = this.Config<bool>("STM32_HCIUART");

        Stm32HciuartRxdma = this.Config<bool>("STM32_HCIUART_RXDMA");

        if (Symbols.Stm32Usart1Hciuart.Value)
        {
            Stm32Hciuart1Rxbufsize = this.Config<int>("STM32_HCIUART1_RXBUFSIZE")
                .Prompt("HCI UART1 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart1Txbufsize = this.Config<int>("STM32_HCIUART1_TXBUFSIZE")
                .Prompt("HCI UART1 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart1Baud = this.Config<int>("STM32_HCIUART1_BAUD")
                .Prompt("HCI UART1 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if ((Symbols.Stm32Stm32f10xx.Value || Symbols.Stm32Stm32l15xx.Value) && Symbols.Stm32Dma1.Value || !Symbols.Stm32Stm32f10xx.Value && Symbols.Stm32Dma2.Value)
            {
                Stm32Hciuart1Rxdma = this.Config<bool>("STM32_HCIUART1_RXDMA")
                    .Prompt("HCI UART1 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart1Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Usart2Hciuart.Value)
        {
            Stm32Hciuart2Rxbufsize = this.Config<int>("STM32_HCIUART2_RXBUFSIZE")
                .Prompt("HCI UART2 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart2Txbufsize = this.Config<int>("STM32_HCIUART2_TXBUFSIZE")
                .Prompt("HCI UART2 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart2Baud = this.Config<int>("STM32_HCIUART2_BAUD")
                .Prompt("HCI UART2 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.Stm32Dma1.Value)
            {
                Stm32Hciuart2Rxdma = this.Config<bool>("STM32_HCIUART2_RXDMA")
                    .Prompt("HCI UART2 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart2Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Usart3Hciuart.Value)
        {
            Stm32Hciuart3Rxbufsize = this.Config<int>("STM32_HCIUART3_RXBUFSIZE")
                .Prompt("HCI UART3 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart3Txbufsize = this.Config<int>("STM32_HCIUART3_TXBUFSIZE")
                .Prompt("HCI UART3 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart3Baud = this.Config<int>("STM32_HCIUART3_BAUD")
                .Prompt("HCI UART3 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.Stm32Dma1.Value)
            {
                Stm32Hciuart3Rxdma = this.Config<bool>("STM32_HCIUART3_RXDMA")
                    .Prompt("HCI UART3 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart3Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Usart6Hciuart.Value)
        {
            Stm32Hciuart6Rxbufsize = this.Config<int>("STM32_HCIUART6_RXBUFSIZE")
                .Prompt("HCI UART6 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart6Txbufsize = this.Config<int>("STM32_HCIUART6_TXBUFSIZE")
                .Prompt("HCI UART6 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart6Baud = this.Config<int>("STM32_HCIUART6_BAUD")
                .Prompt("HCI UART6 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.Stm32Dma1.Value)
            {
                Stm32Hciuart6Rxdma = this.Config<bool>("STM32_HCIUART6_RXDMA")
                    .Prompt("HCI UART6 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart6Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Uart7Hciuart.Value)
        {
            Stm32Hciuart7Rxbufsize = this.Config<int>("STM32_HCIUART7_RXBUFSIZE")
                .Prompt("HCI UART7 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart7Txbufsize = this.Config<int>("STM32_HCIUART7_TXBUFSIZE")
                .Prompt("HCI UART7 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart7Baud = this.Config<int>("STM32_HCIUART7_BAUD")
                .Prompt("HCI UART7 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.Stm32Dma2.Value)
            {
                Stm32Hciuart7Rxdma = this.Config<bool>("STM32_HCIUART7_RXDMA")
                    .Prompt("HCI UART7 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart7Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Uart8Hciuart.Value)
        {
            Stm32Hciuart8Rxbufsize = this.Config<int>("STM32_HCIUART8_RXBUFSIZE")
                .Prompt("HCI UART8 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            Stm32Hciuart8Txbufsize = this.Config<int>("STM32_HCIUART8_TXBUFSIZE")
                .Prompt("HCI UART8 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            Stm32Hciuart8Baud = this.Config<int>("STM32_HCIUART8_BAUD")
                .Prompt("HCI UART8 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.Stm32Dma2.Value)
            {
                Stm32Hciuart8Rxdma = this.Config<bool>("STM32_HCIUART8_RXDMA")
                    .Prompt("HCI UART8 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Stm32Hciuart8Rxdma.Value)
                {
                    Symbols.Stm32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.Stm32Serialdriver.Value)
        {
            HciUartDriverConfiguration = this.Add(new Stm32HciuartHciUartDriverConfigurationMenu());
        }
    }
}

internal sealed class Stm32HciuartHciUartDriverConfigurationMenu : Menu
{
    public Config<int> Stm32HciuartRxdmaBufsize { get; private set; } = null!;
    public Config<Hex> Stm32HciuartRxdmaprio { get; private set; } = null!;
    public Config<bool> Stm32HciuartSwRxflow { get; private set; } = null!;
    public Config<int> Stm32HciuartUpperWatermark { get; private set; } = null!;
    public Config<int> Stm32HciuartLowerWatermark { get; private set; } = null!;

    internal Stm32HciuartHciUartDriverConfigurationMenu() : base("HCI UART Driver Configuration")
    {
        if (Symbols.Stm32HciuartRxdma.Value)
        {
            Stm32HciuartRxdmaBufsize = this.Config<int>("STM32_HCIUART_RXDMA_BUFSIZE")
                .Prompt("Rx DMA buffer size")
                .Default(32)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half or this number of bytes.\n\nValue given here will be rounded up to next multiple of 4 bytes.");
        }

        if (Symbols.Stm32HciuartRxdma.Value)
        {
            Stm32HciuartRxdmaprio = this.Config<Hex>("STM32_HCIUART_RXDMAPRIO")
                .Prompt("HCI UART DMA priority")
                .Default(static () => RuleValue.From("0x00001000"), when: static () => Symbols.Stm32Stm32f10xx.Value)
                .Default(static () => RuleValue.From("0x00010000"), when: static () => !Symbols.Stm32Stm32f10xx.Value)
                .Help("Select HCI UART DMA priority.\n\nFor STM32 F1 family, options are: 0x00000000 low, 0x00001000 medium,\n0x00002000 high, 0x00003000 very high.  Default: medium.\n\nFor other STM32's, options are: 0x00000000 low, 0x00010000 medium,\n0x00020000 high, 0x00030000 very high.  Default: medium.");
        }

        Stm32HciuartSwRxflow = this.Config<bool>("STM32_HCIUART_SW_RXFLOW")
            .Prompt("Use Software UART RTS flow control")
            .Default(false)
            .Help("Enable UART RTS flow control using Software.  Current STM32 have\nbroken HW based RTS behavior (they assert nRTS after every byte\nreceived)  Enable this setting workaround this issue by using\nsoftware based management of RTS\n\nIf HCI UART DMA is enabled, this is probably the better selection\nas well. In that case, the Rx DMA buffer will avoid Rx overrun due\nto short, bursty activity.  Software RTS management will probably\nresult in overall better throughput and should still avoid Rx data\noverrun conditions.");

        if (Stm32HciuartSwRxflow.Value)
        {
            Stm32HciuartUpperWatermark = this.Config<int>("STM32_HCIUART_UPPER_WATERMARK")
                .Prompt("RTS flow control upper watermark (%)")
                .Default(75)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("100"))
                .Help("If software RTS flow control is enable, then RTS will be asserted\nwhen this amount of Rx data has been buffered.  The amount is\nexpressed as a percentage of the Rx buffer size.");
        }

        if (Stm32HciuartSwRxflow.Value)
        {
            Stm32HciuartLowerWatermark = this.Config<int>("STM32_HCIUART_LOWER_WATERMARK")
                .Prompt("RTS flow control lower watermark (%)")
                .Default(25)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("99"))
                .Help("If software RTS flow control is enable, then RTS will be de-asserted\nwhen there is less than this amount ofdata in the Rx buffere.  The\namount is expressed as a percentage of the Rx buffer size.");
        }
    }
}
