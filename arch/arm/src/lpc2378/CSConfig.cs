using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc2378;

internal sealed class Lpc2378Menu : Menu
{
    public enum MemoryExecutionMode { ExtmemMode, RamMode, DefaultMode }
    public Choice<MemoryExecutionMode> SelectedMemoryExecutionMode { get; private set; } = null!;
    public Config<Hex> Lpc2378CodeBase { get; private set; } = null!;
    public Config<bool> Lpc2378PllSetup { get; private set; } = null!;
    public Config<int> Lpc2378PllClksrc { get; private set; } = null!;
    public Config<bool> Lpc2378MamSetup { get; private set; } = null!;
    public Config<int> Lpc2378MamcrValue { get; private set; } = null!;
    public Config<int> Lpc2378MamtimValue { get; private set; } = null!;
    public Config<bool> Lpc2378ApbdivSetup { get; private set; } = null!;
    public Config<int> Lpc2378ApbdivValue { get; private set; } = null!;
    public Config<bool> Lpc2378EmcSetup { get; private set; } = null!;
    public Config<bool> Lpc2378Bcfg0Setup { get; private set; } = null!;
    public Config<bool> Lpc2378Bcfg1Setup { get; private set; } = null!;
    public Config<bool> Lpc2378Bcfg2Setup { get; private set; } = null!;
    public Config<bool> Bcfg3Setup { get; private set; } = null!;
    public Config<bool> Lpc2378AdcSetup { get; private set; } = null!;
    public Lpc2378PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Lpc2378UsbDeviceConfigurationMenu UsbDeviceConfiguration { get; private set; } = null!;

    internal Lpc2378Menu()
    {
        this.Comment("LPC2378 Configuration Options");

        SelectedMemoryExecutionMode = this.Choice<MemoryExecutionMode>(choice =>
        {
            choice.Prompt("Memory Execution Mode");
            choice.Default(MemoryExecutionMode.DefaultMode);

            if (Symbols.Experimental.Value)
            {
                choice.Option(MemoryExecutionMode.ExtmemMode, "LPC2378_EXTMEM_MODE", "External Memory Mode")
                    .Help("Code executes from external memory starting at address 0x8000:0000.");
            }

            if (Symbols.Experimental.Value)
            {
                choice.Option(MemoryExecutionMode.RamMode, "LPC2378_RAM_MODE", "RAM Memory Mode")
                    .Help("Code executes from on-chip RAM at address 0x4000:0000.");
            }

            choice.Option(MemoryExecutionMode.DefaultMode, "LPC2378_DEFAULT_MODE", "Default Memory Mode")
                .Help("Executes from 0x0000:0000.  In non-default modes, the MEMAP register\nis set override the settings of the CPU configuration pins.");
        });

        Lpc2378CodeBase = this.Config<Hex>("LPC2378_CODE_BASE")
            .Prompt("Execution Base Address")
            .Default(static () => RuleValue.From("0x00000000"))
            .Help("This must match the expected address for the selected \"Memory\nExecution Address\":\n\nLPC2378_EXTMEM_MODE:  0x8000:0000\nLPC2378_RAM_MODE:     0x4000:0000\nLPC2378_DEFAULT_MODE: 0x0000:0000");

        Lpc2378PllSetup = this.Config<bool>("LPC2378_PLL_SETUP")
            .Prompt("Configure the PLL")
            .Default(true);

        if (Lpc2378PllSetup.Value)
        {
            Lpc2378PllClksrc = this.Config<int>("LPC2378_PLL_CLKSRC")
                .Prompt("PLL clock source")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("PLL clock source");
        }

        Lpc2378MamSetup = this.Config<bool>("LPC2378_MAM_SETUP")
            .Prompt("Configure the Memory Accelerator Module (MAM)")
            .Default(true);

        Lpc2378MamcrValue = this.Config<int>("LPC2378_MAMCR_VALUE")
            .Prompt("Memory accelerator mode")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
            .Help("Memory accelerator mode:\n\nOFF             0\nPART    1\nFULL    2");

        Lpc2378MamtimValue = this.Config<int>("LPC2378_MAMTIM_VALUE")
            .Prompt("Memory accelerator timing value")
            .Default(3)
            .Help("Memory accelerator timing value");

        if (Symbols.Experimental.Value)
        {
            Lpc2378ApbdivSetup = this.Config<bool>("LPC2378_APBDIV_SETUP")
                .Prompt("Configure the APB Divider")
                .Default(true);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378ApbdivValue = this.Config<int>("LPC2378_APBDIV_VALUE")
                .Prompt("APB Divisor")
                .Default(1);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378EmcSetup = this.Config<bool>("LPC2378_EMC_SETUP")
                .Prompt("Configure EMC")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378Bcfg0Setup = this.Config<bool>("LPC2378_BCFG0_SETUP")
                .Prompt("Configure BCFG0")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378Bcfg1Setup = this.Config<bool>("LPC2378_BCFG1_SETUP")
                .Prompt("Configure BCFG1")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378Bcfg2Setup = this.Config<bool>("LPC2378_BCFG2_SETUP")
                .Prompt("Configure BCFG2")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Bcfg3Setup = this.Config<bool>("BCFG3_SETUP")
                .Prompt("Configure BCFG3")
                .Default(false);
        }

        if (Symbols.Experimental.Value)
        {
            Lpc2378AdcSetup = this.Config<bool>("LPC2378_ADC_SETUP")
                .Prompt("Configure ADC")
                .Default(true);
        }

        PeripheralSupport = this.Add(new Lpc2378PeripheralSupportMenu());

        if (Symbols.Lpc2378Usbdev.Value)
        {
            UsbDeviceConfiguration = this.Add(new Lpc2378UsbDeviceConfigurationMenu());
        }
    }
}

internal sealed class Lpc2378PeripheralSupportMenu : Menu
{
    public Config<bool> Lpc2378Uart0 { get; private set; } = null!;
    public Config<bool> Lpc2378Uart1 { get; private set; } = null!;
    public Config<bool> Lpc2378Uart2 { get; private set; } = null!;
    public Config<bool> Lpc2378Uart3 { get; private set; } = null!;
    public Config<bool> Lpc2378Usbdev { get; private set; } = null!;
    public Config<bool> Lpc2378I2c0 { get; private set; } = null!;
    public Config<bool> Lpc2378I2c1 { get; private set; } = null!;
    public Config<bool> Lpc2378I2c2 { get; private set; } = null!;
    public Config<bool> Lpc2378Spi { get; private set; } = null!;

    internal Lpc2378PeripheralSupportMenu() : base("LPC2378 Peripheral Support")
    {
        Lpc2378Uart0 = this.Config<bool>("LPC2378_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Lpc2378Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
        }

        Lpc2378Uart1 = this.Config<bool>("LPC2378_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Lpc2378Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }

        Lpc2378Uart2 = this.Config<bool>("LPC2378_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Lpc2378Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
        }

        Lpc2378Uart3 = this.Config<bool>("LPC2378_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Lpc2378Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
        }

        if (Symbols.Usbdev.Value)
        {
            Lpc2378Usbdev = this.Config<bool>("LPC2378_USBDEV")
                .Prompt("USB Device")
                .Default(false);
        }

        Lpc2378I2c0 = this.Config<bool>("LPC2378_I2C0")
            .Prompt("I2C0")
            .Default(false);
        if (Symbols.Lpc2378I2c0.Value)
        {
            Symbols.I2c.Value = true;
        }

        Lpc2378I2c1 = this.Config<bool>("LPC2378_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.Lpc2378I2c1.Value)
        {
            Symbols.I2c.Value = true;
        }

        Lpc2378I2c2 = this.Config<bool>("LPC2378_I2C2")
            .Prompt("I2C2")
            .Default(false);
        if (Symbols.Lpc2378I2c2.Value)
        {
            Symbols.I2c.Value = true;
        }

        Lpc2378Spi = this.Config<bool>("LPC2378_SPI")
            .Prompt("SPI")
            .Default(false);
        if (Symbols.Lpc2378Spi.Value)
        {
            Symbols.Spi.Value = true;
        }
    }
}

internal sealed class Lpc2378UsbDeviceConfigurationMenu : Menu
{
    public Config<bool> Lpc2378UsbdevDma { get; private set; } = null!;
    public Config<int> Lpc2378UsbdevNdmadescriptors { get; private set; } = null!;
    public Config<bool> Lpc2378UsbdevEpfastInterrupt { get; private set; } = null!;
    public Config<bool> Lpc2378UsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> Lpc2378UsbdevRegdebug { get; private set; } = null!;

    internal Lpc2378UsbDeviceConfigurationMenu() : base("LPC2378 USB Device Configuration")
    {
        Lpc2378UsbdevDma = this.Config<bool>("LPC2378_USBDEV_DMA")
            .Prompt("USB Device DMA Support")
            .Default(false);

        if (Lpc2378UsbdevDma.Value)
        {
            Lpc2378UsbdevNdmadescriptors = this.Config<int>("LPC2378_USBDEV_NDMADESCRIPTORS")
                .Prompt("Number of USB DMA Descriptors")
                .Default(8);
        }

        Lpc2378UsbdevEpfastInterrupt = this.Config<bool>("LPC2378_USBDEV_EPFAST_INTERRUPT")
            .Prompt("USB Device Fast Endpoint Interrupts")
            .Default(false);

        Lpc2378UsbdevFrameInterrupt = this.Config<bool>("LPC2378_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB Device Frame Interrupts")
            .Default(false);

        if (Symbols.DebugFeatures.Value)
        {
            Lpc2378UsbdevRegdebug = this.Config<bool>("LPC2378_USBDEV_REGDEBUG")
                .Prompt("USB Device Register-Level Debug Output")
                .Default(false);
        }
    }
}
