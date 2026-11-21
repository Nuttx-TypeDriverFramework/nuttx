using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Bl602;

internal sealed class Bl602Menu : Menu
{
    public Bl602PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Bl602Menu()
    {
        this.Comment("BL602 Configuration Options");

        PeripheralSupport = this.Add(new Bl602PeripheralSupportMenu());
    }
}

internal sealed class Bl602PeripheralSupportMenu : Menu
{
    public Config<bool> Bl602Dma { get; private set; } = null!;
    public Config<bool> Bl602HaveUart0 { get; private set; } = null!;
    public Config<bool> Bl602Uart0 { get; private set; } = null!;
    public Config<bool> Bl602HaveUart1 { get; private set; } = null!;
    public Config<bool> Bl602Uart1 { get; private set; } = null!;
    public Config<bool> Bl602Timer0 { get; private set; } = null!;
    public Config<bool> Bl602Timer1 { get; private set; } = null!;
    public Config<bool> Bl602Pwm0 { get; private set; } = null!;
    public Config<bool> Bl602I2c0 { get; private set; } = null!;
    public Config<bool> Bl602I2cDma { get; private set; } = null!;
    public Config<bool> Bl602Spi0 { get; private set; } = null!;
    public Config<bool> Bl602SpiDma { get; private set; } = null!;
    public Config<bool> Bl602Rtc { get; private set; } = null!;
    public Config<bool> Bl602RtcUseXtal32k { get; private set; } = null!;
    public Config<bool> Bl602Spiflash { get; private set; } = null!;
    public Bl602SpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public Config<bool> Bl602Wireless { get; private set; } = null!;
    public Config<bool> Bl602WirelessDebug { get; private set; } = null!;
    public Config<string> Bl602WirelessContryCode { get; private set; } = null!;
    public Config<bool> Bl602NetMultiInterface { get; private set; } = null!;
    public Config<bool> Bl602BleController { get; private set; } = null!;

    internal Bl602PeripheralSupportMenu() : base("BL602 Peripheral Support")
    {
        Bl602Dma = this.Config<bool>("BL602_DMA")
            .Prompt("DMA")
            .Default(false);
        if (Symbols.Bl602Dma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Bl602HaveUart0 = this.Config<bool>("BL602_HAVE_UART0")
            .Prompt("UART0");
        if (Symbols.Bl602HaveUart0.Value)
        {
            Symbols.Bl602Uart0.Value = true;
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl602Uart0 = this.Config<bool>("BL602_UART0")
            .Default(false);

        Bl602HaveUart1 = this.Config<bool>("BL602_HAVE_UART1")
            .Prompt("UART1");
        if (Symbols.Bl602HaveUart1.Value)
        {
            Symbols.Bl602Uart1.Value = true;
            Symbols.ArchHaveUart1.Raw = "y";
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Bl602Uart1 = this.Config<bool>("BL602_UART1")
            .Default(false);

        Bl602Timer0 = this.Config<bool>("BL602_TIMER0")
            .Prompt("TIMER0");

        Bl602Timer1 = this.Config<bool>("BL602_TIMER1")
            .Prompt("TIMER1");

        Bl602Pwm0 = this.Config<bool>("BL602_PWM0")
            .Prompt("PWM0");

        Bl602I2c0 = this.Config<bool>("BL602_I2C0")
            .Prompt("I2C0");

        if (Bl602Dma.Value)
        {
            Bl602I2cDma = this.Config<bool>("BL602_I2C_DMA")
                .Prompt("I2C DMA support")
                .Default(false)
                .Help("Select to enable DMA SPI transfers");
        }

        Bl602Spi0 = this.Config<bool>("BL602_SPI0")
            .Prompt("SPI0");

        if (Bl602Dma.Value)
        {
            Bl602SpiDma = this.Config<bool>("BL602_SPI_DMA")
                .Prompt("SPI DMA support")
                .Default(false)
                .Help("Select to enable DMA SPI transfers");
        }

        Bl602Rtc = this.Config<bool>("BL602_RTC")
            .Prompt("RTC");

        if (Bl602Rtc.Value)
        {
            Bl602RtcUseXtal32k = this.Config<bool>("BL602_RTC_USE_XTAL32K")
                .Prompt("Select enable RTC XTAL32K clock source, otherwise use internal RC32K")
                .Default(false);
        }

        Bl602Spiflash = this.Config<bool>("BL602_SPIFLASH")
            .Prompt("SPI Flash")
            .Default(false);
        if (Symbols.Bl602Spiflash.Value)
        {
            Symbols.Mtd.Value = true;
            Symbols.MtdPartition.Value = true;
        }

        if (Bl602Spiflash.Value)
        {
            SpiFlashConfiguration = this.Add(new Bl602SpiFlashConfigurationMenu());
        }

        if (Symbols.SchedWorkqueue.Value)
        {
            Bl602Wireless = this.Config<bool>("BL602_WIRELESS")
                .Prompt("Wireless & WiFi Support")
                .Default(false);
        }

        if (Bl602Wireless.Value)
        {
            Bl602WirelessDebug = this.Config<bool>("BL602_WIRELESS_DEBUG")
                .Prompt("Wireless Debug Log")
                .Default(false);
        }

        if (Bl602Wireless.Value)
        {
            Bl602WirelessContryCode = this.Config<string>("BL602_WIRELESS_CONTRY_CODE")
                .Prompt("WiFi Country Code")
                .Default("CN");
        }

        if (Bl602Wireless.Value)
        {
            Bl602NetMultiInterface = this.Config<bool>("BL602_NET_MULTI_INTERFACE")
                .Prompt("STA and AP as independent interfaces")
                .Default(false);
        }

        if (!Symbols.DisableMqueue.Value)
        {
            if (Symbols.SchedWorkqueue.Value)
            {
                if (Bl602Wireless.Value)
                {
                    Bl602BleController = this.Config<bool>("BL602_BLE_CONTROLLER")
                        .Prompt("ble controller support")
                        .Default(false);
                }
            }
        }
    }
}

internal sealed class Bl602SpiFlashConfigurationMenu : Menu
{
    public Config<Hex> Bl602MtdOffset { get; private set; } = null!;
    public Config<Hex> Bl602MtdSize { get; private set; } = null!;

    internal Bl602SpiFlashConfigurationMenu() : base("SPI Flash configuration")
    {
        Bl602MtdOffset = this.Config<Hex>("BL602_MTD_OFFSET")
            .Prompt("MTD base address in SPI Flash")
            .Default(static () => RuleValue.From("0x001c5000"))
            .Help("MTD base address in SPI Flash.");

        Bl602MtdSize = this.Config<Hex>("BL602_MTD_SIZE")
            .Prompt("MTD size in SPI Flash")
            .Default(static () => RuleValue.From("0x30000"))
            .Help("MTD size in SPI Flash.");
    }
}
