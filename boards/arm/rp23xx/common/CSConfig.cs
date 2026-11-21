using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Rp23xx.Common;

internal sealed class CommonMenu : Menu
{
    public Config<bool> Rp23xxUf2Binary { get; private set; } = null!;
    public Config<int> Rp23xxPsramCs1Gpio { get; private set; } = null!;
    public Config<int> Rp23xxUart0TxGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart0RxGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart0CtsGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart0RtsGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart1TxGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart1RxGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart1CtsGpio { get; private set; } = null!;
    public Config<int> Rp23xxUart1RtsGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi0RxGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi0CsGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi0SckGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi0TxGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi1RxGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi1CsGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi1SckGpio { get; private set; } = null!;
    public Config<int> Rp23xxSpi1TxGpio { get; private set; } = null!;
    public Config<int> Rp23xxI2c0SdaGpio { get; private set; } = null!;
    public Config<int> Rp23xxI2c0SclGpio { get; private set; } = null!;
    public Config<int> Rp23xxI2c1SdaGpio { get; private set; } = null!;
    public Config<int> Rp23xxI2c1SclGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm0aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm0bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm1aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm1bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm2aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm2bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm3aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm3bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm4aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm4bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm5aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm5bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm6aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm6bGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm7aGpio { get; private set; } = null!;
    public Config<int> Rp23xxPwm7bGpio { get; private set; } = null!;
    public Config<int> Rp23xxI2sData { get; private set; } = null!;
    public Config<int> Rp23xxI2sClock { get; private set; } = null!;
    public Config<int> Rp23xxWs2812GpioPin { get; private set; } = null!;
    public Config<int> Rp23xxWs2812PwrGpio { get; private set; } = null!;

    internal CommonMenu()
    {
        Rp23xxUf2Binary = this.Config<bool>("RP23XX_UF2_BINARY")
            .Prompt("uf2 binary format")
            .Default(true)
            .Help("Create nuttx.uf2 binary format used on RP23XX based arch.");

        if (Symbols.Rp23xxPsram.Raw)
        {
            Rp23xxPsramCs1Gpio = this.Config<int>("RP23XX_PSRAM_CS1_GPIO")
                .Prompt("GPIO pin for the PSRAM (0, 8, 19, or 47)")
                .Default(47)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("47"))
                .Help("The PSRAM shares the same QPI signals with the flash, but\nwith a separate CS pin. Refer to board datasheet for more\ninformation");
        }

        if (Symbols.Rp23xxUart0.Value)
        {
            Rp23xxUart0TxGpio = this.Config<int>("RP23XX_UART0_TX_GPIO")
                .Prompt("GPIO pin for UART0 TX (0, 12, 16, or 28)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("28"))
                .Help("RP23XX UART0 TX pin number used for data transmitted\nfrom the RP23XX.  Refer to board documentation to see\nwhich pins are available.");

            Rp23xxUart0RxGpio = this.Config<int>("RP23XX_UART0_RX_GPIO")
                .Prompt("GPIO pin for UART0 RX (1, 13, 17, or 29)")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("29"))
                .Help("RP23XX UART0 RX pin number used for data received by the\nRP23XX.  Refer to board documentation to see which pins\nare available.");

            if (Symbols.SerialIflowcontrol.Value)
            {
                Rp23xxUart0CtsGpio = this.Config<int>("RP23XX_UART0_CTS_GPIO")
                    .Prompt("GPIO pin for UART0 CTS (2, 14, or 18)")
                    .Default(2)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("18"))
                    .Help("RP23XX UART0 CTS pin number an output pin that reflects the\nUARTs ability to receive data.  This pin will be asserted when\nthe UART is able to receive another character.  Refer to board\ndocumentation to see which pins are available.");
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Rp23xxUart0RtsGpio = this.Config<int>("RP23XX_UART0_RTS_GPIO")
                    .Prompt("GPIO pin for UART0 RTS (3, 15, or 19)")
                    .Default(3)
                    .Range(static () => RuleValue.From("2"), static () => RuleValue.From("19"))
                    .Help("RP23XX UART0 RTS pin number an input pin used to control\ntransmission by the UART.  If output flow control is\nenabled this pin must be asserted before data will be\ntransmitted.  Refer to board documentation to see which\npins are available.");
            }
        }

        if (Symbols.Rp23xxUart1.Value)
        {
            Rp23xxUart1TxGpio = this.Config<int>("RP23XX_UART1_TX_GPIO")
                .Prompt("GPIO pin for UART1 TX (4, 8, 20, or 24)")
                .Default(20)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("24"))
                .Help("RP23XX UART1 TX pin number.  Refer to board documentation\nto see which pins are available.");

            Rp23xxUart1RxGpio = this.Config<int>("RP23XX_UART1_RX_GPIO")
                .Prompt("GPIO pin for UART1 RX (5, 9, 21, or 25)")
                .Default(21)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("25"))
                .Help("RP23XX UART1 RX pin number.  Refer to board documentation\nto see which pins are available.");

            if (Symbols.SerialIflowcontrol.Value)
            {
                Rp23xxUart1CtsGpio = this.Config<int>("RP23XX_UART1_CTS_GPIO")
                    .Prompt("GPIO pin for UART1 CTS (6, 10, 22, or 26)")
                    .Default(22)
                    .Range(static () => RuleValue.From("6"), static () => RuleValue.From("26"))
                    .Help("RP23XX UART1 CTS pin number an output pin that reflects the\nUARTs ability to receive data.  This pin will be asserted when\nthe UART is able to receive another character.  Refer to board\ndocumentation to see which pins are available.");
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Rp23xxUart1RtsGpio = this.Config<int>("RP23XX_UART1_RTS_GPIO")
                    .Prompt("GPIO pin for UART1 RTS (7, 11, 23, or 27)")
                    .Default(23)
                    .Range(static () => RuleValue.From("7"), static () => RuleValue.From("27"))
                    .Help("RP23XX UART01 RTS pin number an input pin used to control\ntransmission by the UART.  If output flow control is\nenabled this pin must be asserted before data will be\ntransmitted.  Refer to board documentation to see which\npins are available.");
            }
        }

        if (Symbols.Rp23xxSpi0.Value)
        {
            Rp23xxSpi0RxGpio = this.Config<int>("RP23XX_SPI0_RX_GPIO")
                .Prompt("GPIO pin for SPI0 RX (0, 4, 16, or 20)")
                .Default(16)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("20"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MISO when we are configured in\nSPI master mode.");

            Rp23xxSpi0CsGpio = this.Config<int>("RP23XX_SPI0_CS_GPIO")
                .Prompt("GPIO pin for SPI0 CSn (1, 5, 17, or 21)")
                .Default(17)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("21"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxSpi0SckGpio = this.Config<int>("RP23XX_SPI0_SCK_GPIO")
                .Prompt("GPIO pin for SPI0 SCK (2, 6, 18, or 22)")
                .Default(18)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("22"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxSpi0TxGpio = this.Config<int>("RP23XX_SPI0_TX_GPIO")
                .Prompt("GPIO pin for SPI0 TX (3, 7, 19, or 23)")
                .Default(19)
                .Range(static () => RuleValue.From("3"), static () => RuleValue.From("23"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MOSI when we are configured in\nSPI master mode.");
        }

        if (Symbols.Rp23xxSpi1.Value)
        {
            Rp23xxSpi1RxGpio = this.Config<int>("RP23XX_SPI1_RX_GPIO")
                .Prompt("GPIO pin for SPI1 RX (8, 12, 24, or 28)")
                .Default(8)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("28"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MISO when we are configured in\nSPI master mode, or MOSI when slave mode is configured.");

            Rp23xxSpi1CsGpio = this.Config<int>("RP23XX_SPI1_CS_GPIO")
                .Prompt("GPIO pin for SPI1 CSn (9, 13, 25, or 29)")
                .Default(9)
                .Range(static () => RuleValue.From("9"), static () => RuleValue.From("29"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxSpi1SckGpio = this.Config<int>("RP23XX_SPI1_SCK_GPIO")
                .Prompt("GPIO pin for SPI1 SCK (10, 14, or 26)")
                .Default(10)
                .Range(static () => RuleValue.From("10"), static () => RuleValue.From("26"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxSpi1TxGpio = this.Config<int>("RP23XX_SPI1_TX_GPIO")
                .Prompt("GPIO pin for SPI1 TX (11, 15, or 27)")
                .Default(11)
                .Range(static () => RuleValue.From("11"), static () => RuleValue.From("27"))
                .Help("Refer to board documentation to see which pins are available.\nThis line is also known as MOSI when we are configured in\nSPI master mode, or MISO when slave mode is configured.");
        }

        if (Symbols.Rp23xxI2c0.Value || Symbols.Rp23xxI2c0Slave.Value)
        {
            Rp23xxI2c0SdaGpio = this.Config<int>("RP23XX_I2C0_SDA_GPIO")
                .Prompt("GPIO pin for I2C0 SDA (0, 4, 8, 12, 16, 20, 24, or 28)")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("28"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxI2c0SclGpio = this.Config<int>("RP23XX_I2C0_SCL_GPIO")
                .Prompt("GPIO pin for I2C0 SCL (1, 5, 9, 13, 17, 21, 25, or 29)")
                .Default(5)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("29"))
                .Help("Refer to board documentation to see which pins are available.");
        }

        if (Symbols.Rp23xxI2c1.Value || Symbols.Rp23xxI2c1Slave.Value)
        {
            Rp23xxI2c1SdaGpio = this.Config<int>("RP23XX_I2C1_SDA_GPIO")
                .Prompt("GPIO pin for I2C1 SDA (2, 6, 10, 14, 18, 22, or 26)")
                .Default(6)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("26"))
                .Help("Refer to board documentation to see which pins are available.");

            Rp23xxI2c1SclGpio = this.Config<int>("RP23XX_I2C1_SCL_GPIO")
                .Prompt("GPIO pin for I2C1 SCL (3, 7, 11, 15, 19, 23, or 27)")
                .Default(7)
                .Range(static () => RuleValue.From("3"), static () => RuleValue.From("27"))
                .Help("Refer to board documentation to see which pins are available.");
        }

        if (Symbols.Rp23xxPwm0.Value)
        {
            Rp23xxPwm0aGpio = this.Config<int>("RP23XX_PWM0A_GPIO")
                .Prompt("GPIO pin for PWM0 channel 1 (0, 16 or -1:no assign)")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("16"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 0 or 16, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm0bGpio = this.Config<int>("RP23XX_PWM0B_GPIO")
                    .Prompt("GPIO pin for PWM0 channel 2 (1, 17 or -1:no assign)")
                    .Default(1)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 1 or 17, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm1.Value)
        {
            Rp23xxPwm1aGpio = this.Config<int>("RP23XX_PWM1A_GPIO")
                .Prompt("GPIO pin for PWM1 channel 1 (2, 18 or -1:no assign)")
                .Default(2)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 2 or 18, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm1bGpio = this.Config<int>("RP23XX_PWM1B_GPIO")
                    .Prompt("GPIO pin for PWM1 channel 2 (3, 19 or -1:no assign)")
                    .Default(3)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 3 or 19, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm2.Value)
        {
            Rp23xxPwm2aGpio = this.Config<int>("RP23XX_PWM2A_GPIO")
                .Prompt("GPIO pin for PWM2 channel 1 (4, 20 or -1:no assign)")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 4 or 20, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm2bGpio = this.Config<int>("RP23XX_PWM2B_GPIO")
                    .Prompt("GPIO pin for PWM2 channel 2 (5, 21 or -1:no assign)")
                    .Default(5)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 5 or 21, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm3.Value)
        {
            Rp23xxPwm3aGpio = this.Config<int>("RP23XX_PWM3A_GPIO")
                .Prompt("GPIO pin for PWM3 channel 1 (6, 22 or -1:no assign)")
                .Default(6)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 6 or 22, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm3bGpio = this.Config<int>("RP23XX_PWM3B_GPIO")
                    .Prompt("GPIO pin for PWM3 channel 2 (7, 23 or -1:no assign)")
                    .Default(7)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 7 or 23, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm4.Value)
        {
            Rp23xxPwm4aGpio = this.Config<int>("RP23XX_PWM4A_GPIO")
                .Prompt("GPIO pin for PWM4 channel 1 (8, 24 or -1:no assign)")
                .Default(8)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 8 or 24, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm4bGpio = this.Config<int>("RP23XX_PWM4B_GPIO")
                    .Prompt("GPIO pin for PWM4 channel 2 (9, 25 or -1:no assign)")
                    .Default(9)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 9 or 25, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm5.Value)
        {
            Rp23xxPwm5aGpio = this.Config<int>("RP23XX_PWM5A_GPIO")
                .Prompt("GPIO pin for PWM5 channel 1 (10, 26 or -1:no assign)")
                .Default(10)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 10 or 26, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm5bGpio = this.Config<int>("RP23XX_PWM5B_GPIO")
                    .Prompt("GPIO pin for PWM5 channel 2 (11, 27 or -1:no assign)")
                    .Default(11)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 11 or 27, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm6.Value)
        {
            Rp23xxPwm6aGpio = this.Config<int>("RP23XX_PWM6A_GPIO")
                .Prompt("GPIO pin for PWM6 channel 1 (12, 28 or -1:no assign)")
                .Default(12)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 12 or 28, any other value disables the output.\nRefer to board documentation to see which pins are available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm6bGpio = this.Config<int>("RP23XX_PWM6B_GPIO")
                    .Prompt("GPIO pin for PWM6 channel 2 (13, 29 or -1:no assign)")
                    .Default(13)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 13 or 29, any other value disables the output.\nRefer to board documentation to see which pins are available.");
            }
        }

        if (Symbols.Rp23xxPwm7.Value)
        {
            Rp23xxPwm7aGpio = this.Config<int>("RP23XX_PWM7A_GPIO")
                .Prompt("GPIO pin for PWM7 channel 1 (14 or -1:no assign)")
                .Default(14)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("This sets the GPIO pin to use for the A channel it must be\neither 14, any other value disables the output.\nRefer to board documentation to see if pin 14 is available.");

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                Rp23xxPwm7bGpio = this.Config<int>("RP23XX_PWM7B_GPIO")
                    .Prompt("GPIO pin for PWM7 channel 2 (15 or -1:no assign)")
                    .Default(15)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                    .Help("This sets the GPIO pin to use for the B channel it must be\neither 15, any other value disables the output.\nRefer to board documentation to see if pin 15 is available.");
            }
        }

        if (Symbols.Rp23xxI2s.Value)
        {
            Rp23xxI2sData = this.Config<int>("RP23XX_I2S_DATA")
                .Prompt("GPIO pin for I2S DATA (0-29)")
                .Default(9)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"));

            Rp23xxI2sClock = this.Config<int>("RP23XX_I2S_CLOCK")
                .Prompt("GPIO pin for I2S CLOCK (0-29)")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"));
        }

        if (Symbols.Rp23xxBoardHasWs2812.Value)
        {
            Rp23xxWs2812GpioPin = this.Config<int>("RP23XX_WS2812_GPIO_PIN")
                .Prompt("GPIO pin for ws2812 data line (0-29)")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("29"))
                .Help("This is the GPIO pin used to send data to the\nconfigured ws2812 pixels.");

            Rp23xxWs2812PwrGpio = this.Config<int>("RP23XX_WS2812_PWR_GPIO")
                .Prompt("GPIO pin for ws2812 power (0-29, or -1 if not used)")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("29"))
                .Help("Some RP23XX boards have an on-board ws2812\nthat is powered by a GPIO pin.  Set this\nvalue to -1 if your board does not have\nsuch a pin.");
        }
    }
}
