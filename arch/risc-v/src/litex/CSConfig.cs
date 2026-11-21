using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Litex;

internal sealed class LitexMenu : Menu
{
    public Config<int> LitexSysCoreFreqHz { get; private set; } = null!;
    public Config<bool> LitexCoherentDma { get; private set; } = null!;
    public Config<Hex> LitexFdtMemoryAddress { get; private set; } = null!;
    public LitexPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public LitexEmacDeviceDriverOptionsMenu EmacDeviceDriverOptions { get; private set; } = null!;
    public LitexMmuOptionsMenu MmuOptions { get; private set; } = null!;

    internal LitexMenu()
    {
        this.Comment("LITEX Configuration Options");

        LitexSysCoreFreqHz = this.Config<int>("LITEX_SYS_CORE_FREQ_HZ")
            .Prompt("Risc-V system core frequency (Hz)")
            .Default(100000000)
            .Help("This value should match default frequency of the FPGA fabric system clock.");

        LitexCoherentDma = this.Config<bool>("LITEX_COHERENT_DMA")
            .Prompt("Litex Coherent DMA")
            .Default(false)
            .Help("Select this option if the soft core was build with coherent DMA. When selected,\ndcache is considered coherent and not invalidated before DMA transfers.");

        LitexFdtMemoryAddress = this.Config<Hex>("LITEX_FDT_MEMORY_ADDRESS")
            .Prompt("Location of the FDT in memory")
            .Default(static () => RuleValue.From("0x40EF0000"));

        PeripheralSupport = this.Add(new LitexPeripheralSupportMenu());

        if (Symbols.LitexEthmac.Value)
        {
            EmacDeviceDriverOptions = this.Add(new LitexEmacDeviceDriverOptionsMenu());
        }

        if (Symbols.ArchUseMmu.Value)
        {
            MmuOptions = this.Add(new LitexMmuOptionsMenu());
        }
    }
}

internal sealed class LitexPeripheralSupportMenu : Menu
{
    public Config<bool> LitexUseCustomMemoryMap { get; private set; } = null!;
    public Config<string> LitexCustomMemoryMapPath { get; private set; } = null!;
    public Config<bool> LitexUseCustomIrqDefinitions { get; private set; } = null!;
    public Config<string> LitexCustomIrqDefinitionsPath { get; private set; } = null!;
    public Config<bool> LitexGpio { get; private set; } = null!;
    public Config<bool> LitexGpioIrq { get; private set; } = null!;
    public Config<bool> LitexHaveUart0 { get; private set; } = null!;
    public Config<bool> LitexUart0 { get; private set; } = null!;
    public Config<bool> LitexSdio { get; private set; } = null!;
    public Config<bool> LitexSdio1 { get; private set; } = null!;
    public Config<bool> LitexPwm { get; private set; } = null!;
    public Config<int> LitexIdmodeFreq { get; private set; } = null!;
    public Config<int> LitexMmcxfrFreq { get; private set; } = null!;
    public Config<int> LitexSd4bitFreq { get; private set; } = null!;
    public Config<bool> LitexEthmac { get; private set; } = null!;

    internal LitexPeripheralSupportMenu() : base("LITEX Peripheral Support")
    {
        LitexUseCustomMemoryMap = this.Config<bool>("LITEX_USE_CUSTOM_MEMORY_MAP")
            .Prompt("Custom peripheral memory mapping")
            .Default(false)
            .Help("Use a custom memory map for the peripheral base addresses defined in\narch/risc-v/src/litex/hardware/litex_memorymap.h.");

        if (LitexUseCustomMemoryMap.Value)
        {
            LitexCustomMemoryMapPath = this.Config<string>("LITEX_CUSTOM_MEMORY_MAP_PATH")
                .Prompt("Path to custom memory map include file.")
                .Default("")
                .Help("Specify the path to the file containing the peripheral memory mapping.\nThe path specified must be relative to arch/risc-v/src/litex/hardware/litex_memorymap.h.\nThe file must redefine any symbols which are intended to be overridden.");
        }

        LitexUseCustomIrqDefinitions = this.Config<bool>("LITEX_USE_CUSTOM_IRQ_DEFINITIONS")
            .Prompt("Custom IRQ mapping")
            .Default(false)
            .Help("Use custom definitions for risc-v IRQ numbers and sequence.\nAllowing for the definitions in arch/risc-v/include/litex/irq.h to be overridden.");

        if (LitexUseCustomIrqDefinitions.Value)
        {
            LitexCustomIrqDefinitionsPath = this.Config<string>("LITEX_CUSTOM_IRQ_DEFINITIONS_PATH")
                .Prompt("Path to custom IRQ mapping include file.")
                .Default("")
                .Help("Specify the path to the file containing the custom IRQ definitions.\nThe path specified must be relative to arch/risc-v/include/litex/irq.\nThe file must redefine any symbols which are intended to be overridden.");
        }

        LitexGpio = this.Config<bool>("LITEX_GPIO")
            .Prompt("GPIO")
            .Default(false)
            .Help("Select if gateware configuration has a GPIO interface available.");

        if (LitexGpio.Value)
        {
            LitexGpioIrq = this.Config<bool>("LITEX_GPIO_IRQ")
                .Prompt("Enable GPIO IRQ")
                .Default(false)
                .Help("Select if gateware configuration has support for GPIO IRQ events.");
        }

        LitexHaveUart0 = this.Config<bool>("LITEX_HAVE_UART0")
            .Default(true);
        if (Symbols.LitexHaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        LitexUart0 = this.Config<bool>("LITEX_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.LitexUart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.LitexUart.Raw = "y";
        }

        LitexSdio = this.Config<bool>("LITEX_SDIO")
            .Prompt("SDIO")
            .Default(false);
        if (Symbols.LitexSdio.Value)
        {
            Symbols.SchedHpwork.Value = true;
            Symbols.Mmcsd.Value = true;
            Symbols.MmcsdSdio.Value = true;
            Symbols.SdioBlocksetup.Value = true;
            Symbols.ArchHaveSdio.Value = true;
            Symbols.SdioDma.Value = true;
        }

        if (LitexSdio.Value)
        {
            LitexSdio1 = this.Config<bool>("LITEX_SDIO1")
                .Prompt("Enable SDIO1")
                .Default(() => LitexSdio.Value);
            if (Symbols.LitexSdio1.Value)
            {
                Symbols.LitexSdioDma.Raw = "y";
            }
        }

        LitexPwm = this.Config<bool>("LITEX_PWM")
            .Prompt("Enable PWM controller")
            .Default(false);

        if (LitexSdio1.Value)
        {
            LitexIdmodeFreq = this.Config<int>("LITEX_IDMODE_FREQ")
                .Prompt("ID mode frequency")
                .Default(400000)
                .Help("Initial, ID mode SD frequency");

            LitexMmcxfrFreq = this.Config<int>("LITEX_MMCXFR_FREQ")
                .Prompt("MMC transfer frequency")
                .Default(25000000)
                .Help("Frequency to use for transferring data to/from an MMC card");

            LitexSd4bitFreq = this.Config<int>("LITEX_SD4BIT_FREQ")
                .Prompt("SD 4-bit transfer frequency")
                .Default(50000000)
                .Help("Frequency to use for transferring data to/from an SD card using all four data lines.");
        }

        LitexEthmac = this.Config<bool>("LITEX_ETHMAC")
            .Prompt("ETHMAC")
            .Default(false);
        if (Symbols.LitexEthmac.Value)
        {
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
            Symbols.Net.Value = true;
            Symbols.Netdevices.Value = true;
        }
    }
}

internal sealed class LitexEmacDeviceDriverOptionsMenu : Menu
{
    public Config<int> LitexEmacPhyaddr { get; private set; } = null!;

    internal LitexEmacDeviceDriverOptionsMenu() : base("LITEX EMAC device driver options")
    {
        LitexEmacPhyaddr = this.Config<int>("LITEX_EMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");
    }
}

internal sealed class LitexMmuOptionsMenu : Menu
{
    public Config<Hex> LitexMmuIoBase { get; private set; } = null!;
    public Config<Hex> LitexMmuIoSize { get; private set; } = null!;
    public Config<int> LitexMmuL1Size { get; private set; } = null!;
    public Config<int> LitexMmuL2Size { get; private set; } = null!;

    internal LitexMmuOptionsMenu() : base("LITEX MMU options")
    {
        LitexMmuIoBase = this.Config<Hex>("LITEX_MMU_IO_BASE")
            .Prompt("IO base address.")
            .Default(static () => RuleValue.From("0x80000000"))
            .Help("The base address for the IO MMU mapping.");

        LitexMmuIoSize = this.Config<Hex>("LITEX_MMU_IO_SIZE")
            .Prompt("IO base address.")
            .Default(static () => RuleValue.From("0x7F000000"))
            .Help("The size for the IO MMU mapping.");

        LitexMmuL1Size = this.Config<int>("LITEX_MMU_L1_SIZE")
            .Prompt("L1 page table size.")
            .Default(1024)
            .Help("The size of the L1 page table. Each entry in the page table represents a 4MB L1 page.");

        LitexMmuL2Size = this.Config<int>("LITEX_MMU_L2_SIZE")
            .Prompt("L2 page table size.")
            .Default(4096)
            .Help("The size of the L2 page table. Each entry in the page table represents a 4kB L1 page.");
    }
}
