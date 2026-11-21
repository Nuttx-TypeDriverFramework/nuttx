using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imx9;

internal sealed class Imx9Menu : Menu
{
    public enum IMx9CoreSelection { Imx95M7, Imx93M33 }
    public Choice<IMx9CoreSelection> SelectedIMx9CoreSelection { get; private set; } = null!;
    public Config<bool> Imx9HaveMu { get; private set; } = null!;
    public Config<bool> Imx9Scmi { get; private set; } = null!;
    public Config<bool> Imx9Xcache { get; private set; } = null!;
    public Config<bool> Imx9LpcacPc { get; private set; } = null!;
    public Config<bool> Imx9LpcacPs { get; private set; } = null!;
    public Config<bool> Imx9ClkOverScmi { get; private set; } = null!;
    public Config<bool> Imx9IomuxOverScmi { get; private set; } = null!;
    public Config<bool> Imx9WfiAwakesAtSystick { get; private set; } = null!;
    public Imx9IMx9PeripheralSelectionMenu IMx9PeripheralSelection { get; private set; } = null!;

    internal Imx9Menu()
    {
        if (Symbols.ArchChipImx9CortexM.Value)
        {
            SelectedIMx9CoreSelection = this.Choice<IMx9CoreSelection>(choice =>
            {
                choice.Prompt("i.MX9 Core Selection");
                choice.Default(IMx9CoreSelection.Imx95M7);

                choice.Option(IMx9CoreSelection.Imx95M7, "ARCH_CHIP_IMX95_M7", "i.MX95 Cortex-M7 Processor");
                if (choice.Is(IMx9CoreSelection.Imx95M7))
                {
                    Symbols.ArchHaveFpu.Value = true;
                    Symbols.ArchHaveDpfpu.Value = true;
                    Symbols.Armv7mHaveIcache.Value = true;
                    Symbols.Armv7mHaveDcache.Value = true;
                    Symbols.Armv7mHaveItcm.Value = true;
                    Symbols.Armv7mHaveDtcm.Value = true;
                    Symbols.Imx9HaveMu.Value = true;
                }

                choice.Option(IMx9CoreSelection.Imx93M33, "ARCH_CHIP_IMX93_M33", "i.MX93 Cortex-M33 Processor");
                if (choice.Is(IMx9CoreSelection.Imx93M33))
                {
                    Symbols.ArchCortexm33.Value = true;
                    Symbols.Armv8mHaveItcm.Value = true;
                    Symbols.Armv8mHaveDtcm.Value = true;
                    Symbols.Imx9HaveMu.Value = true;
                }
            });

            Imx9HaveMu = this.Config<bool>("IMX9_HAVE_MU")
                .Default(false);

            if (Symbols.Imx9Mu5.Value)
            {
                Imx9Scmi = this.Config<bool>("IMX9_SCMI")
                    .Prompt("SCMI Interface")
                    .Default(true);
            }

            Imx9Xcache = this.Config<bool>("IMX9_XCACHE")
                .Default(false);

            if (SelectedIMx9CoreSelection.Is(IMx9CoreSelection.Imx93M33))
            {
                Imx9LpcacPc = this.Config<bool>("IMX9_LPCAC_PC")
                    .Prompt("Low Power Cache - Program Cache (ICACHE)")
                    .Default(false);
                if (Symbols.Imx9LpcacPc.Value)
                {
                    Symbols.ArchIcache.Value = true;
                    Symbols.Imx9Xcache.Value = true;
                }
            }

            if (SelectedIMx9CoreSelection.Is(IMx9CoreSelection.Imx93M33))
            {
                Imx9LpcacPs = this.Config<bool>("IMX9_LPCAC_PS")
                    .Prompt("Low Power Cache - Peripheral System (DCACHE)")
                    .Default(false);
                if (Symbols.Imx9LpcacPs.Value)
                {
                    Symbols.ArchDcache.Value = true;
                    Symbols.Imx9Xcache.Value = true;
                }
            }

            if (Imx9Scmi.Value)
            {
                Imx9ClkOverScmi = this.Config<bool>("IMX9_CLK_OVER_SCMI")
                    .Prompt("Configure CLK over SCMI")
                    .Default(true);

                Imx9IomuxOverScmi = this.Config<bool>("IMX9_IOMUX_OVER_SCMI")
                    .Prompt("Configure IOMUX over SCMI")
                    .Default(false);
            }

            if (SelectedIMx9CoreSelection.Is(IMx9CoreSelection.Imx95M7))
            {
                Imx9WfiAwakesAtSystick = this.Config<bool>("IMX9_WFI_AWAKES_AT_SYSTICK")
                    .Prompt("WFI awakes at systick interrupts")
                    .Default(true)
                    .Help("Configure the GPC to wake up from systick interrupts at WFI\ninstruction");
            }

            IMx9PeripheralSelection = this.Add(new Imx9IMx9PeripheralSelectionMenu());
        }
    }
}

internal sealed class Imx9IMx9PeripheralSelectionMenu : Menu
{
    public Config<bool> Imx9Edma { get; private set; } = null!;
    public Imx9FlexcanPeripheralsMenu FlexcanPeripherals { get; private set; } = null!;
    public Imx9Flexcan1ConfigurationMenu Flexcan1Configuration { get; private set; } = null!;
    public Imx9Flexcan2ConfigurationMenu Flexcan2Configuration { get; private set; } = null!;
    public Imx9Flexcan3ConfigurationMenu Flexcan3Configuration { get; private set; } = null!;
    public Imx9Flexcan4ConfigurationMenu Flexcan4Configuration { get; private set; } = null!;
    public Imx9Flexcan5ConfigurationMenu Flexcan5Configuration { get; private set; } = null!;
    public Config<bool> Imx9SarAdc { get; private set; } = null!;
    public Imx9LpuartMenu Lpuart { get; private set; } = null!;
    public Config<bool> Imx9GpioIrq { get; private set; } = null!;
    public Imx9GpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c { get; private set; } = null!;
    public Config<bool> Imx9Lpspi { get; private set; } = null!;
    public Config<bool> ImxrtFlexio { get; private set; } = null!;
    public Imx9Lpi2cPeripheralsMenu Lpi2cPeripherals { get; private set; } = null!;
    public Imx9LpspiPeripheralsMenu LpspiPeripherals { get; private set; } = null!;
    public Imx9FlexIOPeripheralsMenu FlexIOPeripherals { get; private set; } = null!;
    public Imx9EDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public Imx9IMx95MemoryConfigurationMenu IMx95MemoryConfiguration { get; private set; } = null!;
    public Imx9Lpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;
    public Imx9LpspiConfigurationMenu LpspiConfiguration { get; private set; } = null!;
    public Config<bool> Imx9Mu { get; private set; } = null!;
    public Config<bool> Imx9Mu1 { get; private set; } = null!;
    public Config<bool> Imx9Mu2 { get; private set; } = null!;
    public Config<bool> Imx9Mu5 { get; private set; } = null!;
    public Config<bool> Imx9Mu7 { get; private set; } = null!;
    public Config<bool> Imx9Mu8 { get; private set; } = null!;

    internal Imx9IMx9PeripheralSelectionMenu() : base("i.MX9 Peripheral Selection")
    {
        Imx9Edma = this.Config<bool>("IMX9_EDMA")
            .Prompt("eDMA")
            .Default(false);
        if (Symbols.Imx9Edma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        FlexcanPeripherals = this.Add(new Imx9FlexcanPeripheralsMenu());

        if (Symbols.Imx9Flexcan1.Value)
        {
            Flexcan1Configuration = this.Add(new Imx9Flexcan1ConfigurationMenu());
        }

        if (Symbols.Imx9Flexcan2.Value)
        {
            Flexcan2Configuration = this.Add(new Imx9Flexcan2ConfigurationMenu());
        }

        if (Symbols.Imx9Flexcan3.Value)
        {
            Flexcan3Configuration = this.Add(new Imx9Flexcan3ConfigurationMenu());
        }

        if (Symbols.Imx9Flexcan4.Value)
        {
            Flexcan4Configuration = this.Add(new Imx9Flexcan4ConfigurationMenu());
        }

        if (Symbols.Imx9Flexcan5.Value)
        {
            Flexcan5Configuration = this.Add(new Imx9Flexcan5ConfigurationMenu());
        }

        Imx9SarAdc = this.Config<bool>("IMX9_SAR_ADC")
            .Prompt("SAR ADC")
            .Default(false);

        Lpuart = this.Add(new Imx9LpuartMenu());

        Imx9GpioIrq = this.Config<bool>("IMX9_GPIO_IRQ")
            .Prompt("GPIO Interrupt Support")
            .Default(false);

        if (Imx9GpioIrq.Value)
        {
            GpioInterruptConfiguration = this.Add(new Imx9GpioInterruptConfigurationMenu());
        }

        Imx9Lpi2c = this.Config<bool>("IMX9_LPI2C")
            .Prompt("LPI2C support")
            .Default(false);

        Imx9Lpspi = this.Config<bool>("IMX9_LPSPI")
            .Prompt("LPSPI support")
            .Default(false);

        ImxrtFlexio = this.Config<bool>("IMXRT_FLEXIO")
            .Prompt("FLEXIO support")
            .Default(false);

        Lpi2cPeripherals = this.Add(new Imx9Lpi2cPeripheralsMenu());

        LpspiPeripherals = this.Add(new Imx9LpspiPeripheralsMenu());

        FlexIOPeripherals = this.Add(new Imx9FlexIOPeripheralsMenu());

        if (Imx9Edma.Value)
        {
            EDMAConfiguration = this.Add(new Imx9EDMAConfigurationMenu());
        }

        IMx95MemoryConfiguration = this.Add(new Imx9IMx95MemoryConfigurationMenu());

        if (Imx9Lpi2c.Value)
        {
            Lpi2cConfiguration = this.Add(new Imx9Lpi2cConfigurationMenu());
        }

        if (Imx9Lpspi.Value)
        {
            LpspiConfiguration = this.Add(new Imx9LpspiConfigurationMenu());
        }

        if (Symbols.Imx9HaveMu.Value)
        {
            Imx9Mu = this.Config<bool>("IMX9_MU", isMenu: true)
                .Prompt("Mailbox support")
                .Default(true);
        }

        if (Imx9Mu.Value)
        {
            if (Symbols.ArchChipImx93M33.Value)
            {
                Imx9Mu1 = this.Config<bool>("IMX9_MU1")
                    .Prompt("MU1 M33 <-> A55")
                    .Default(true)
                    .Help("Enable mailbox 1 that operates between M33 and A55 cores");
            }

            if (Symbols.ArchChipImx93M33.Value)
            {
                Imx9Mu2 = this.Config<bool>("IMX9_MU2")
                    .Prompt("MU2 M33 <-> A55")
                    .Default(false)
                    .Help("Enable mailbox 2 that operates between M33 and A55 cores");
            }

            if (Symbols.ArchChipImx95M7.Value)
            {
                Imx9Mu5 = this.Config<bool>("IMX9_MU5")
                    .Prompt("MU5 M7 <-> M33")
                    .Default(true)
                    .Help("Enable mailbox 5 that operates between M7 and M33 cores");
            }

            if (Symbols.ArchChipImx95M7.Value)
            {
                Imx9Mu7 = this.Config<bool>("IMX9_MU7")
                    .Prompt("MU7 M7 <-> A55")
                    .Default(false)
                    .Help("Enable mailbox 7 that operates between M7 and A55 cores");
            }

            if (Symbols.ArchChipImx95M7.Value)
            {
                Imx9Mu8 = this.Config<bool>("IMX9_MU8")
                    .Prompt("MU8 M7 <-> A55")
                    .Default(false)
                    .Help("Enable mailbox 8 that operates between M7 and A55 cores");
            }
        }
    }
}

internal sealed class Imx9FlexcanPeripheralsMenu : Menu
{
    public Config<bool> Imx9Flexcan { get; private set; } = null!;
    public Config<bool> Imx9Flexcan1 { get; private set; } = null!;
    public Config<bool> Imx9Flexcan2 { get; private set; } = null!;
    public Config<bool> Imx9Flexcan3 { get; private set; } = null!;
    public Config<bool> Imx9Flexcan4 { get; private set; } = null!;
    public Config<bool> Imx9Flexcan5 { get; private set; } = null!;
    public Config<int> Imx9FlexcanTxmb { get; private set; } = null!;
    public Config<int> Imx9FlexcanRxmb { get; private set; } = null!;

    internal Imx9FlexcanPeripheralsMenu() : base("FLEXCAN Peripherals")
    {
        Imx9Flexcan = this.Config<bool>("IMX9_FLEXCAN")
            .Default(false);
        if (Symbols.Imx9Flexcan.Value)
        {
            Symbols.NetCanHaveTxDeadline.Value = true;
            Symbols.NetCanHaveCanfd.Value = true;
        }

        Imx9Flexcan1 = this.Config<bool>("IMX9_FLEXCAN1")
            .Prompt("FLEXCAN1")
            .Default(false);
        if (Symbols.Imx9Flexcan1.Value)
        {
            Symbols.Imx9Flexcan.Value = true;
        }

        Imx9Flexcan2 = this.Config<bool>("IMX9_FLEXCAN2")
            .Prompt("FLEXCAN2")
            .Default(false);
        if (Symbols.Imx9Flexcan2.Value)
        {
            Symbols.Imx9Flexcan.Value = true;
        }

        Imx9Flexcan3 = this.Config<bool>("IMX9_FLEXCAN3")
            .Prompt("FLEXCAN3")
            .Default(false);
        if (Symbols.Imx9Flexcan3.Value)
        {
            Symbols.Imx9Flexcan.Value = true;
        }

        Imx9Flexcan4 = this.Config<bool>("IMX9_FLEXCAN4")
            .Prompt("FLEXCAN4")
            .Default(false);
        if (Symbols.Imx9Flexcan4.Value)
        {
            Symbols.Imx9Flexcan.Value = true;
        }

        Imx9Flexcan5 = this.Config<bool>("IMX9_FLEXCAN5")
            .Prompt("FLEXCAN5")
            .Default(false);
        if (Symbols.Imx9Flexcan5.Value)
        {
            Symbols.Imx9Flexcan.Value = true;
        }

        if (Imx9Flexcan.Value)
        {
            Imx9FlexcanTxmb = this.Config<int>("IMX9_FLEXCAN_TXMB")
                .Prompt("Number of TX message buffers")
                .Default(5)
                .Help("This defines number of TX messages buffers. Please note that\nmaximum number of all message buffers is 20");

            Imx9FlexcanRxmb = this.Config<int>("IMX9_FLEXCAN_RXMB")
                .Prompt("Number of RX message buffers")
                .Default(15)
                .Help("This defines number of RX messages buffers. Please note that\nmaximum number of all message buffers is 20");
        }
    }
}

internal sealed class Imx9Flexcan1ConfigurationMenu : Menu
{
    public Config<int> Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan1DataSamplep { get; private set; } = null!;

    internal Imx9Flexcan1ConfigurationMenu() : base("FLEXCAN1 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Bitrate = this.Config<int>("FLEXCAN1_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Samplep = this.Config<int>("FLEXCAN1_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiBitrate = this.Config<int>("FLEXCAN1_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiSamplep = this.Config<int>("FLEXCAN1_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataBitrate = this.Config<int>("FLEXCAN1_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataSamplep = this.Config<int>("FLEXCAN1_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class Imx9Flexcan2ConfigurationMenu : Menu
{
    public Config<int> Flexcan2Bitrate { get; private set; } = null!;
    public Config<int> Flexcan2Samplep { get; private set; } = null!;
    public Config<int> Flexcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan2ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan2DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan2DataSamplep { get; private set; } = null!;

    internal Imx9Flexcan2ConfigurationMenu() : base("FLEXCAN2 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Bitrate = this.Config<int>("FLEXCAN2_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Samplep = this.Config<int>("FLEXCAN2_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiBitrate = this.Config<int>("FLEXCAN2_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiSamplep = this.Config<int>("FLEXCAN2_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataBitrate = this.Config<int>("FLEXCAN2_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataSamplep = this.Config<int>("FLEXCAN2_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class Imx9Flexcan3ConfigurationMenu : Menu
{
    public Config<int> Flexcan3Bitrate { get; private set; } = null!;
    public Config<int> Flexcan3Samplep { get; private set; } = null!;
    public Config<int> Flexcan3ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan3ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan3DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan3DataSamplep { get; private set; } = null!;

    internal Imx9Flexcan3ConfigurationMenu() : base("FLEXCAN3 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan3Bitrate = this.Config<int>("FLEXCAN3_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan3Samplep = this.Config<int>("FLEXCAN3_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3ArbiBitrate = this.Config<int>("FLEXCAN3_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3ArbiSamplep = this.Config<int>("FLEXCAN3_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3DataBitrate = this.Config<int>("FLEXCAN3_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3DataSamplep = this.Config<int>("FLEXCAN3_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class Imx9Flexcan4ConfigurationMenu : Menu
{
    public Config<int> Flexcan4Bitrate { get; private set; } = null!;
    public Config<int> Flexcan4Samplep { get; private set; } = null!;
    public Config<int> Flexcan4ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan4ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan4DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan4DataSamplep { get; private set; } = null!;

    internal Imx9Flexcan4ConfigurationMenu() : base("FLEXCAN4 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan4Bitrate = this.Config<int>("FLEXCAN4_BITRATE")
                .Prompt("CAN bitrate")
                .Default(4000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan4Samplep = this.Config<int>("FLEXCAN4_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4ArbiBitrate = this.Config<int>("FLEXCAN4_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4ArbiSamplep = this.Config<int>("FLEXCAN4_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4DataBitrate = this.Config<int>("FLEXCAN4_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4DataSamplep = this.Config<int>("FLEXCAN4_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class Imx9Flexcan5ConfigurationMenu : Menu
{
    public Config<int> Flexcan5Bitrate { get; private set; } = null!;
    public Config<int> Flexcan5Samplep { get; private set; } = null!;
    public Config<int> Flexcan5ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan5ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan5DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan5DataSamplep { get; private set; } = null!;

    internal Imx9Flexcan5ConfigurationMenu() : base("FLEXCAN5 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan5Bitrate = this.Config<int>("FLEXCAN5_BITRATE")
                .Prompt("CAN bitrate")
                .Default(5000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan5Samplep = this.Config<int>("FLEXCAN5_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5ArbiBitrate = this.Config<int>("FLEXCAN5_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(5000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5ArbiSamplep = this.Config<int>("FLEXCAN5_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5DataBitrate = this.Config<int>("FLEXCAN5_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5DataSamplep = this.Config<int>("FLEXCAN5_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class Imx9LpuartMenu : Menu
{
    public Config<bool> Imx9Lpuart { get; private set; } = null!;
    public Config<bool> Imx9Lpuart1 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart2 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart3 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart4 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart5 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart6 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart7 { get; private set; } = null!;
    public Config<bool> Imx9Lpuart8 { get; private set; } = null!;
    public Imx9LpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;

    internal Imx9LpuartMenu() : base("LPUART")
    {
        Imx9Lpuart = this.Config<bool>("IMX9_LPUART")
            .Default(false);
        if (Symbols.Imx9Lpuart.Value)
        {
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Imx9Lpuart1 = this.Config<bool>("IMX9_LPUART1")
            .Prompt("LPUART1")
            .Default(false);
        if (Symbols.Imx9Lpuart1.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart1Serialdriver.Value = true;
        }

        Imx9Lpuart2 = this.Config<bool>("IMX9_LPUART2")
            .Prompt("LPUART2")
            .Default(false);
        if (Symbols.Imx9Lpuart2.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart2Serialdriver.Value = true;
        }

        Imx9Lpuart3 = this.Config<bool>("IMX9_LPUART3")
            .Prompt("LPUART3")
            .Default(false);
        if (Symbols.Imx9Lpuart3.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart3Serialdriver.Value = true;
        }

        Imx9Lpuart4 = this.Config<bool>("IMX9_LPUART4")
            .Prompt("LPUART4")
            .Default(false);
        if (Symbols.Imx9Lpuart4.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart4Serialdriver.Value = true;
        }

        Imx9Lpuart5 = this.Config<bool>("IMX9_LPUART5")
            .Prompt("LPUART5")
            .Default(false);
        if (Symbols.Imx9Lpuart5.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart5Serialdriver.Value = true;
        }

        Imx9Lpuart6 = this.Config<bool>("IMX9_LPUART6")
            .Prompt("LPUART6")
            .Default(false);
        if (Symbols.Imx9Lpuart6.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart6Serialdriver.Value = true;
        }

        Imx9Lpuart7 = this.Config<bool>("IMX9_LPUART7")
            .Prompt("LPUART7")
            .Default(false);
        if (Symbols.Imx9Lpuart7.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart7Serialdriver.Value = true;
        }

        Imx9Lpuart8 = this.Config<bool>("IMX9_LPUART8")
            .Prompt("LPUART8")
            .Default(false);
        if (Symbols.Imx9Lpuart8.Value)
        {
            Symbols.Imx9Lpuart.Value = true;
            Symbols.Lpuart8Serialdriver.Value = true;
        }

        if (Imx9Lpuart.Value)
        {
            LpuartConfiguration = this.Add(new Imx9LpuartConfigurationMenu());
        }
    }
}

internal sealed class Imx9GpioInterruptConfigurationMenu : Menu
{
    public enum Gpio1IrqOutputSelect { Line0, Line1 }
    public enum Gpio2IrqOutputSelect { Line0, Line1 }
    public enum Gpio3IrqOutputSelect { Line0, Line1 }
    public enum Gpio4IrqOutputSelect { Line0, Line1 }
    public enum Gpio5IrqOutputSelect { Line0, Line1 }
    public Config<bool> Imx9Gpio1Irq { get; private set; } = null!;
    public Choice<Gpio1IrqOutputSelect> SelectedGpio1IrqOutputSelect { get; private set; } = null!;
    public Config<bool> Imx9Gpio2Irq { get; private set; } = null!;
    public Choice<Gpio2IrqOutputSelect> SelectedGpio2IrqOutputSelect { get; private set; } = null!;
    public Config<bool> Imx9Gpio3Irq { get; private set; } = null!;
    public Choice<Gpio3IrqOutputSelect> SelectedGpio3IrqOutputSelect { get; private set; } = null!;
    public Config<bool> Imx9Gpio4Irq { get; private set; } = null!;
    public Choice<Gpio4IrqOutputSelect> SelectedGpio4IrqOutputSelect { get; private set; } = null!;
    public Config<bool> Imx9Gpio5Irq { get; private set; } = null!;
    public Choice<Gpio5IrqOutputSelect> SelectedGpio5IrqOutputSelect { get; private set; } = null!;

    internal Imx9GpioInterruptConfigurationMenu() : base("GPIO Interrupt Configuration")
    {
        Imx9Gpio1Irq = this.Config<bool>("IMX9_GPIO1_IRQ")
            .Prompt("GPIO1 Interrupt")
            .Default(false);

        if (Imx9Gpio1Irq.Value)
        {
            SelectedGpio1IrqOutputSelect = this.Choice<Gpio1IrqOutputSelect>(choice =>
            {
                choice.Prompt("GPIO1 IRQ output select");
                choice.Default(Gpio1IrqOutputSelect.Line1);
                choice.Help("Each IMX9 GPIO controller provides two IRQ output lines. These\nlines may be shared with other cores or domains in the SoC\n(e.g. A55 vs M7), so selecting the correct line avoids conflicts.\n\nBy default this subsystem uses IRQ line 1, leaving line 0 available\nfor the A55 or other system components that typically rely on it.");

                choice.Option(Gpio1IrqOutputSelect.Line0, "IMX9_GPIO1_IRQ_OUT_LINE0", "Use GPIO1 IRQ line 0");

                choice.Option(Gpio1IrqOutputSelect.Line1, "IMX9_GPIO1_IRQ_OUT_LINE1", "Use GPIO1 IRQ line 1");
            });
        }

        Imx9Gpio2Irq = this.Config<bool>("IMX9_GPIO2_IRQ")
            .Prompt("GPIO2 Interrupt")
            .Default(false);

        if (Imx9Gpio2Irq.Value)
        {
            SelectedGpio2IrqOutputSelect = this.Choice<Gpio2IrqOutputSelect>(choice =>
            {
                choice.Prompt("GPIO2 IRQ output select");
                choice.Default(Gpio2IrqOutputSelect.Line1);
                choice.Help("Each IMX9 GPIO controller provides two IRQ output lines. These\nlines may be shared with other cores or domains in the SoC\n(e.g. A55 vs M7), so selecting the correct line avoids conflicts.\n\nBy default this subsystem uses IRQ line 1, leaving line 0 available\nfor the A55 or other system components that typically rely on it.");

                choice.Option(Gpio2IrqOutputSelect.Line0, "IMX9_GPIO2_IRQ_OUT_LINE0", "Use GPIO2 IRQ line 0");

                choice.Option(Gpio2IrqOutputSelect.Line1, "IMX9_GPIO2_IRQ_OUT_LINE1", "Use GPIO2 IRQ line 1");
            });
        }

        Imx9Gpio3Irq = this.Config<bool>("IMX9_GPIO3_IRQ")
            .Prompt("GPIO3 Interrupt")
            .Default(false);

        if (Imx9Gpio3Irq.Value)
        {
            SelectedGpio3IrqOutputSelect = this.Choice<Gpio3IrqOutputSelect>(choice =>
            {
                choice.Prompt("GPIO3 IRQ output select");
                choice.Default(Gpio3IrqOutputSelect.Line1);
                choice.Help("Each IMX9 GPIO controller provides two IRQ output lines. These\nlines may be shared with other cores or domains in the SoC\n(e.g. A55 vs M7), so selecting the correct line avoids conflicts.\n\nBy default this subsystem uses IRQ line 1, leaving line 0 available\nfor the A55 or other system components that typically rely on it.");

                choice.Option(Gpio3IrqOutputSelect.Line0, "IMX9_GPIO3_IRQ_OUT_LINE0", "Use GPIO3 IRQ line 0");

                choice.Option(Gpio3IrqOutputSelect.Line1, "IMX9_GPIO3_IRQ_OUT_LINE1", "Use GPIO3 IRQ line 1");
            });
        }

        Imx9Gpio4Irq = this.Config<bool>("IMX9_GPIO4_IRQ")
            .Prompt("GPIO4 Interrupt")
            .Default(false);

        if (Imx9Gpio4Irq.Value)
        {
            SelectedGpio4IrqOutputSelect = this.Choice<Gpio4IrqOutputSelect>(choice =>
            {
                choice.Prompt("GPIO4 IRQ output select");
                choice.Default(Gpio4IrqOutputSelect.Line1);
                choice.Help("Each IMX9 GPIO controller provides two IRQ output lines. These\nlines may be shared with other cores or domains in the SoC\n(e.g. A55 vs M7), so selecting the correct line avoids conflicts.\n\nBy default this subsystem uses IRQ line 1, leaving line 0 available\nfor the A55 or other system components that typically rely on it.");

                choice.Option(Gpio4IrqOutputSelect.Line0, "IMX9_GPIO4_IRQ_OUT_LINE0", "Use GPIO4 IRQ line 0");

                choice.Option(Gpio4IrqOutputSelect.Line1, "IMX9_GPIO4_IRQ_OUT_LINE1", "Use GPIO4 IRQ line 1");
            });
        }

        Imx9Gpio5Irq = this.Config<bool>("IMX9_GPIO5_IRQ")
            .Prompt("GPIO5 Interrupt")
            .Default(false);

        if (Imx9Gpio5Irq.Value)
        {
            SelectedGpio5IrqOutputSelect = this.Choice<Gpio5IrqOutputSelect>(choice =>
            {
                choice.Prompt("GPIO5 IRQ output select");
                choice.Default(Gpio5IrqOutputSelect.Line1);
                choice.Help("Each IMX9 GPIO controller provides two IRQ output lines. These\nlines may be shared with other cores or domains in the SoC\n(e.g. A55 vs M7), so selecting the correct line avoids conflicts.\n\nBy default this subsystem uses IRQ line 1, leaving line 0 available\nfor the A55 or other system components that typically rely on it.");

                choice.Option(Gpio5IrqOutputSelect.Line0, "IMX9_GPIO5_IRQ_OUT_LINE0", "Use GPIO5 IRQ line 0");

                choice.Option(Gpio5IrqOutputSelect.Line1, "IMX9_GPIO5_IRQ_OUT_LINE1", "Use GPIO5 IRQ line 1");
            });
        }
    }
}

internal sealed class Imx9Lpi2cPeripheralsMenu : Menu
{
    public Config<bool> Imx9Lpi2c1 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c1Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c1Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c1Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c1Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c2 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c2Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c2Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c2Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c2Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c3 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c3Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c3Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c3Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c3Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c4 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c4Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c4Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c4Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c4Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c5 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c5Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c5Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c5Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c5Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c6 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c6Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c7 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c7Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c8 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c8Busyidle { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c8Dma { get; private set; } = null!;
    public Config<int> Imx9Lpi2c8Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c8Filtsda { get; private set; } = null!;

    internal Imx9Lpi2cPeripheralsMenu() : base("LPI2C Peripherals")
    {
        Imx9Lpi2c1 = this.Config<bool>("IMX9_LPI2C1", isMenu: true)
            .Prompt("LPI2C1")
            .Default(false);
        if (Symbols.Imx9Lpi2c1.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c1.Value)
        {
            Imx9Lpi2c1Busyidle = this.Config<int>("IMX9_LPI2C1_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c1Dma = this.Config<bool>("IMX9_LPI2C1_DMA")
                    .Prompt("Enable DMA for I2C1")
                    .Default(false);
            }

            Imx9Lpi2c1Filtscl = this.Config<int>("IMX9_LPI2C1_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c1Filtsda = this.Config<int>("IMX9_LPI2C1_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c2 = this.Config<bool>("IMX9_LPI2C2", isMenu: true)
            .Prompt("LPI2C2")
            .Default(false);
        if (Symbols.Imx9Lpi2c2.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c2.Value)
        {
            Imx9Lpi2c2Busyidle = this.Config<int>("IMX9_LPI2C2_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c2Dma = this.Config<bool>("IMX9_LPI2C2_DMA")
                    .Prompt("Enable DMA for I2C2")
                    .Default(false);
            }

            Imx9Lpi2c2Filtscl = this.Config<int>("IMX9_LPI2C2_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c2Filtsda = this.Config<int>("IMX9_LPI2C2_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c3 = this.Config<bool>("IMX9_LPI2C3", isMenu: true)
            .Prompt("LPI2C3")
            .Default(false);
        if (Symbols.Imx9Lpi2c3.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c3.Value)
        {
            Imx9Lpi2c3Busyidle = this.Config<int>("IMX9_LPI2C3_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c3Dma = this.Config<bool>("IMX9_LPI2C3_DMA")
                    .Prompt("Enable DMA for I2C3")
                    .Default(false);
            }

            Imx9Lpi2c3Filtscl = this.Config<int>("IMX9_LPI2C3_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c3Filtsda = this.Config<int>("IMX9_LPI2C3_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c4 = this.Config<bool>("IMX9_LPI2C4", isMenu: true)
            .Prompt("LPI2C4")
            .Default(false);
        if (Symbols.Imx9Lpi2c4.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c4.Value)
        {
            Imx9Lpi2c4Busyidle = this.Config<int>("IMX9_LPI2C4_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c4Dma = this.Config<bool>("IMX9_LPI2C4_DMA")
                    .Prompt("Enable DMA for I2C4")
                    .Default(false);
            }

            Imx9Lpi2c4Filtscl = this.Config<int>("IMX9_LPI2C4_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c4Filtsda = this.Config<int>("IMX9_LPI2C4_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c5 = this.Config<bool>("IMX9_LPI2C5", isMenu: true)
            .Prompt("LPI2C5")
            .Default(false);
        if (Symbols.Imx9Lpi2c5.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c5.Value)
        {
            Imx9Lpi2c5Busyidle = this.Config<int>("IMX9_LPI2C5_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c5Dma = this.Config<bool>("IMX9_LPI2C5_DMA")
                    .Prompt("Enable DMA for I2C5")
                    .Default(false);
            }

            Imx9Lpi2c5Filtscl = this.Config<int>("IMX9_LPI2C5_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c5Filtsda = this.Config<int>("IMX9_LPI2C5_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c6 = this.Config<bool>("IMX9_LPI2C6", isMenu: true)
            .Prompt("LPI2C6")
            .Default(false);
        if (Symbols.Imx9Lpi2c6.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c6.Value)
        {
            Imx9Lpi2c6Busyidle = this.Config<int>("IMX9_LPI2C6_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c6Dma = this.Config<bool>("IMX9_LPI2C6_DMA")
                    .Prompt("Enable DMA for I2C6")
                    .Default(false);
            }

            Imx9Lpi2c6Filtscl = this.Config<int>("IMX9_LPI2C6_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c6Filtsda = this.Config<int>("IMX9_LPI2C6_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c7 = this.Config<bool>("IMX9_LPI2C7", isMenu: true)
            .Prompt("LPI2C7")
            .Default(false);
        if (Symbols.Imx9Lpi2c7.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c7.Value)
        {
            Imx9Lpi2c7Busyidle = this.Config<int>("IMX9_LPI2C7_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c7Dma = this.Config<bool>("IMX9_LPI2C7_DMA")
                    .Prompt("Enable DMA for I2C7")
                    .Default(false);
            }

            Imx9Lpi2c7Filtscl = this.Config<int>("IMX9_LPI2C7_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c7Filtsda = this.Config<int>("IMX9_LPI2C7_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        Imx9Lpi2c8 = this.Config<bool>("IMX9_LPI2C8", isMenu: true)
            .Prompt("LPI2C8")
            .Default(false);
        if (Symbols.Imx9Lpi2c8.Value)
        {
            Symbols.Imx9Lpi2c.Value = true;
        }

        if (Imx9Lpi2c8.Value)
        {
            Imx9Lpi2c8Busyidle = this.Config<int>("IMX9_LPI2C8_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.Imx9Lpi2cDma.Value)
            {
                Imx9Lpi2c8Dma = this.Config<bool>("IMX9_LPI2C8_DMA")
                    .Prompt("Enable DMA for I2C8")
                    .Default(false);
            }

            Imx9Lpi2c8Filtscl = this.Config<int>("IMX9_LPI2C8_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Imx9Lpi2c8Filtsda = this.Config<int>("IMX9_LPI2C8_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }
    }
}

internal sealed class Imx9LpspiPeripheralsMenu : Menu
{
    public Config<bool> Imx9Lpspi1 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi2 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi3 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi4 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi5 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi6 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi7 { get; private set; } = null!;
    public Config<bool> Imx9Lpspi8 { get; private set; } = null!;

    internal Imx9LpspiPeripheralsMenu() : base("LPSPI Peripherals")
    {
        Imx9Lpspi1 = this.Config<bool>("IMX9_LPSPI1", isMenu: true)
            .Prompt("LPSPI1")
            .Default(false);
        if (Symbols.Imx9Lpspi1.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi2 = this.Config<bool>("IMX9_LPSPI2", isMenu: true)
            .Prompt("LPSPI2")
            .Default(false);
        if (Symbols.Imx9Lpspi2.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi3 = this.Config<bool>("IMX9_LPSPI3", isMenu: true)
            .Prompt("LPSPI3")
            .Default(false);
        if (Symbols.Imx9Lpspi3.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi4 = this.Config<bool>("IMX9_LPSPI4", isMenu: true)
            .Prompt("LPSPI4")
            .Default(false);
        if (Symbols.Imx9Lpspi4.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi5 = this.Config<bool>("IMX9_LPSPI5", isMenu: true)
            .Prompt("LPSPI5")
            .Default(false);
        if (Symbols.Imx9Lpspi5.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi6 = this.Config<bool>("IMX9_LPSPI6", isMenu: true)
            .Prompt("LPSPI6")
            .Default(false);
        if (Symbols.Imx9Lpspi6.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi7 = this.Config<bool>("IMX9_LPSPI7", isMenu: true)
            .Prompt("LPSPI7")
            .Default(false);
        if (Symbols.Imx9Lpspi7.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }

        Imx9Lpspi8 = this.Config<bool>("IMX9_LPSPI8", isMenu: true)
            .Prompt("LPSPI8")
            .Default(false);
        if (Symbols.Imx9Lpspi8.Value)
        {
            Symbols.Imx9Lpspi.Value = true;
        }
    }
}

internal sealed class Imx9FlexIOPeripheralsMenu : Menu
{
    public Config<bool> Imx9Flexio1 { get; private set; } = null!;
    public Config<bool> Imx9Flexio2 { get; private set; } = null!;

    internal Imx9FlexIOPeripheralsMenu() : base("FlexIO Peripherals")
    {
        Imx9Flexio1 = this.Config<bool>("IMX9_FLEXIO1")
            .Prompt("FLEXIO1")
            .Default(false);
        if (Symbols.Imx9Flexio1.Value)
        {
            Symbols.Imx9Flexio.Raw = "y";
        }

        Imx9Flexio2 = this.Config<bool>("IMX9_FLEXIO2")
            .Prompt("FLEXIO2")
            .Default(false);
        if (Symbols.Imx9Flexio2.Value)
        {
            Symbols.Imx9Flexio.Raw = "y";
        }
    }
}

internal sealed class Imx9EDMAConfigurationMenu : Menu
{
    public Config<int> Imx9EdmaNtcd { get; private set; } = null!;
    public Config<int> Imx9Edma5ChanOffset { get; private set; } = null!;
    public Config<int> Imx9Edma5ChanCount { get; private set; } = null!;
    public Config<bool> Imx9EdmaElink { get; private set; } = null!;
    public Config<bool> Imx9EdmaErca { get; private set; } = null!;
    public Config<bool> Imx9EdmaHoe { get; private set; } = null!;
    public Config<bool> Imx9EdmaClm { get; private set; } = null!;
    public Config<bool> Imx9EdmaEmlim { get; private set; } = null!;
    public Config<bool> Imx9EdmaEdbg { get; private set; } = null!;

    internal Imx9EDMAConfigurationMenu() : base("eDMA Configuration")
    {
        Imx9EdmaNtcd = this.Config<int>("IMX9_EDMA_NTCD")
            .Prompt("Number of transfer descriptors")
            .Default(0)
            .Help("Number of pre-allocated transfer descriptors.  Needed for scatter-\ngather DMA.  Make to be set to zero to disable in-memory TCDs in\nwhich case only the TCD channel registers will be used and scatter-\nwill not be supported.");

        if (Symbols.ArchChipImx95M7.Value)
        {
            Imx9Edma5ChanOffset = this.Config<int>("IMX9_EDMA5_CHAN_OFFSET")
                .Prompt("Offset of 1st EDMA5 channel")
                .Default(30)
                .Help("The EDMA5 controller on the i.MX95 can be accessed by multiple cores.\nHowever, TCD (Transfer Control Descriptor) mappings are not shareable\nbetween instances. Instead, each instance must specify its usable TCD\nchannels using an offset and count to define a dedicated range.");
        }

        if (Symbols.ArchChipImx95M7.Value)
        {
            Imx9Edma5ChanCount = this.Config<int>("IMX9_EDMA5_CHAN_COUNT")
                .Prompt("Number of EDMA5 channels")
                .Default(34)
                .Help("The EDMA5 controller on the i.MX95 can be accessed by multiple cores.\nHowever, TCD (Transfer Control Descriptor) mappings are not shareable\nbetween instances. Instead, each instance must specify its usable TCD\nchannels using an offset and count to define a dedicated range.");
        }

        Imx9EdmaElink = this.Config<bool>("IMX9_EDMA_ELINK")
            .Prompt("Channeling Linking")
            .Default(false)
            .Help("This option enables optional minor or major loop channel linking:\n\nMinor loop channel linking:  As the channel completes the minor\nloop, this flag enables linking to another channel. The link target\nchannel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the specified\nchannel.\n\nIf minor loop channel linking is disabled, this link mechanism is\nsuppressed in favor of the major loop channel linking.\n\nMajor loop channel linking:  As the channel completes the minor\nloop, this option enables the linking to another channel. The link\ntarget channel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the linked channel.");

        Imx9EdmaErca = this.Config<bool>("IMX9_EDMA_ERCA")
            .Prompt("Round Robin Channel Arbitration")
            .Default(false)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection.  If this option is selected, round robin arbitration is\nused for channel selection.");

        Imx9EdmaHoe = this.Config<bool>("IMX9_EDMA_HOE")
            .Prompt("Halt On Error")
            .Default(true)
            .Help("Any error causes the HALT bit to set. Subsequently, all service\nrequests are ignored until the HALT bit is cleared.");

        Imx9EdmaClm = this.Config<bool>("IMX9_EDMA_CLM")
            .Prompt("Continuous Link Mode")
            .Default(false)
            .Help("By default, A minor loop channel link made to itself goes through\nchannel arbitration before being activated again.  If this option is\nselected, a minor loop channel link made to itself does not go\nthrough channel arbitration before being activated again. Upon minor\nloop completion, the channel activates again if that channel has a\nminor loop channel link enabled and the link channel is itself. This\neffectively applies the minor loop offsets and restarts the next\nminor loop.");

        Imx9EdmaEmlim = this.Config<bool>("IMX9_EDMA_EMLIM")
            .Prompt("Minor Loop Mapping")
            .Default(false)
            .Help("Normally TCD word 2 is a 32-bit NBYTES field.  When this option is\nenabled, TCD word 2 is redefined to include individual enable fields,\nan offset field, and the NBYTES field.  The individual enable fields\nallow the minor loop offset to be applied to the source address, the\ndestination address, or both. The NBYTES field is reduced when either\noffset is enabled.");

        Imx9EdmaEdbg = this.Config<bool>("IMX9_EDMA_EDBG")
            .Prompt("Enable Debug")
            .Default(false)
            .Help("When in debug mode, the DMA stalls the start of a new channel. Executing\nchannels are allowed to complete. Channel execution resumes when the\nsystem exits debug mode or the EDBG bit is cleared");
    }
}

internal sealed class Imx9IMx95MemoryConfigurationMenu : Menu
{
    public Config<bool> Imx9OcramHeap { get; private set; } = null!;
    public Config<bool> Imx9InitIsram { get; private set; } = null!;

    internal Imx9IMx95MemoryConfigurationMenu() : base("i.MX 95 Memory Configuration")
    {
        if (!Symbols.Imx9OcramPrimary.Raw)
        {
            Imx9OcramHeap = this.Config<bool>("IMX9_OCRAM_HEAP")
                .Prompt("Add OCRAM to heap")
                .Help("Select to add the entire OCRAM to the heap");
        }

        Imx9InitIsram = this.Config<bool>("IMX9_INIT_ISRAM")
            .Prompt("Calls out to the board code to set instruction RAM")
            .Help("Some configuration will need to map instruction ram (ITCM)\nthis must be done prior to data/bss etc init.");
    }
}

internal sealed class Imx9Lpi2cConfigurationMenu : Menu
{
    public Config<bool> Imx9Lpi2cDma { get; private set; } = null!;
    public Config<int> Imx9Lpi2cDmaMaxmsg { get; private set; } = null!;
    public Config<bool> Imx9Lpi2cDyntimeo { get; private set; } = null!;
    public Config<int> Imx9Lpi2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> Imx9Lpi2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> Imx9Lpi2cTimeosec { get; private set; } = null!;
    public Config<int> Imx9Lpi2cTimeoms { get; private set; } = null!;
    public Config<int> Imx9Lpi2cTimeoticks { get; private set; } = null!;

    internal Imx9Lpi2cConfigurationMenu() : base("LPI2C Configuration")
    {
        if (Symbols.Imx9Lpi2c.Value && Symbols.Imx9Edma.Value && !Symbols.I2cPolled.Value)
        {
            Imx9Lpi2cDma = this.Config<bool>("IMX9_LPI2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value\nfor the I2C dma streams, else the default priority level is set to\nmedium.");
        }

        if (Imx9Lpi2cDma.Value)
        {
            Imx9Lpi2cDmaMaxmsg = this.Config<int>("IMX9_LPI2C_DMA_MAXMSG")
                .Prompt("Maximum number messages that will be DMAed")
                .Default(8)
                .Help("This option set the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
        }

        if (Symbols.Imx9Lpi2c.Value)
        {
            Imx9Lpi2cDyntimeo = this.Config<bool>("IMX9_LPI2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (Imx9Lpi2cDyntimeo.Value)
        {
            Imx9Lpi2cDyntimeoUsecperbyte = this.Config<int>("IMX9_LPI2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (Imx9Lpi2cDyntimeo.Value)
        {
            Imx9Lpi2cDyntimeoStartstop = this.Config<int>("IMX9_LPI2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.Imx9Lpi2c.Value)
        {
            Imx9Lpi2cTimeosec = this.Config<int>("IMX9_LPI2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Imx9Lpi2c.Value && !Imx9Lpi2cDyntimeo.Value)
        {
            Imx9Lpi2cTimeoms = this.Config<int>("IMX9_LPI2C_TIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.Imx9Lpi2c.Value && !Imx9Lpi2cDyntimeo.Value)
        {
            Imx9Lpi2cTimeoticks = this.Config<int>("IMX9_LPI2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }
    }
}

internal sealed class Imx9LpspiConfigurationMenu : Menu
{
    public Config<bool> Imx9LpspiDma { get; private set; } = null!;
    public Config<int> Imx9LpspiDmathreshold { get; private set; } = null!;
    public Config<bool> Imx9LpspiHwpcs { get; private set; } = null!;
    public Config<bool> Imx9Lpspi1Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi2Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi3Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi4Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi5Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi6Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi7Dma { get; private set; } = null!;
    public Config<bool> Imx9Lpspi8Dma { get; private set; } = null!;

    internal Imx9LpspiConfigurationMenu() : base("LPSPI Configuration")
    {
        if (Symbols.Imx9Edma.Value)
        {
            Imx9LpspiDma = this.Config<bool>("IMX9_LPSPI_DMA")
                .Prompt("LPSPI DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI transfer performance.");
        }

        if (Imx9LpspiDma.Value)
        {
            Imx9LpspiDmathreshold = this.Config<int>("IMX9_LPSPI_DMATHRESHOLD")
                .Prompt("LPSPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        Imx9LpspiHwpcs = this.Config<bool>("IMX9_LPSPI_HWPCS")
            .Prompt("Use native hardware peripheral chip selects instead of GPIO pins")
            .Default(false);

        if (Symbols.Imx9Lpspi1.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi1Dma = this.Config<bool>("IMX9_LPSPI1_DMA")
                .Prompt("LPSPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI1 transfer performance.");
        }

        if (Symbols.Imx9Lpspi2.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi2Dma = this.Config<bool>("IMX9_LPSPI2_DMA")
                .Prompt("LPSPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI2 transfer performance.");
        }

        if (Symbols.Imx9Lpspi3.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi3Dma = this.Config<bool>("IMX9_LPSPI3_DMA")
                .Prompt("LPSPI3 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI3 transfer performance.");
        }

        if (Symbols.Imx9Lpspi4.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi4Dma = this.Config<bool>("IMX9_LPSPI4_DMA")
                .Prompt("LPSPI4 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI4 transfer performance.");
        }

        if (Symbols.Imx9Lpspi5.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi5Dma = this.Config<bool>("IMX9_LPSPI5_DMA")
                .Prompt("LPSPI5 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI5 transfer performance.");
        }

        if (Symbols.Imx9Lpspi6.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi6Dma = this.Config<bool>("IMX9_LPSPI6_DMA")
                .Prompt("LPSPI6 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI6 transfer performance.");
        }

        if (Symbols.Imx9Lpspi7.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi7Dma = this.Config<bool>("IMX9_LPSPI7_DMA")
                .Prompt("LPSPI7 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI7 transfer performance.");
        }

        if (Symbols.Imx9Lpspi8.Value && Imx9LpspiDma.Value)
        {
            Imx9Lpspi8Dma = this.Config<bool>("IMX9_LPSPI8_DMA")
                .Prompt("LPSPI8 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI8 transfer performance.");
        }
    }
}

internal sealed class Imx9LpuartConfigurationMenu : Menu
{
    public Config<bool> Imx9LpuartInvert { get; private set; } = null!;
    public Config<bool> Imx9LpuartSinglewire { get; private set; } = null!;
    public Config<int> Imx9SerialRxdmaBufferSize { get; private set; } = null!;

    internal Imx9LpuartConfigurationMenu() : base("LPUART Configuration")
    {
        Imx9LpuartInvert = this.Config<bool>("IMX9_LPUART_INVERT")
            .Prompt("Signal Invert Support")
            .Default(false);

        Imx9LpuartSinglewire = this.Config<bool>("IMX9_LPUART_SINGLEWIRE")
            .Prompt("Signal Wire Support")
            .Default(false);

        if (Symbols.Lpuart1Rxdma.Value || Symbols.Lpuart2Rxdma.Value || Symbols.Lpuart3Rxdma.Value || Symbols.Lpuart4Rxdma.Value || Symbols.Lpuart5Rxdma.Value || Symbols.Lpuart6Rxdma.Value || Symbols.Lpuart7Rxdma.Value || Symbols.Lpuart8Rxdma.Value)
        {
            Imx9SerialRxdmaBufferSize = this.Config<int>("IMX9_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("RX DMA buffer size")
                .Default(64)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.\n\nValue given here will be rounded up to next multiple of 64 bytes.");
        }
    }
}
