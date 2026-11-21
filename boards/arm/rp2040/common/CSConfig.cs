using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp2040.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Rp2040FlashBoot { get; private set; } = null!;
    public Config<string> Rp2040FlashChip { get; private set; } = null!;
    public Config<bool> Rp2040Uf2Binary { get; private set; } = null!;
    public Config<int> Rp2040Uart0TxGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart0RxGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart0CtsGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart0RtsGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart1TxGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart1RxGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart1CtsGpio { get; private set; } = null!;
    public Config<int> Rp2040Uart1RtsGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi0RxGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi0CsGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi0SckGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi0TxGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi1RxGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi1CsGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi1SckGpio { get; private set; } = null!;
    public Config<int> Rp2040Spi1TxGpio { get; private set; } = null!;
    public Config<int> Rp2040I2c0SdaGpio { get; private set; } = null!;
    public Config<int> Rp2040I2c0SclGpio { get; private set; } = null!;
    public Config<int> Rp2040I2c1SdaGpio { get; private set; } = null!;
    public Config<int> Rp2040I2c1SclGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm0aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm0bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm1aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm1bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm2aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm2bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm3aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm3bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm4aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm4bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm5aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm5bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm6aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm6bGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm7aGpio { get; private set; } = null!;
    public Config<int> Rp2040Pwm7bGpio { get; private set; } = null!;
    public Config<int> Rp2040I2sData { get; private set; } = null!;
    public Config<int> Rp2040I2sClock { get; private set; } = null!;
    public Config<int> Rp2040Ws2812GpioPin { get; private set; } = null!;
    public Config<int> Rp2040Ws2812PwrGpio { get; private set; } = null!;
    public Config<int> Rp2040FlashLength { get; private set; } = null!;
    public Config<int> Rp2040LcdSpiCh { get; private set; } = null!;
    public Config<int> LcdSt7789RstGpio { get; private set; } = null!;
    public Config<int> Rp2040Enc28j60SpiCh { get; private set; } = null!;
    public Config<int> Rp2040Enc28j60IntrGpio { get; private set; } = null!;
    public Config<int> Rp2040Enc28j60ResetGpio { get; private set; } = null!;
    public Config<int> Rp2040W5500SpiCh { get; private set; } = null!;
    public Config<int> Rp2040W5500SpiFreq { get; private set; } = null!;
    public Config<int> Rp2040W5500RstGpio { get; private set; } = null!;
    public Config<int> Rp2040W5500IntGpio { get; private set; } = null!;

    internal CommonMenu()
    {
        Rp2040FlashBoot = this.Config<bool>("RP2040_FLASH_BOOT")
            .Prompt("flash boot")
            .Default(true)
            .Help("If y, the built binary can be used for flash boot.\nIf not, the binary is for SRAM boot.");

        Rp2040FlashChip = this.Config<string>("RP2040_FLASH_CHIP")
            .Prompt("Second stage boot loader")
            .Default("w25q080")
            .Help("This is the name of the Pico-SDK second stage boot loader\nto use for this board.  This board using a Q16 flash chip\nwhich is compatible with the w25q080 boot loader.\nBasically this option should not be changed.");

        Rp2040Uf2Binary = this.Config<bool>("RP2040_UF2_BINARY")
            .Prompt("uf2 binary format")
            .Default(true)
            .Help("Create nuttx.uf2 binary format used on RP2040 based arch.");

        if (Symbols.Rp2040Uart0.Value)
        {
            Rp2040Uart0TxGpio = this.Config<int>("RP2040_UART0_TX_GPIO")
                .Prompt("GPIO pin for UART0 TX (0, 12, 16, or 28)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("28"))
                .Help("RP2040 UART0 TX pin number used for data transmitted\nfrom the RP2040.  Refer to board documentation to see\nwhich pins are available.");

            Rp2040Uart0RxGpio = this.Config<int>("RP2040_UART0_RX_GPIO")
                .Prompt("GPIO pin for UART0 RX (1, 13, 17, or 29)")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("29"))
                .Help("RP2040 UART0 RX pin number used for data received by the\nRP2040.  Refer to board documentation to see which pins\nare available.");

            if (Symbols.SerialIflowcontrol.Value)
            {
                Rp2040Uart0CtsGpio = this.Config<int>("RP2040_UART0_CTS_GPIO")
                    .Prompt("GPIO pin for UART0 CTS (2, 14, or 18)")
                    .Default(2)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("18"))
                    .Help("RP2040 UART0 CTS pin number an output pin that reflects the\nUARTs ability to receive data.  This pin will be asserted when\nthe UART is able to receive another character.  Refer to board\ndocumentation to see which pins are available.");
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Rp2040Uart0RtsGpio = this.Config<int>("RP2040_UART0_RTS_GPIO")
                    .Prompt("GPIO pin for UART0 RTS (3, 15, or 19)")
                    .Default(3)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("19"))
                    .Help("RP2040 UART0 RTS pin number an input pin used to control\ntransmission by the UART.  If output flow control is\nenabled this pin must be asserted before data will be\ntransmitted.  Refer to board documentation to see which\npins are available.");
            }
        }

        if (Symbols.Rp2040Uart1.Value)
        {
            Rp2040Uart1TxGpio = this.Config<int>("RP2040_UART1_TX_GPIO")
                .Prompt("GPIO pin for UART1 TX (4, 8, 20, or 24)")
                .Default(20)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("24"))
                .Help("RP2040 UART1 TX pin number.  Refer to board documentation\nto see which pins are available.");

            Rp2040Uart1RxGpio = this.Config<int>("RP2040_UART1_RX_GPIO")
                .Prompt("GPIO pin for UART1 RX (5, 9, 21, or 25)")
                .Default(21)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("25"))
                .Help("RP2040 UART1 RX pin number.  Refer to board documentation\nto see which pins are available.");

            if (Symbols.SerialIflowcontrol.Value)
            {
                Rp2040Uart1CtsGpio = this.Config<int>("RP2040_UART1_CTS_GPIO")
                    .Prompt("GPIO pin for UART1 CTS (6, 10, 22, or 26)")
                    .Default(22)
                    .Range(static () => RuleValue.From("6"), static () => RuleValue.From("26"))
                    .Help("RP2040 UART1 CTS pin number an output pin that reflects the\nUARTs ability to receive data.  This pin will be asserted when\nthe UART is able to receive another character.  Refer to board\ndocumentation to see which pins are available.");
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Rp2040Uart1RtsGpio = this.Config<int>("RP2040_UART1_RTS_GPIO")
                    .Prompt("GPIO pin for UART1 RTS (7, 11, 23, or 27)")
                    .Default(23)
                    .Range(static () => RuleValue.From("7"), static () => RuleValue.From("27"))
                    .Help("RP2040 UART01 RTS pin number an input pin used to control\ntransmission by the UART.  If output flow control is\nenabled this pin must be asserted before data will be\ntransmitted.  Refer to board documentation to see which\npins are available.");
            }
        }

        if (Symbols.Rp2040Spi0.Value)
        {
            Rp2040Spi0RxGpio = this.Config<int>("RP2040_SPI0_RX_GPIO")
                .Prompt("GPIO pin for SPI0 RX (0, 4, 16, or 20)")
                .Default(16)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("20"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MISO when we are configured in\nSPI master mode.");

            Rp2040Spi0CsGpio = this.Config<int>("RP2040_SPI0_CS_GPIO")
                .Prompt("GPIO pin for SPI0 CSn (1, 5, 17, or 21)")
                .Default(17)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("21"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040Spi0SckGpio = this.Config<int>("RP2040_SPI0_SCK_GPIO")
                .Prompt("GPIO pin for SPI0 SCK (2, 6, 18, or 22)")
                .Default(18)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("22"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040Spi0TxGpio = this.Config<int>("RP2040_SPI0_TX_GPIO")
                .Prompt("GPIO pin for SPI0 TX (3, 7, 19, or 23)")
                .Default(19)
                .Range(static () => RuleValue.From("3"), static () => RuleValue.From("23"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MOSI when we are configured in\nSPI master mode.");
        }

        if (Symbols.Rp2040Spi1.Value)
        {
            Rp2040Spi1RxGpio = this.Config<int>("RP2040_SPI1_RX_GPIO")
                .Prompt("GPIO pin for SPI1 RX (8, 12, 24, or 28)")
                .Default(8)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("28"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MISO when we are configured in\nSPI master mode, or MOSI when slave mode is configured.");

            Rp2040Spi1CsGpio = this.Config<int>("RP2040_SPI1_CS_GPIO")
                .Prompt("GPIO pin for SPI1 CSn (9, 13, 25, or 29)")
                .Default(9)
                .Range(static () => RuleValue.From("9"), static () => RuleValue.From("29"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040Spi1SckGpio = this.Config<int>("RP2040_SPI1_SCK_GPIO")
                .Prompt("GPIO pin for SPI1 SCK (10, 14, or 26)")
                .Default(10)
                .Range(static () => RuleValue.From("10"), static () => RuleValue.From("26"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040Spi1TxGpio = this.Config<int>("RP2040_SPI1_TX_GPIO")
                .Prompt("GPIO pin for SPI1 TX (11, 15, or 27)")
                .Default(11)
                .Range(static () => RuleValue.From("11"), static () => RuleValue.From("27"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MOSI when we are configured in\nSPI master mode, or MISO when slave mode is configured.");
        }

        if (Symbols.Rp2040I2c0.Value || Symbols.Rp2040I2c0Slave.Value)
        {
            Rp2040I2c0SdaGpio = this.Config<int>("RP2040_I2C0_SDA_GPIO")
                .Prompt("GPIO pin for I2C0 SDA (0, 4, 8, 12, 16, 20, 24, or 28)")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("28"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040I2c0SclGpio = this.Config<int>("RP2040_I2C0_SCL_GPIO")
                .Prompt("GPIO pin for I2C0 SCL (1, 5, 9, 13, 17, 21, 25, or 29)")
                .Default(5)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("29"))
                .Help("Refer to board documentation to see which pins are available.");
        }

        if (Symbols.Rp2040I2c1.Value || Symbols.Rp2040I2c1Slave.Value)
        {
            Rp2040I2c1SdaGpio = this.Config<int>("RP2040_I2C1_SDA_GPIO")
                .Prompt("GPIO pin for I2C1 SDA (2, 6, 10, 14, 18, 22, or 26)")
                .Default(6)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("26"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp2040I2c1SclGpio = this.Config<int>("RP2040_I2C1_SCL_GPIO")
                .Prompt("GPIO pin for I2C1 SCL (3, 7, 11, 15, 19, 23, or 27)")
                .Default(7)
                .Range(static () => RuleValue.From("3"), static () => RuleValue.From("27"))
                .Help("Refer to board documentation to see which pins are available.");
        }

        if (Symbols.Rp2040Pwm0.Value)
        {
            Rp2040Pwm0aGpio = this.Config<int>("RP2040_PWM0A_GPIO")
                .Prompt("GPIO pin for PWM0 channel 1 (0, 16 or -1:no assign)")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("16"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 0 or 16, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm0bGpio = this.Config<int>("RP2040_PWM0B_GPIO")
                    .Prompt("GPIO pin for PWM0 channel 2 (1, 17 or -1:no assign)")
                    .Default(1)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 1 or 17, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm1.Value)
        {
            Rp2040Pwm1aGpio = this.Config<int>("RP2040_PWM1A_GPIO")
                .Prompt("GPIO pin for PWM1 channel 1 (2, 18 or -1:no assign)")
                .Default(2)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 2 or 18, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm1bGpio = this.Config<int>("RP2040_PWM1B_GPIO")
                    .Prompt("GPIO pin for PWM1 channel 2 (3, 19 or -1:no assign)")
                    .Default(3)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 3 or 19, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm2.Value)
        {
            Rp2040Pwm2aGpio = this.Config<int>("RP2040_PWM2A_GPIO")
                .Prompt("GPIO pin for PWM2 channel 1 (4, 20 or -1:no assign)")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 4 or 20, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm2bGpio = this.Config<int>("RP2040_PWM2B_GPIO")
                    .Prompt("GPIO pin for PWM2 channel 2 (5, 21 or -1:no assign)")
                    .Default(5)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 5 or 21, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm3.Value)
        {
            Rp2040Pwm3aGpio = this.Config<int>("RP2040_PWM3A_GPIO")
                .Prompt("GPIO pin for PWM3 channel 1 (6, 22 or -1:no assign)")
                .Default(6)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 6 or 22, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm3bGpio = this.Config<int>("RP2040_PWM3B_GPIO")
                    .Prompt("GPIO pin for PWM3 channel 2 (7, 23 or -1:no assign)")
                    .Default(7)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 7 or 23, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm4.Value)
        {
            Rp2040Pwm4aGpio = this.Config<int>("RP2040_PWM4A_GPIO")
                .Prompt("GPIO pin for PWM4 channel 1 (8, 24 or -1:no assign)")
                .Default(8)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 8 or 24, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm4bGpio = this.Config<int>("RP2040_PWM4B_GPIO")
                    .Prompt("GPIO pin for PWM4 channel 2 (9, 25 or -1:no assign)")
                    .Default(9)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 9 or 25, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm5.Value)
        {
            Rp2040Pwm5aGpio = this.Config<int>("RP2040_PWM5A_GPIO")
                .Prompt("GPIO pin for PWM5 channel 1 (10, 26 or -1:no assign)")
                .Default(10)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 10 or 26, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm5bGpio = this.Config<int>("RP2040_PWM5B_GPIO")
                    .Prompt("GPIO pin for PWM5 channel 2 (11, 27 or -1:no assign)")
                    .Default(11)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 11 or 27, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm6.Value)
        {
            Rp2040Pwm6aGpio = this.Config<int>("RP2040_PWM6A_GPIO")
                .Prompt("GPIO pin for PWM6 channel 1 (12, 28 or -1:no assign)")
                .Default(12)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 12 or 28, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm6bGpio = this.Config<int>("RP2040_PWM6B_GPIO")
                    .Prompt("GPIO pin for PWM6 channel 2 (13, 29 or -1:no assign)")
                    .Default(13)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 13 or 29, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp2040Pwm7.Value)
        {
            Rp2040Pwm7aGpio = this.Config<int>("RP2040_PWM7A_GPIO")
                .Prompt("GPIO pin for PWM7 channel 1 (14 or -1:no assign)")
                .Default(14)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 14, any other value disables the output.\nRefer to board documentation to see if pin 14 is available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp2040Pwm7bGpio = this.Config<int>("RP2040_PWM7B_GPIO")
                    .Prompt("GPIO pin for PWM7 channel 2 (15 or -1:no assign)")
                    .Default(15)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 15, any other value disables the output.\nRefer to board documentation to see if pin 15 is available.");
            }
        }

        if (Symbols.Rp2040I2s.Value)
        {
            Rp2040I2sData = this.Config<int>("RP2040_I2S_DATA")
                .Prompt("GPIO pin for I2S DATA (0-29)")
                .Default(9)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"));

            Rp2040I2sClock = this.Config<int>("RP2040_I2S_CLOCK")
                .Prompt("GPIO pin for I2S CLOCK (0-29)")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"));
        }

        if (Symbols.Rp2040BoardHasWs2812.Value)
        {
            Rp2040Ws2812GpioPin = this.Config<int>("RP2040_WS2812_GPIO_PIN")
                .Prompt("GPIO pin for ws2812 data line (0-29)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"))
                .Help("This is the GPIO pin used to send data to the\nconfigured ws2812 pixels.");

            Rp2040Ws2812PwrGpio = this.Config<int>("RP2040_WS2812_PWR_GPIO")
                .Prompt("GPIO pin for ws2812 power (0-29, or -1 if not used)")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("Some RP2040 boards have an on-board ws2812\nthat is powered by a GPIO pin.  Set this\nvalue to -1 if your board does not have\nsuch a pin.");
        }

        if (Symbols.Rp2040FlashFileSystem.Value)
        {
            Rp2040FlashLength = this.Config<int>("RP2040_FLASH_LENGTH")
                .Prompt("Size of flash memory in bytes.")
                .Default(2097152)
                .Help("This is the overall amount of flash memory on the board.");
        }

        if (Symbols.Lcd.Value)
        {
            Rp2040LcdSpiCh = this.Config<int>("RP2040_LCD_SPI_CH")
                .Prompt("RP2040 LCD SPI channel number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select SPI channel number to use LCD display.");

            LcdSt7789RstGpio = this.Config<int>("LCD_ST7789_RST_GPIO")
                .Prompt("ST7789 LCD Reset gpio number")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"))
                .Help("Select Sitronix ST7789 TFT Controller Reset gpio.");
        }

        if (Symbols.Enc28j60.Value)
        {
            Rp2040Enc28j60SpiCh = this.Config<int>("RP2040_ENC28J60_SPI_CH")
                .Prompt("ENC28J60 SPI channel number")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select SPI channel number to use ENC28J60 ethernet.");

            Rp2040Enc28j60IntrGpio = this.Config<int>("RP2040_ENC28J60_INTR_GPIO")
                .Prompt("ENC28J60 interrupt GPIO pin assign")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"));

            Rp2040Enc28j60ResetGpio = this.Config<int>("RP2040_ENC28J60_RESET_GPIO")
                .Prompt("ENC28J60 reset GPIO pin assign (optional)")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"));
        }

        if (Symbols.NetW5500.Value)
        {
            Rp2040W5500SpiCh = this.Config<int>("RP2040_W5500_SPI_CH")
                .Prompt("W5500 SPI channel number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("SPI device for W5500 chip.");

            Rp2040W5500SpiFreq = this.Config<int>("RP2040_W5500_SPI_FREQ")
                .Prompt("W5500 SPI frequency (kHz)")
                .Default(40000)
                .Range(static () => RuleValue.From("100"), static () => RuleValue.From("40000"))
                .Help("SPI frequency for W5500 chip.");

            Rp2040W5500RstGpio = this.Config<int>("RP2040_W5500_RST_GPIO")
                .Prompt("W5500 reset GPIO pin")
                .Default(20)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"))
                .Help("RP2040 pin number that connects to W5500 Reset");

            Rp2040W5500IntGpio = this.Config<int>("RP2040_W5500_INT_GPIO")
                .Prompt("W5500 interrupt GPIO pin")
                .Default(21)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"))
                .Help("RP2040 pin number that connects to W5500 Interrupt");
        }
    }
}
