using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx6;

internal sealed class Imx6Menu : Menu
{
    public enum IMx6BootConfiguration { Ocram, Sdram, Nor, Sram }
    public Imx6IMX6ChipSelectionMenu IMX6ChipSelection { get; private set; } = null!;
    public Config<bool> Imx6Ecspi { get; private set; } = null!;
    public Imx6IMX6PeripheralSelectionMenu IMX6PeripheralSelection { get; private set; } = null!;
    public Imx6EthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Config<int> ImxDdrSize { get; private set; } = null!;
    public Choice<IMx6BootConfiguration> SelectedIMx6BootConfiguration { get; private set; } = null!;
    public Config<bool> Imx6DdrcsPgheap { get; private set; } = null!;
    public Config<Hex> Imx6DdrcsPgheapOffset { get; private set; } = null!;
    public Config<int> Imx6DdrcsPgheapSize { get; private set; } = null!;

    internal Imx6Menu()
    {
        if (Symbols.ArchChipImx6.Value)
        {
            IMX6ChipSelection = this.Add(new Imx6IMX6ChipSelectionMenu());

            Imx6Ecspi = this.Config<bool>("IMX6_ECSPI")
                .Default(false);

            IMX6PeripheralSelection = this.Add(new Imx6IMX6PeripheralSelectionMenu());

            if (Symbols.Imx6Enet.Value)
            {
                EthernetConfiguration = this.Add(new Imx6EthernetConfigurationMenu());
            }

            ImxDdrSize = this.Config<int>("IMX_DDR_SIZE")
                .Prompt("Installed DRAM size (bytes)")
                .Default(268435456);

            SelectedIMx6BootConfiguration = this.Choice<IMx6BootConfiguration>(choice =>
            {
                choice.Prompt("i.MX6 Boot Configuration");
                choice.Default(IMx6BootConfiguration.Sdram);
                choice.Help("The startup code needs to know if the code is running from internal SRAM,\nexternal SRAM, or CS0-3 in order to initialize properly.  Note that the\nboot device is not specified for cases where the code is copied into\nRAM.");

                if (Symbols.BootRunfromisram.Value)
                {
                    choice.Option(IMx6BootConfiguration.Ocram, "IMX6_BOOT_OCRAM", "Running from internal OCRAM");
                }

                if (Symbols.BootRunfromsdram.Value)
                {
                    choice.Option(IMx6BootConfiguration.Sdram, "IMX6_BOOT_SDRAM", "Running from external SDRAM");
                }

                if (Symbols.BootRunfromflash.Value)
                {
                    choice.Option(IMx6BootConfiguration.Nor, "IMX6_BOOT_NOR", "Running from external NOR FLASH");
                }

                if (Symbols.BootRunfromextsram.Value)
                {
                    choice.Option(IMx6BootConfiguration.Sram, "IMX6_BOOT_SRAM", "Running from external SRAM");
                }
            });

            if (SelectedIMx6BootConfiguration.Is(IMx6BootConfiguration.Sdram) && Symbols.ArchAddrenv.Value)
            {
                Imx6DdrcsPgheap = this.Config<bool>("IMX6_DDRCS_PGHEAP")
                    .Prompt("Include DDR-SDRAM in page cache")
                    .Default(true)
                    .Help("Include a portion of DDR-SDRAM memory in the page cache.");
            }

            if (Imx6DdrcsPgheap.Value)
            {
                Imx6DdrcsPgheapOffset = this.Config<Hex>("IMX6_DDRCS_PGHEAP_OFFSET")
                    .Prompt("DDR-SDRAM heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Preserve this number of bytes at the beginning of SDRAM.  The\nportion of DRAM beginning at this offset from the DDRCS base will\nbe added to the heap.");

                Imx6DdrcsPgheapSize = this.Config<int>("IMX6_DDRCS_PGHEAP_SIZE")
                    .Prompt("DDR-SDRAM heap size")
                    .Default(0)
                    .Help("Add the region of DDR-SDRAM beginning at IMX6_DDRCS_PGHEAP_OFFSET\nand of size IMX6_DDRCS_PGHEAP_SIZE to the heap.");
            }
        }
    }
}

internal sealed class Imx6IMX6ChipSelectionMenu : Menu
{
    public enum IMX6CoreConfiguration { Value6sololite, Value6solo, Value6duallite, Value6dual, Value6quad }
    public Choice<IMX6CoreConfiguration> SelectedIMX6CoreConfiguration { get; private set; } = null!;
    public Config<bool> Imx6HaveHdcp { get; private set; } = null!;

    internal Imx6IMX6ChipSelectionMenu() : base("iMX.6 Chip Selection")
    {
        SelectedIMX6CoreConfiguration = this.Choice<IMX6CoreConfiguration>(choice =>
        {
            choice.Prompt("iMX.6 Core Configuration");
            choice.Default(IMX6CoreConfiguration.Value6quad);

            choice.Option(IMX6CoreConfiguration.Value6sololite, "ARCH_CHIP_IMX6_6SOLOLITE", "i.MX 6SoloLite");
            if (choice.Is(IMX6CoreConfiguration.Value6sololite))
            {
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }

            choice.Option(IMX6CoreConfiguration.Value6solo, "ARCH_CHIP_IMX6_6SOLO", "i.MX 6Solo");
            if (choice.Is(IMX6CoreConfiguration.Value6solo))
            {
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }

            choice.Option(IMX6CoreConfiguration.Value6duallite, "ARCH_CHIP_IMX6_6DUALLITE", "i.MX 6DualLite");
            if (choice.Is(IMX6CoreConfiguration.Value6duallite))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }

            choice.Option(IMX6CoreConfiguration.Value6dual, "ARCH_CHIP_IMX6_6DUAL", "i.MX 6Dual");
            if (choice.Is(IMX6CoreConfiguration.Value6dual))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }

            choice.Option(IMX6CoreConfiguration.Value6quad, "ARCH_CHIP_IMX6_6QUAD", "i.MX 6Quad");
            if (choice.Is(IMX6CoreConfiguration.Value6quad))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv7aHaveGicv2.Value = true;
                Symbols.Armv7aHaveGtm.Value = true;
                Symbols.Armv7aHavePtm.Value = true;
            }
        });

        Imx6HaveHdcp = this.Config<bool>("IMX6_HAVE_HDCP")
            .Prompt("HDCP enabled")
            .Default(false)
            .Help("HDCP - High-bandwidth Digital Content Protection");
    }
}

internal sealed class Imx6IMX6PeripheralSelectionMenu : Menu
{
    public Config<bool> Imx6Ecspi1 { get; private set; } = null!;
    public Config<bool> Imx6Ecspi2 { get; private set; } = null!;
    public Config<bool> Imx6Ecspi3 { get; private set; } = null!;
    public Config<bool> Imx6Ecspi4 { get; private set; } = null!;
    public Config<bool> Imx6Ecspi5 { get; private set; } = null!;
    public Config<bool> Imx6Uart1 { get; private set; } = null!;
    public Config<bool> Imx6Uart2 { get; private set; } = null!;
    public Config<bool> Imx6Uart3 { get; private set; } = null!;
    public Config<bool> Imx6Uart4 { get; private set; } = null!;
    public Config<bool> Imx6Uart5 { get; private set; } = null!;
    public Config<bool> Imx6Spi1 { get; private set; } = null!;
    public Config<bool> Imx6Spi2 { get; private set; } = null!;
    public Config<bool> Imx6Enet { get; private set; } = null!;

    internal Imx6IMX6PeripheralSelectionMenu() : base("iMX.6 Peripheral Selection")
    {
        Imx6Ecspi1 = this.Config<bool>("IMX6_ECSPI1")
            .Prompt("ECSPI1")
            .Default(false);
        if (Symbols.Imx6Ecspi1.Value)
        {
            Symbols.Imx6Ecspi.Value = true;
        }

        Imx6Ecspi2 = this.Config<bool>("IMX6_ECSPI2")
            .Prompt("ECSPI2")
            .Default(false);
        if (Symbols.Imx6Ecspi2.Value)
        {
            Symbols.Imx6Ecspi.Value = true;
        }

        Imx6Ecspi3 = this.Config<bool>("IMX6_ECSPI3")
            .Prompt("ECSPI3")
            .Default(false);
        if (Symbols.Imx6Ecspi3.Value)
        {
            Symbols.Imx6Ecspi.Value = true;
        }

        Imx6Ecspi4 = this.Config<bool>("IMX6_ECSPI4")
            .Prompt("ECSPI4")
            .Default(false);
        if (Symbols.Imx6Ecspi4.Value)
        {
            Symbols.Imx6Ecspi.Value = true;
        }

        Imx6Ecspi5 = this.Config<bool>("IMX6_ECSPI5")
            .Prompt("ECSPI5")
            .Default(false);
        if (Symbols.Imx6Ecspi5.Value)
        {
            Symbols.Imx6Ecspi.Value = true;
        }

        Imx6Uart1 = this.Config<bool>("IMX6_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Imx6Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx6Uart2 = this.Config<bool>("IMX6_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Imx6Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx6Uart3 = this.Config<bool>("IMX6_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Imx6Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx6Uart4 = this.Config<bool>("IMX6_UART4")
            .Prompt("UART4")
            .Default(false);
        if (Symbols.Imx6Uart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx6Uart5 = this.Config<bool>("IMX6_UART5")
            .Prompt("UART5")
            .Default(false);
        if (Symbols.Imx6Uart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx6Spi1 = this.Config<bool>("IMX6_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.Imx6Spi1.Value)
        {
            Symbols.Spi.Value = true;
        }

        Imx6Spi2 = this.Config<bool>("IMX6_SPI2")
            .Prompt("SPI2")
            .Default(false);
        if (Symbols.Imx6Spi2.Value)
        {
            Symbols.Spi.Value = true;
        }

        Imx6Enet = this.Config<bool>("IMX6_ENET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Imx6Enet.Value)
        {
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchPhyInterrupt.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }
    }
}

internal sealed class Imx6EthernetConfigurationMenu : Menu
{
    public Config<int> ImxEnetNrxbuffers { get; private set; } = null!;
    public Config<int> ImxEnetNtxbuffers { get; private set; } = null!;
    public Config<bool> ImxEnetEnhancedbd { get; private set; } = null!;
    public Config<int> ImxEnetNethifs { get; private set; } = null!;
    public Config<bool> ImxEnetPhyinit { get; private set; } = null!;
    public Config<bool> ImxEnetWithQemu { get; private set; } = null!;

    internal Imx6EthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        ImxEnetNrxbuffers = this.Config<int>("IMX_ENET_NRXBUFFERS")
            .Prompt("Number Rx buffers")
            .Default(6);

        ImxEnetNtxbuffers = this.Config<int>("IMX_ENET_NTXBUFFERS")
            .Prompt("Number Tx buffers")
            .Default(2);

        ImxEnetEnhancedbd = this.Config<bool>("IMX_ENET_ENHANCEDBD")
            .Default(static () => !Symbols.Armv7aDcacheDisable.Value);

        ImxEnetNethifs = this.Config<int>("IMX_ENET_NETHIFS")
            .Default(1);

        ImxEnetPhyinit = this.Config<bool>("IMX_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_IMX_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nimx_phy_boardinitialize();  The i.MX6 ENET driver will call this\nfunction one time before it first uses the PHY.");

        ImxEnetWithQemu = this.Config<bool>("IMX_ENET_WITH_QEMU")
            .Prompt("With QEMU")
            .Default(true);
    }
}
