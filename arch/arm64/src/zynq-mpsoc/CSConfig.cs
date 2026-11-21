using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.ZynqMpsoc;

internal sealed class ZynqMpsocMenu : Menu
{
    public Config<int> XparCpuCortexa530CpuClkFreqHz { get; private set; } = null!;
    public Config<int> XparCpuCortexa530TimestampClkFreq { get; private set; } = null!;
    public ZynqMpsocXilinxZynqMpsocPeripheralSelectionMenu XilinxZynqMpsocPeripheralSelection { get; private set; } = null!;
    public ZynqMpsocEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;

    internal ZynqMpsocMenu()
    {
        if (Symbols.ArchChipZynqMpsoc.Value)
        {
            XparCpuCortexa530CpuClkFreqHz = this.Config<int>("XPAR_CPU_CORTEXA53_0_CPU_CLK_FREQ_HZ")
                .Prompt("Zynq Mpsoc cpu clock")
                .Default(1199988037)
                .Help("Canonical definitions for cpu PSU_CORTEXA53_0.");

            XparCpuCortexa530TimestampClkFreq = this.Config<int>("XPAR_CPU_CORTEXA53_0_TIMESTAMP_CLK_FREQ")
                .Prompt("Zynq Mpsoc peripheral clock")
                .Default(99999001)
                .Help("Canonical definitions for peripheral PSU_CORTEXA53_0.");

            XilinxZynqMpsocPeripheralSelection = this.Add(new ZynqMpsocXilinxZynqMpsocPeripheralSelectionMenu());

            if (Symbols.ZynqEnet.Value)
            {
                EthernetConfiguration = this.Add(new ZynqMpsocEthernetConfigurationMenu());
            }
        }
    }
}

internal sealed class ZynqMpsocXilinxZynqMpsocPeripheralSelectionMenu : Menu
{
    public Config<bool> ZynqMpsocUart0 { get; private set; } = null!;
    public Config<bool> ZynqMpsocUart1 { get; private set; } = null!;
    public Config<bool> ZynqEnet { get; private set; } = null!;

    internal ZynqMpsocXilinxZynqMpsocPeripheralSelectionMenu() : base("XILINX ZYNQ_MPSOC Peripheral Selection")
    {
        ZynqMpsocUart0 = this.Config<bool>("ZYNQ_MPSOC_UART0")
            .Prompt("UART 0")
            .Default(true)
            .Help("Select to enable support for UART0.");
        if (Symbols.ZynqMpsocUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        ZynqMpsocUart1 = this.Config<bool>("ZYNQ_MPSOC_UART1")
            .Prompt("UART 1")
            .Default(false)
            .Help("Select to enable support for UART1.");
        if (Symbols.ZynqMpsocUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        ZynqEnet = this.Config<bool>("ZYNQ_ENET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.ZynqEnet.Value)
        {
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }
    }
}

internal sealed class ZynqMpsocEthernetConfigurationMenu : Menu
{
    public enum ZynqEthernetInterface { Enet1, Enet2, Enet3, Enet4 }
    public enum GmacSpeed { Eth10mbps, Eth100mbps, Eth1000mbps }
    public Choice<ZynqEthernetInterface> SelectedZynqEthernetInterface { get; private set; } = null!;
    public Config<int> ZynqGmacNrxbuffers { get; private set; } = null!;
    public Config<int> ZynqGmacNtxbuffers { get; private set; } = null!;
    public Config<int> ZynqGmacRxdmaBufsize { get; private set; } = null!;
    public Config<bool> ZynqGmacPreallocate { get; private set; } = null!;
    public Config<bool> ZynqGmacNbc { get; private set; } = null!;
    public Config<int> ZynqGmacPhyaddr { get; private set; } = null!;
    public Config<bool> ZynqEnetPhyinit { get; private set; } = null!;
    public Config<bool> ZynqGmacAutoneg { get; private set; } = null!;
    public Config<bool> ZynqGmacEthfd { get; private set; } = null!;
    public Choice<GmacSpeed> SelectedGmacSpeed { get; private set; } = null!;
    public Config<bool> ZynqGmacRegdebug { get; private set; } = null!;

    internal ZynqMpsocEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        if (Symbols.ZynqEnet.Value)
        {
            SelectedZynqEthernetInterface = this.Choice<ZynqEthernetInterface>(choice =>
            {
                choice.Prompt("ZYNQ Ethernet Interface");
                choice.Default(ZynqEthernetInterface.Enet4);

                choice.Option(ZynqEthernetInterface.Enet1, "ZYNQ_ENET1", "ENET 1");

                choice.Option(ZynqEthernetInterface.Enet2, "ZYNQ_ENET2", "ENET 2");

                choice.Option(ZynqEthernetInterface.Enet3, "ZYNQ_ENET3", "ENET 3");

                choice.Option(ZynqEthernetInterface.Enet4, "ZYNQ_ENET4", "ENET 4");
            });
        }

        ZynqGmacNrxbuffers = this.Config<int>("ZYNQ_GMAC_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Range(static () => RuleValue.From("16"), static () => RuleValue.From("256"))
            .Help("GMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated. The selected value must be an\neven power of 2.");

        ZynqGmacNtxbuffers = this.Config<int>("ZYNQ_GMAC_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Range(static () => RuleValue.From("8"), static () => RuleValue.From("256"))
            .Help("GMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        ZynqGmacRxdmaBufsize = this.Config<int>("ZYNQ_GMAC_RXDMA_BUFSIZE")
            .Prompt("RX DMA buffer size")
            .Default(128)
            .Range(static () => RuleValue.From("64"), static () => RuleValue.From("10240"))
            .Help("DMA receive buffer size in external AMBA (AHB/AXI) system memory.\nThe value defined by these bits determines the size of buffer to\nuse in main system memory when writing received data. The value\nmust be defined as multiples of 64 bytes, i.e. 64, 128, 256...");

        ZynqGmacPreallocate = this.Config<bool>("ZYNQ_GMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer and descriptor may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This option selects pre-\nallocated buffer memory.");

        ZynqGmacNbc = this.Config<bool>("ZYNQ_GMAC_NBC")
            .Prompt("No Broadcast")
            .Default(false)
            .Help("when set to logic one, frames addressed to the broadcast address of\nall ones will not be accepted.");

        ZynqGmacPhyaddr = this.Config<int>("ZYNQ_GMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        ZynqEnetPhyinit = this.Config<bool>("ZYNQ_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization for ENET")
            .Default(true)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_ZYNQ_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nzynq_phy_boardinitialize();  The ZYNQ ENET driver will call this\nfunction one time before it first uses the PHY.");

        ZynqGmacAutoneg = this.Config<bool>("ZYNQ_GMAC_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!ZynqGmacAutoneg.Value)
        {
            ZynqGmacEthfd = this.Config<bool>("ZYNQ_GMAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If ZYNQ_GMAC_AUTONEG is not defined, then this may be defined to\nselect full duplex mode. Default: half-duplex");

            SelectedGmacSpeed = this.Choice<GmacSpeed>(choice =>
            {
                choice.Prompt("GMAC Speed");
                choice.Default(GmacSpeed.Eth100mbps);
                choice.Help("If autonegotiation is not used, then you must select the fixed speed\nof the PHY");

                choice.Option(GmacSpeed.Eth10mbps, "ZYNQ_GMAC_ETH10MBPS", "10 Mbps")
                    .Help("If ZYNQ_GMAC_AUTONEG is not defined, then this may be defined to select 10 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(GmacSpeed.Eth100mbps, "ZYNQ_GMAC_ETH100MBPS", "100 Mbps")
                    .Help("If ZYNQ_GMAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(GmacSpeed.Eth1000mbps, "ZYNQ_GMAC_ETH1000MBPS", "1000 Mbps")
                    .Help("If ZYNQ_GMAC_AUTONEG is not defined, then this may be defined to select 1000 MBps\nspeed.  Default: 100 Mbps");
            });
        }

        if (Symbols.DebugNetInfo.Value)
        {
            ZynqGmacRegdebug = this.Config<bool>("ZYNQ_GMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}
