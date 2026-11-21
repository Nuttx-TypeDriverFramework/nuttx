using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc214x;

internal sealed class Lpc214xMenu : Menu
{
    public enum MemoryExecutionMode { ExtmemMode, RamMode, DefaultMode }
    public Config<bool> ArchChipLpc2148 { get; private set; } = null!;
    public Choice<MemoryExecutionMode> SelectedMemoryExecutionMode { get; private set; } = null!;
    public Config<Hex> CodeBase { get; private set; } = null!;
    public Config<bool> PllSetup { get; private set; } = null!;
    public Config<bool> MamSetup { get; private set; } = null!;
    public Config<bool> ApbdivSetup { get; private set; } = null!;
    public Config<int> ApbdivValue { get; private set; } = null!;
    public Config<bool> EmcSetup { get; private set; } = null!;
    public Config<bool> Bcfg0Setup { get; private set; } = null!;
    public Config<bool> Bcfg1Setup { get; private set; } = null!;
    public Config<bool> Bcfg2Setup { get; private set; } = null!;
    public Config<bool> Bcfg3Setup { get; private set; } = null!;
    public Config<bool> AdcSetup { get; private set; } = null!;
    public Lpc214xLPC214xPeripheralSupportMenu LPC214xPeripheralSupport { get; private set; } = null!;
    public Config<bool> LPC214xFio { get; private set; } = null!;
    public Lpc214xLPC214xUsbDeviceConfigurationMenu LPC214xUsbDeviceConfiguration { get; private set; } = null!;

    internal Lpc214xMenu()
    {
        this.Comment("LPC214x Configuration Options");

        ArchChipLpc2148 = this.Config<bool>("ARCH_CHIP_LPC2148")
            .Default(true);

        this.Comment("LPC214x Initialization Options");

        SelectedMemoryExecutionMode = this.Choice<MemoryExecutionMode>(choice =>
        {
            choice.Prompt("Memory Execution Mode");
            choice.Default(MemoryExecutionMode.DefaultMode);

            choice.Option(MemoryExecutionMode.ExtmemMode, "EXTMEM_MODE", "External Memory Mode")
                .Help("Code executes from external memory starting at address 0x8000:0000.");

            choice.Option(MemoryExecutionMode.RamMode, "RAM_MODE", "RAM Memory Mode")
                .Help("Code executes from on-chip RAM at address 0x4000:0000.");

            choice.Option(MemoryExecutionMode.DefaultMode, "DEFAULT_MODE", "Default Memory Mode")
                .Help("Executes from 0x0000:0000.  In non-default modes, the MEMAP register\nis set override the settings of the CPU configuration pins.");
        });

        CodeBase = this.Config<Hex>("CODE_BASE")
            .Prompt("Execution Base Address")
            .Default(static () => RuleValue.From("0x00000000"))
            .Help("This must match the expected address for the selected \"Memory\nExecution Address\":\n\nEXTMEM_MODE:  0x8000:0000\nRAM_MODE:     0x4000:0000\nDEFAULT_MODE: 0x0000:0000");

        PllSetup = this.Config<bool>("PLL_SETUP")
            .Prompt("Configure the PLL")
            .Default(true);

        MamSetup = this.Config<bool>("MAM_SETUP")
            .Prompt("Configure the Memory Accelerator Module (MAM)")
            .Default(true);

        ApbdivSetup = this.Config<bool>("APBDIV_SETUP")
            .Prompt("Configure the APB Divider")
            .Default(true);

        ApbdivValue = this.Config<int>("APBDIV_VALUE")
            .Prompt("APB Divisor")
            .Default(1);

        EmcSetup = this.Config<bool>("EMC_SETUP")
            .Prompt("Configure EMC")
            .Default(false);

        Bcfg0Setup = this.Config<bool>("BCFG0_SETUP")
            .Prompt("Configure BCFG0")
            .Default(false);

        Bcfg1Setup = this.Config<bool>("BCFG1_SETUP")
            .Prompt("Configure BCFG1")
            .Default(false);

        Bcfg2Setup = this.Config<bool>("BCFG2_SETUP")
            .Prompt("Configure BCFG2")
            .Default(false);

        Bcfg3Setup = this.Config<bool>("BCFG3_SETUP")
            .Prompt("Configure BCFG3")
            .Default(false);

        AdcSetup = this.Config<bool>("ADC_SETUP")
            .Prompt("Configure ADC")
            .Default(true);

        LPC214xPeripheralSupport = this.Add(new Lpc214xLPC214xPeripheralSupportMenu());

        LPC214xFio = this.Config<bool>("LPC214x_FIO")
            .Prompt("Fast GPIO")
            .Default(false);

        if (Symbols.Lpc214xUsbdev.Value)
        {
            LPC214xUsbDeviceConfiguration = this.Add(new Lpc214xLPC214xUsbDeviceConfigurationMenu());
        }
    }
}

internal sealed class Lpc214xLPC214xPeripheralSupportMenu : Menu
{
    public Config<bool> Lpc214xUart0 { get; private set; } = null!;
    public Config<bool> Lpc214xUart1 { get; private set; } = null!;
    public Config<bool> Lpc214xUsbdev { get; private set; } = null!;

    internal Lpc214xLPC214xPeripheralSupportMenu() : base("LPC214x Peripheral Support")
    {
        Lpc214xUart0 = this.Config<bool>("LPC214X_UART0")
            .Default(true);
        if (Symbols.Lpc214xUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
        }

        Lpc214xUart1 = this.Config<bool>("LPC214X_UART1")
            .Default(true);
        if (Symbols.Lpc214xUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
        }

        if (Symbols.Usbdev.Value)
        {
            Lpc214xUsbdev = this.Config<bool>("LPC214X_USBDEV")
                .Prompt("USB Device")
                .Default(true);
        }
    }
}

internal sealed class Lpc214xLPC214xUsbDeviceConfigurationMenu : Menu
{
    public Config<bool> Lpc214xUsbdevDma { get; private set; } = null!;
    public Config<Hex> Lpc214xUsbdevDmaintmask { get; private set; } = null!;
    public Config<int> Lpc214xUsbdevNdmadescriptors { get; private set; } = null!;
    public Config<bool> Lpc214xUsbdevEpfastInterrupt { get; private set; } = null!;
    public Config<bool> Lpc214xUsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> Lpc214xUsbdevRegdebug { get; private set; } = null!;

    internal Lpc214xLPC214xUsbDeviceConfigurationMenu() : base("LPC214x USB Device Configuration")
    {
        Lpc214xUsbdevDma = this.Config<bool>("LPC214X_USBDEV_DMA")
            .Prompt("USB Device DMA Support")
            .Default(false);

        if (Lpc214xUsbdevDma.Value)
        {
            Lpc214xUsbdevDmaintmask = this.Config<Hex>("LPC214X_USBDEV_DMAINTMASK")
                .Prompt("DMA interrupt mask")
                .Default(static () => RuleValue.From("0"));

            Lpc214xUsbdevNdmadescriptors = this.Config<int>("LPC214X_USBDEV_NDMADESCRIPTORS")
                .Prompt("Number of USB DMA Descriptors")
                .Default(8);
        }

        Lpc214xUsbdevEpfastInterrupt = this.Config<bool>("LPC214X_USBDEV_EPFAST_INTERRUPT")
            .Prompt("USB Device Fast Endpoint Interrupts")
            .Default(false);

        Lpc214xUsbdevFrameInterrupt = this.Config<bool>("LPC214X_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB Device Frame Interrupts")
            .Default(false);

        if (Symbols.DebugFeatures.Value)
        {
            Lpc214xUsbdevRegdebug = this.Config<bool>("LPC214X_USBDEV_REGDEBUG")
                .Prompt("USB Device Register-Level Debug Output")
                .Default(false);
        }
    }
}
